# Stage 2: legacy subsystem port

Active x86_64 core now contains:
- 64-bit IDT with exception stubs 0..31 and a diagnostic fault dispatcher.
- Local APIC discovery via CPUID + IA32_APIC_BASE; read-only initialization.
- Existing bootstrap paging retained: first 1 GiB identity-mapped using 2 MiB pages.
- 64-bit first-fit/coalescing heap port, initialized after `_kernel_end`.
- PCI Configuration Mechanism #1 scanner ported from legacy PCI code.
- COM1 diagnostics for every stage.

Important scope:
- I/O APIC routing and SMP startup are not enabled yet.
- Heap is 16 MiB and lies inside the bootstrap's 1 GiB identity map.
- PCI enumeration is read-only and does not size/write BARs.
- Legacy 32-bit modules remain under `legacy/` and are not linked accidentally.

Build verification in this package was performed with `make clean all check` under GCC/binutils.
