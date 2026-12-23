# Reorganization / migration notes

The supplied tree mixed a feature-rich 32-bit kernel with a separate minimal x86_64 bootstrap, generated ISOs/images, backups and experimental modules.

Changes in this clean baseline:

1. x86_64 is the single active architecture.
2. Generated build artifacts are excluded.
3. Original source is retained under `legacy/`.
4. Multiboot2 header has explicit architecture, length and checksum fields.
5. PML4, PDPT and PD are separately allocated and page aligned.
6. Multiboot registers are saved before CPUID/long-mode setup and passed with the x86_64 SysV ABI.
7. Active kernel is read-only with respect to tuning MSRs.
8. Legacy subsystems are intentionally not declared production-ready until individually ported/tested.

The original whitepaper and implementation should be updated only after each migrated subsystem passes QEMU and real-hardware tests.
