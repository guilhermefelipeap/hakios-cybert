# Status

| Area | State |
| --- | --- |
| Device inventory | Complete: XT2507-1 RETBR, A171VVH.36-27, locked bootloader |
| Recovery path | Motorola Software Fix recognises the phone (Guilherme, 2026-12-29); PC backup confirmed opens (2026-12-29); exact firmware offered still unrecorded |
| QEMU reproduction | Phase 1 executed 2026-12-28: HakiOS loader built; boards/kconfig checks pass, lint/docs-check fail upstream, host test suite incomplete; local QEMU 8.2.2 booted Scion open kernel + hello to bsd_init, and the HakiOS kernel built from source (xnu-12377.121.6, LLVM tools, local iPhoneOS16.5 headers kept out of git) booted to its console shell, help/ps answered (docs/PHASE1.md) |
| Bootloader / temporary boot | Not attempted |
| UEFI / loader | HakiOS and Scion open loaders build locally (placeholder identity); no MT6897 loader yet |
| XNU on device | Not attempted |
| Touch / display | Not started |
| UFS / dual boot | Not started |
| Mali-G615 Metal | Not started |

## Documentation index (2026-12-29)

- PLAN.md -- bare-metal plan and phases
- PHASE0.md -- device inventory and recovery verification
- PHASE1.md -- QEMU reproduction and kernel-from-source boot
- BOOT-ROUTE.md -- MediaTek boot route research, TB375FC precedent
- CYBERT-WIRING.md -- board wiring from public sources
- LOADER-STUDY.md -- loader architecture study and cybert delta
- RECOVERY-CYBERT.md -- recovery plan draft and iron rules
- boards/cybert/ -- board package, boards.py check passes

Current state: everything so far is off-device. Bootloader still
locked, nothing flashed, no IPSW. Next research fronts: cybert
panel/PMIC part identification from public sources, MT6897 Linux
mainline status, and keeping the QEMU kernel build reproducible.
