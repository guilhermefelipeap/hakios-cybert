# Status

| Area | State |
| --- | --- |
| Device inventory | Complete: XT2507-1 RETBR, A171VVH.36-27, PVT; bootloader unlocked by owner (2026-12-29) |
| Recovery path | Motorola Software Fix recognises the phone and downloaded the exact stock build `A171VVH.36-27` locally on PC (never committed); PC backup confirmed opens (2026-12-29) |
| QEMU reproduction | Phase 1 executed 2026-12-28: HakiOS loader built; boards/kconfig checks pass, lint/docs-check fail upstream, host test suite incomplete; local QEMU 8.2.2 booted Scion open kernel + hello to bsd_init, and the HakiOS kernel built from source (xnu-12377.121.6, LLVM tools, local iPhoneOS16.5 headers kept out of git) booted to its console shell, help/ps answered (docs/PHASE1.md) |
| Bootloader / temporary boot | Phase 2 milestone (2026-12-30): `boot_fbdiag_avb_64m.img` flashed to inactive `boot_a` via Motorola `fastboot.exe` (`v35.0.2`), accepted & executed by Motorola LK with `PSCI SYSTEM_RESET` confirmed; slot `b` stock Android + `boot_a` stock recovery verified intact; `VBAR` fail-safe vectors & `atag,videolfb` DRAM bounds added |
| UEFI / loader | HakiOS and Scion open loaders build locally; `loader/mt6897/` stage-1 chainloader + `CYB1` handoff contract verified in QEMU AArch64 CI; Mu-Silicium MT6897 UEFI FD pending |
| XNU on device | Not attempted |
| Touch / display | Physical unit confirmed on-device (2026-12-30, read-only `adb`): **Goodix GT9916S** (`goodix_brl_u_mmi`, `spi2` CS0) + **CSOT NT37706** `1220x2712`; live `ramoops` confirmed at `0x48090000` (`0xe0000`); drivers cross-compiled & mock-tested off-device |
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

- payload/fbdiag/ -- Phase 2 AArch64 diagnostic payload (QEMU GICv3 + timer + PNG screenshot verified, boot v4 + AVB v1.0 CI artifact)
- loader/mt6897/ -- MT6897 stage-1 chainloader and `CYB1` UEFI handoff (4-core QEMU SMP PSCI + `_FVH` stage-2 jump verified)
- uefi/cybert/ -- Mu-Silicium EDK2 platform package (`CybertPkg.{dec,dsc,fdf}` + `PlatformMemoryMapLib` validated in CI)
- kernel/cybert/ -- Unified XNU/Darwin `cybert_board_early_init()` + `cybert_defconfig` (integration-tested across all 8 bring-up subsystems in CI)
- drivers/ -- 15 real AArch64 freestanding drivers + 23 host test suites
- docs/PHASE2-RUNBOOK.md -- safe owner-executed checklist for first read-only + `fastboot boot` RAM run

Current state: maximum off-device preparation and CI verification complete
(13 real AArch64 drivers, 21 host tests, `fbdiag` with GICv3/timer/PNG
screenshot and `stage1` with 4-core SMP PSCI booting in QEMU AArch64 CI,
`boot_fbdiag_avb.img` artifact published by CI). Bootloader unlocked by
the owner, exact stock firmware (`A171VVH.36-27`) archived locally on PC,
nothing flashed yet. Next milestone: first read-only check and RAM-only
`fastboot boot` on the unlocked Edge 60 Pro per `docs/PHASE2-RUNBOOK.md`.
