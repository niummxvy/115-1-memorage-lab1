#!/bin/bash
mkdir -p results
mountpoint -q /mnt/f2fs && sudo umount /mnt/f2fs
if ! mountpoint -q /mnt/zonefs; then
  sudo nvme zns reset-zone /dev/nvme0n2 -a
  sudo mkzonefs -f /dev/nvme0n2 && sudo mkdir -p /mnt/zonefs && sudo mount -t zonefs /dev/nvme0n2 /mnt/zonefs
fi
zf() {                                    # $1 = number of parallel writers
  local J=$1
  for i in $(seq 0 63); do sudo truncate -s 0 /mnt/zonefs/seq/$i; done
  echo 0 | sudo tee /proc/nvmev_par >/dev/null
  local t0=$(date +%s.%N)
  for k in $(seq 0 $((J-1))); do          # writer k -> files k, k+8, k+16, k+24 (same die)
    ( for j in 0 1 2 3; do
        sudo dd if=/dev/zero of=/mnt/zonefs/seq/$((k+8*j)) bs=128k count=64 oflag=direct status=none
      done ) &
  done
  wait
  local t1=$(date +%s.%N)
  cat /proc/nvmev_par > results/zonefs_${J}j.par
  echo "zonefs_${J}j: $((J*32)) MiB in $(echo "$t1-$t0" | bc) s" | tee results/zonefs_${J}j.fio
}
zf 1; zf 4; zf 8

