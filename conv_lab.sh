#!/bin/bash
mkdir -p results
run() { local t=$1; shift; echo 0 | sudo tee /proc/nvmev_par >/dev/null
        sudo fio "$@" --group_reporting | tee results/$t.fio; cat /proc/nvmev_par > results/$t.par; }
mountpoint -q /mnt/f2fs && sudo umount /mnt/f2fs
run conv_randw --name=c --filename=/dev/nvme0n1 --direct=1 --ioengine=libaio --rw=randwrite --bs=4k --iodepth=32 --size=512M
run conv_seqw  --name=c --filename=/dev/nvme0n1 --direct=1 --ioengine=libaio --rw=write --bs=128k --iodepth=8 --size=512M
