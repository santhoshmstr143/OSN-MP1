#!/bin/bash
set -e

echo "=== Updating system ==="
sudo apt-get update -y

echo "=== Installing dependencies ==="
sudo apt-get install -y git build-essential gdb-multiarch qemu-system-misc gcc-riscv64-linux-gnu binutils-riscv64-linux-gnu

echo "=== Checking riscv compiler ==="
riscv64-linux-gnu-gcc --version || { echo "RISC-V compiler not installed properly"; exit 1; }

echo "=== Cloning xv6-riscv repo ==="
if [ ! -d "xv6-riscv" ]; then
    git clone git://github.com/mit-pdos/xv6-riscv.git
else
    echo "xv6-riscv already exists, skipping clone."
fi

cd xv6-riscv

echo "=== Building and running xv6 ==="
make qemu
