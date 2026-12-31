#!/bin/bash

make || exit
echo "Loading NVMeVirt kernel module..."
sudo insmod ./nvmev.ko memmap_start=3G memmap_size=4097M cpus=2,3

