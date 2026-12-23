#!/usr/bin/env bash
set -euo pipefail
for c in gcc ld make; do command -v "$c" >/dev/null || { echo "missing: $c"; exit 1; }; done
command -v nasm >/dev/null || { echo "missing: nasm (Debian: sudo apt install nasm)"; exit 2; }
echo "toolchain: OK"
grep -q "0xE85250D6" src/arch/x86_64/boot.asm
grep -q "mb2_end - mb2_start" src/arch/x86_64/boot.asm
echo "multiboot2 header source: OK"
echo "Run: make"
