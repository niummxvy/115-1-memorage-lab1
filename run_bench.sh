#!/bin/bash
# run_bench.sh - one record folder per condition + summary.csv
set -u
OUT=${OUT:-results}
mkdir -p "$OUT"
CSV=$OUT/summary.csv
echo "cond,section,bw_MiBps,iops,lat_us,avg_busy_dies,avg_busy_chs,max_busy_dies,zones_touched,avg_zones_per_win" > "$CSV"

# usage: run <condition_name> <conv|zns> <fio args...>
run() {
	local cond=$1 sec=$2; shift 2
	local d=$OUT/$cond
	rm -rf "$d"; mkdir -p "$d"
	local dev
	dev=$(printf '%s\n' "$@" | sed -n 's/^--filename=//p' | head -1)

	{
		echo "cond=$cond"
		echo "section=$sec"
		echo "date=$(date -Is)"
		echo "kernel=$(uname -r)"
		echo "device=${dev:-n/a}"
		[ -n "$dev" ] && [ -b "$dev" ] && {
			b=$(basename "$dev")
			echo "zoned=$(cat /sys/block/$b/queue/zoned)"
			echo "scheduler=$(cat /sys/block/$b/queue/scheduler)"
			echo "zone_sectors=$(cat /sys/block/$b/queue/chunk_sectors)"
		}
		echo "cmd=fio $* --group_reporting"
	} > "$d/meta.txt"

	local n0
	n0=$(sudo dmesg | wc -l)
	echo 0 | sudo tee /proc/nvmev_par > /dev/null                 # reset stats
	sudo fio "$@" --group_reporting --output-format=json --output="$d/fio.json"
	cat /proc/nvmev_par > "$d/par.txt"
	sudo dmesg | tail -n +$((n0 + 1)) > "$d/dmesg.txt"
	if [ "$sec" = zns ] && [ -n "$dev" ] && [ -b "$dev" ]; then
		sudo nvme zns report-zones "$dev" > "$d/zones.txt" 2>&1
	fi

	python3 - "$d" "$cond" "$sec" >> "$CSV" << 'EOF'
import json, re, sys
d, cond, sec = sys.argv[1:]
txt = open(d + "/fio.json").read()
j = json.loads(txt[txt.find("{"):])                 # skip any warning text before JSON
x = j["jobs"][0]
io = x["write"] if x["write"]["io_bytes"] > 0 else x["read"]
bw, iops, lat = io["bw"] / 1024, io["iops"], io["clat_ns"]["mean"] / 1000
par = open(d + "/par.txt").read()
s = par.split("[" + sec + "]")[1].split("\n[")[0]
g = lambda k: (re.search(k + r"=([\d.]+)", s) or [None, "0"])[1]
print(f"{cond},{sec},{bw:.1f},{iops:.0f},{lat:.1f},{g('avg_busy_dies')},{g('avg_busy_chs')},"
      f"{g('max_busy_dies')},{g('zones_touched')},{g('avg_zones_per_win')}")
EOF
	echo "== $cond done ==> $d"; tail -1 "$CSV"
}

# ---------- Conventional namespace ----------
run conv_randw conv --name=c --filename=/dev/nvme0n1 --direct=1 --ioengine=libaio \
	--rw=randwrite --bs=4k --iodepth=32 --size=512M
run conv_seqw  conv --name=c --filename=/dev/nvme0n1 --direct=1 --ioengine=libaio \
	--rw=write --bs=128k --iodepth=8 --size=512M

# ---------- ZNS namespace ----------
echo mq-deadline | sudo tee /sys/block/nvme0n2/queue/scheduler > /dev/null
ZS_MB=$(( $(cat /sys/block/nvme0n2/queue/chunk_sectors) * 512 / 1024 / 1024 ))   # 32 in your build
SZ=$((2 * ZS_MB))M                                    # each job writes 2 whole zones

sudo nvme zns reset-zone /dev/nvme0n2 -a
run zns_1job zns --name=z --filename=/dev/nvme0n2 --zonemode=zbd --direct=1 --ioengine=psync \
	--rw=write --bs=128k --size=$SZ

sudo nvme zns reset-zone /dev/nvme0n2 -a
run zns_4job zns --name=z --filename=/dev/nvme0n2 --zonemode=zbd --direct=1 --ioengine=psync \
	--rw=write --bs=128k --size=$SZ --numjobs=4 --offset_increment=$SZ

echo; column -s, -t "$CSV"
