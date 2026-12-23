# VECTORD OS — Clean x86_64 Baseline

This is a reorganized, conservative baseline extracted from the supplied VECTORD archive.

## Stable path

`src/arch/x86_64/boot.asm` → Multiboot2 → PAE → identity page tables → EFER.LME → paging → long mode → `src/kernel/main.c`.

The first kernel intentionally stays small. It boots, initializes COM1 and prints a read-only CPU/MSR probe suitable for the Dell Precision T7500 / Xeon X5650.

It does **not** claim VMX-root, SMM or Intel-ME execution, and it performs no tuning writes.

## Layout

- `src/` — clean active implementation
- `include/vectord/` — active headers
- `boot/` — GRUB config
- `scripts/` — validation helpers
- `docs/` — migration/architecture notes
- `legacy/` — original implementation sources preserved for staged migration

## Debian 13

    sudo apt install build-essential nasm grub-pc-bin grub-common xorriso qemu-system-x86
    make check
    make
    make run

For ISO:

    make iso

## Migration rule

Do not bulk-link the old 32-bit modules into the 64-bit kernel. Port them one subsystem at a time:
serial/console → IDT/APIC → physical memory → paging/heap → PCI → storage → VFS → network → scheduler/userspace → vector/ML layer.

This avoids mixing 32-bit register layouts, pointer assumptions and boot-time initialization ordering with the x86_64 baseline.
