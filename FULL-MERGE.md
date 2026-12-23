# VecOS FULL merged tree

This bundle combines the last buildable x86_64 Stage-2 VecOS/VECTORD tree with the µIR v0 neural execution module and preserves the older source archive for provenance.

## Integrated core
- x86_64 boot + linker
- IDT/ISR
- local APIC
- paging/memory/heap
- PCI enumeration
- serial diagnostics
- µIR v0 decoder/VM
- scalar dense reference kernel

## Preserved material
- `legacy/` — legacy tree already carried by Stage-2
- `legacy/original-archive.tar.gz` — original older archive, unchanged
- `docs/reference/markdown6-original.md` — earlier project/log material
- `agent/`, `fuzz/`, `qemu/`, `tools/`, `tests/muir/` — µIR engineering scaffolding

## Verification performed during packaging

    make clean
    make -j2
    make check

The merged kernel links as ELF64 x86-64 and includes the µIR VM/reference Dense objects. The µIR standalone reference test was also executed before packaging.

## Important
The old archive is preserved rather than destructively overlaid. The Stage-2 port remains the active build tree; old code remains available for comparison and future porting.
