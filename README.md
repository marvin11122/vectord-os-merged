# VECTORD OS — Clean x86_64 Baseline (loop/vecos, measured 2026-12-23)

Conservative x86_64 baseline extracted from the supplied VECTORD archive.
Everything below marked *proven* was measured in this tree; anything else is
explicitly **not** claimed.

## Stable path

`src/arch/x86_64/boot.S` → Multiboot2 → PAE → identity page tables (first
1 GiB, 2 MiB pages) → EFER.LME → long mode → `src/kernel/main.c`.

Boot enables SSE before C code runs (CR4.OSFXSR|OSXMMEXCPT, CR0.EM=0 in
`boot.S`); without this the compiler's SSE codegen (`idt_init`) triple-faults
with `#UD` before `idt_init` can run.

## Proven (real QEMU runs, see `LOOP_LOG.md`)

Environment: host Xeon X5650 @ 2.67 GHz, QEMU 10.0.13 (TCG, no KVM on this
host), `-m 256M -cpu qemu64`, CD-ROM boot from the GRUB ISO.

- Kernel builds warning-free with `-Wall -Wextra -Werror` (ELF64, entry
  `0x101000`, `.multiboot2` present): `make`, `make check`
- ISO boots via GRUB to `STATUS=BOOT_OK_STAGE2` on the serial log in
  **0.93–0.99 s** (3 runs, host process start to that line)
- Serial self-tests pass: `IDT=OK`, `PAGING=OK`, `HEAP_SELFTEST=OK`
  (16 MiB heap), then `STATUS=BOOT_OK_STAGE2` + `STATUS=SHELL_READY`
- Interactive serial shell (`help`, `ver`, `mem`, `pci`, `apic`, `echo`,
  `utf8test` 15/15, `muir`, `desktop`, `fs ls/write/cat` on a volatile
  in-kernel RAMFS: 8 files × 256 bytes, proven overwrite `HalloVecOS`→`Neu123`)
  driven over COM1 — proven in live QEMU serial sessions (see `LOOP_LOG.md`)
- µIR runs **in-kernel** via shell command `muir`: `MUIR=PASS`,
  out `110/420` (×1000), **11,775,628 TSC cycles** in that TCG run
  (emulated TSC — compare only qualitatively, not as host timing)
- VGA text-mode desktop (`desktop` shell command): window, taskbar, clock
  field, PS/2 mouse cursor (polling), PS/2 keyboard quit (`q`, proven via
  QEMU `sendkey`), serial `q` also quits. Screenshot:
  [`docs/vecos-desktop.png`](docs/vecos-desktop.png) (QEMU screendump,
  720×400, mouse moved to cell 79,24 via monitor `mouse_move`)
- Boot time to `SHELL_READY`: **0.93–0.97 s** (3 runs, this host, TCG)
- PCI enumeration finds 6 devices (440FX/PIIX3/IDE/ISA/VGA/e1000-class NIC:
  `8086:1237`, `8086:7000`, `8086:7010`, `8086:7113`, `1234:1111`, `8086:100E`)
- µIR vector module (`src/kernel/ai/muir_vm.c` + `dense_ref.c`): host-side
  standalone test `tests/muir/test_muir.c` prints
  `@VECOS:MUIR:OUTPUT:0.110000,0.420000` / `@VECOS:MUIR:PASS`.
  Median wall time of that test process (incl. exec): 0.83 ms over 200 runs.
  The objects are **linked into the kernel but not invoked at boot**.

## Not present / not proven in the active kernel

- **No disk filesystem and no network stack** in the active kernel yet —
  only the volatile RAMFS above. Legacy ATA/ext2/VFS/e1000/TCP under
  `legacy/` is preserved, **not built/linked** (32-bit assumptions).
  There is also no userspace/process model — the shell is a kernel serial
  interpreter, and `desktop` is a VGA **text-mode** surface, not the legacy
  VBE framebuffer desktop (not ported; no FPS metric is claimed — redraw is
  poll-driven on mouse/timer change).
- **Timer is polling PIT, no IRQ routing yet**; LAPIC discovery is CPUID-only
  (`APIC=OK ... id=0`): the `0xFEE00000` MMIO page is outside the 1 GiB
  identity map and is never dereferenced. A PDPT entry for it is the next fix.
- `-kernel` boot does **not** work with QEMU 10 ("Error loading uncompressed
  kernel without PVH ELF Note") — boot the GRUB ISO (`make iso`) instead.
- No VMX-root, SMM or Intel-ME execution is claimed; the kernel performs no
  tuning writes.

## Layout

- `src/` — clean active implementation (`arch/x86_64/`, `kernel/`, `kernel/ai/`)
- `include/vectord/` — active headers
- `boot/` — GRUB config
- `scripts/` — validation helpers
- `docs/` — migration/architecture notes + build logs
- `tests/muir/` — host-side µIR VM test with fixed vectors
- `legacy/` — original implementation sources preserved for staged migration
  (not built; the 52 MB original archive is excluded from this repo worktree)

## Debian 13

    sudo apt install build-essential nasm grub-pc-bin grub-common xorriso qemu-system-x86
    make check
    make
    make iso
    qemu-system-x86_64 -cdrom build/vectord.iso -boot d -m 256M -cpu qemu64 -serial file:boot-serial.log -display none -no-reboot
    # interactive shell + desktop (serial stdio):
    printf '\ndesktop\n' | qemu-system-x86_64 -cdrom build/vectord.iso -boot d -m 256M -cpu qemu64 -serial stdio -display none -no-reboot

Host µIR test:

    cc -O2 -Isrc/kernel/ai tests/muir/test_muir.c src/kernel/ai/muir_vm.c src/kernel/ai/dense_ref.c -o /tmp/test_muir
    /tmp/test_muir

## Migration rule

Do not bulk-link the old 32-bit modules into the 64-bit kernel. Port them one subsystem at a time:
serial/console → IDT/APIC → physical memory → paging/heap → PCI → storage → VFS → network → scheduler/userspace → vector/ML layer.

This avoids mixing 32-bit register layouts, pointer assumptions and boot-time initialization ordering with the x86_64 baseline.
