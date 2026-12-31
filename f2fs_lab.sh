#!/bin/bash
set -e
mkdir -p results

run() {
  local tag=$1; shift
  echo 0 | sudo tee /proc/nvmev_par >/dev/null 2>&1 || true
  sudo fio "$@" --group_reporting | tee results/$tag.fio
  cat /proc/nvmev_par > results/$tag.par 2>/dev/null || echo "no /proc/nvmev_par"
}

ff() {
  sudo rm -f /mnt/f2fs/f.* ; sync
  run f2fs_${1}j --name=f --directory=/mnt/f2fs --ioengine=psync --rw=write \
      --bs=128k --size=128M --numjobs=$1 --end_fsync=1
}

mountpoint -q /mnt/f2fs || { echo "mount f2fs on /mnt/f2fs first"; exit 1; }
ff 1; ff 4; ff 8
echo "done -> results/f2fs_*"
