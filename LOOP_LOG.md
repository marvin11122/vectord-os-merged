# VecOS Loop Log (branch loop/vecos)

Environment for all numbers: host Intel Xeon X5650 @ 2.67 GHz (6C/12T),
Linux AETHERION 6.12.122+deb13-amd64, QEMU 10.0.13 (TCG, /dev/kvm absent),
gcc 14.2.0 (Debian). No packages installed — gcc/nasm/qemu/xorriso/grub-mkrescue
were already present. No sudo used. Nothing deleted except the worktree's own
build/ directory via `make clean`; no disk formatted; no secrets committed.

## Round 1 — Bestand + Build
- Ziel: Repo-Stand, Build-System, ISO-Ziel, offene Claims.
- Befund: Kein eigenständiges Git-Repo für VecOS. Quellen lagen verstreut
  (`vecos_src/` im Home-Repo, `VecOS-FULL/` in Downloads ohne .git,
  `ai_daemon/`, `vecos_hypervisor/`). Arbeitskopie aus `VecOS-FULL/`
  (x86_64-Stage2 + µIR) nach `/home/eeee/vecos-loop/` kopiert, ohne
  `build/`-Artefakte und ohne das 52-MB-Originalarchiv. Branch `loop/vecos`.
- Aenderung: Import als Basis-Commit.
- Tests: `make -j4` + `make check` — EXIT 0, keine Warnungen (`-Werror`),
  ELF64, `.multiboot2`, Entry `0x101000`.
- Ergebnis: BUILD OK. Commit: `57b4ebd`.
- Offene Claims aus README/FULL-MERGE: Boot/IDT/APIC/Paging/PCI/µIR —
  im Boot-Test zu prüfen.

## Round 2 — QEMU-Boot: Triple Fault gefunden + gefixt
- Ziel: ISO booten, serielles Log als Beweis.
- Befund 1: `-kernel` geht mit QEMU 10 nicht (kein PVH-Note) → ISO+GRUB.
- Befund 2: Serial stoppt nach `efer=...`; QEMU `-d int,cpu_reset` zeigt
  `#UD (v=06)` bei `0x1015ae` in `idt_init` (SSE `movq %xmm0`), dann
  `#GP`/`#DF` → Triple Fault. Ursache: CR4.OSFXSR nicht gesetzt, bevor
  C-Code mit SSE-Codegen läuft.
- Fix-Versuch `-mno-sse` verworfen (bricht `src/kernel/ai/*` mit
  "SSE register return with SSE disabled") → stattdessen in `boot.S`:
  CR4 um OSFXSR|OSXMMEXCPT erweitern, CR0.EM löschen.
- Tests: `make`/`make iso` EXIT 0, Boot bis `IDT=OK`, `PAGING=OK`,
  `HEAP_SELFTEST=OK`; dann `#PF` in `apic_init` (MMIO `0xFEE00020`).
- Ergebnis: FEHLER2 isoliert (LAPIC ausserhalb der 1-GiB-Identity-Map).

## Round 3 — APIC-Grenze ehrlich, Boot bis STATUS, Funktionen + Benchmarks
- Ziel: Boot zu Ende bringen, µIR testen, messen, README korrigieren.
- Befund: LAPIC-Basis `0xFEE00000` liegt ausserhalb der 1-GiB-Map; ein
  PDPT-Eintrag wurde versucht und wieder entfernt (Walk griff nicht).
  Ehrlicher Fix: `apic_init` prueft `pa >= 0x40000000` und meldet
  `APIC=UNMAPPED_MMIO` statt zu dereferenzieren.
- Tests:
  - Boot: `STATUS=BOOT_OK_STAGE2`, `PCI=OK devices=6`, keine Exceptions
    im QEMU-int-Log. Bootzeit bis STATUS: 0.931 s / 0.991 s / 0.970 s (3 Läufe).
  - Aktiver Kernel: keine Shell, kein FS, kein Netzwerk (nur Serial-Diagnose + Halt).
  - µIR host-seitig: `tests/muir/test_muir.c` → `OUTPUT:0.110000,0.420000`, `PASS`;
    200 Prozessläufe: Median 0.827 ms (inkl. exec). Objekte sind im Kernel
    verlinkt, werden beim Boot aber nicht aufgerufen.
  - `-kernel`-Boot von QEMU 10 abgelehnt (PVH-Note fehlt) — ISO ist der Weg.
- Aenderung: `boot.S` (SSE-Freischaltung), `apic.c` (Unmapped-Guard),
  `README.md` (nur Bewiesenes + Grenzen), `.gitignore` (Logs).
- Ergebnis: BOOT OK (Stage2). Commit: siehe unten.
- Naechste Schritte (offen): PDPT-Mapping fuer LAPIC, dann Serial-Shell,
  Speicher/Heap-Tests, µIR zur Laufzeit im Kernel aufrufen und messen.
