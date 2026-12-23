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

## Round 1 (loop/vecos-full) — Inventar
- Ziel: alle VecOS-Versionen finden und tabellieren.
- Orte: vecos-loop (aktiv, BOOT_OK_STAGE2), vectord-os-merged (Git-Repo, main,
  uncommitted: Serial-Shell+UTF8 in src/kernel/shell.c sofort nutzbar),
  Downloads/vectord-os-main (75M, ISO+Userland+Desktop-Skripte, nicht gebootet),
  vecos_src (NASM v3, 65M inkl. 32M-Images), Schreibtisch/ai_daemon (SHM-Tools),
  vecos_hypervisor (33M-Image), VecOS_Copy_20261220 (Archiv-Kopien).
- legacy/ (in loop): 65 Dateien — Desktop (VGA-Text), PS/2-Maus, Graphics/VBE,
  Shell/Userland (32-bit, libc), ATA/AHCI/ext2/VFS, e1000/rtl8139/TCP/IP/DNS,
  vector_ai/neural_hw. Nicht aktiv gebaut (32-Bit-Annahmen).
- Entscheidung: aktive x86_64-Basis behalten; Shell/UTF8 aus vectord-os-merged
  portieren; Desktop/Maus als eigene minimale Portierung (kein Bulk-Link).

## Round 2 (loop/vecos-full) — Serial-Shell + APIC-ID per CPUID
- Aenderung: shell.c/utf8.c/shell.h/utf8.h aus vectord-os-merged portiert,
  serial_getc/serial_write_bytes ergaenzt, main ruft shell_run() nach
  STATUS=SHELL_READY, Makefile C_SRCS erweitert. apic_id() per CPUID statt
  MMIO-Read (kein Deref der ungemappten LAPIC-Seite mehr).
- Tests: make/make iso EXIT 0, keine Warnungen. QEMU-Serial-Session:
  ver/mem/pci/apic/utf8test(15/15 PASS)/echo ok; muir in-kernel:
  "MUIR status=OK out[0]*1000=110 out[1]*1000=420 MUIR=PASS".
  Erster Input-Buchstabe ging verloren (Eingabe vor Prompt) - Race, ehrlich notiert.
- Ergebnis: SHELL_OK. Commit: siehe naechsten Commit auf loop/vecos-full.

## Round 3 (loop/vecos-full) — PIT, PS/2, VGA-Text-Desktop, Screenshot
- Aenderung: drivers.c (PIT 100 Hz polling, PS/2-Kbd Set-1 polling,
  PS/2-Maus polling), desktop.c (VGA-Text-Fenster/Taskbar/Uhr/Zeiger),
  Shell-Befehl desktop. Erster Build scheiterte an -Werror=misleading-indentation
  (gefixt). Screenshot per QEMU-Monitor screendump (720x400, 6 Farben):
  Fenster "VECTORD OS stage3 - VGA text desktop", Taskbar, Mauszeiger nach
  mouse_move bei Zelle 79,24. Gespeichert als docs/vecos-desktop.png.
- Bug ehrlich: mouse_poll schluckte Keyboard-Bytes (gleicher Port) ->
  sendkey q wirkte nicht. Fix: mouse_poll fasst nur Aux-Bytes an.
  Danach: sendkey q -> DESKTOP=QUIT, zurueck in der Shell (ver ok).
  Zusaetzlich Serial-q als Quit (Test-Komfort, dokumentiert).
- Ergebnis: DESKTOP_OK (Textmodus, kein VBE-Framebuffer; FPS nicht gemessen,
  Redraw poll-getrieben bei Maus/Timer-Aenderung).

## Round 4 (loop/vecos-full) — µIR-Latenz im Kernel + README/Benchmark
- Aenderung: run_muir misst TSC-Zyklen um muir_execute (rdtsc), Ausgabe
  "MUIR cycles=11775628" in einem TCG-Lauf (emulierte TSC, nur qualitativ).
- Benchmarks (echte Laeufe): Boot bis SHELL_READY 0.954/0.930/0.971 s (3x);
  muir in-kernel PASS out 110/420; Host-muirstest Median 0.827 ms (Runde 3 loop/vecos).
- README: nur Bewiesenes (Shell, Desktop+Screenshot, muir in-kernel),
  Grenzen: kein FS/Netz/Userspace, Timer polling statt IRQ, LAPIC nur CPUID,
  kein VBE-Desktop, -kernel-PVH-Limit.
- Ergebnis: alle geforderten Kernfunktionen gebootet+bewiesen ausser
  Dateisystem (legacy ext2/VFS nicht portiert - offener Punkt).

## Round 5 (loop/vecos-full) — RAMFS in der Shell
- Aenderung: fs ls/write/cat (In-Kernel-RAMFS, 8 Dateien x 256 Bytes, volatil).
  Erster Lauf: cat fand Datei nicht (cstrlen auf nicht-terminierter Slice);
  Fix: manueller Byte-Vergleich in ramfs_find.
- Tests: write notiz HalloVecOS -> ls files=1 bytes=10 -> cat = HalloVecOS;
  overwrite mit Neu123 -> cat = Neu123. Keine Warnungen (-Werror).
- Grenze ehrlich: kein ext2/VFS/Disk-Zugriff; legacy ext2/vfs bleiben unportiert.
