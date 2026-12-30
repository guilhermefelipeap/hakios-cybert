# Status

| Area | State |
| --- | --- |
| Device inventory | Complete: XT2507-1 RETBR, A171VVH.36-27, PVT; bootloader unlocked by owner (2026-12-29) |
| Recovery path | Motorola Software Fix recognises the phone and downloaded the exact stock build `A171VVH.36-27` locally on PC (never committed); PC backup confirmed opens (2026-12-29) |
| QEMU reproduction | Phase 1 executed 2026-12-28: HakiOS loader built; boards/kconfig checks pass, lint/docs-check fail upstream, host test suite incomplete; local QEMU 8.2.2 booted Scion open kernel + hello to bsd_init, and the HakiOS kernel built from source (xnu-12377.121.6, LLVM tools, local iPhoneOS16.5 headers kept out of git) booted to its console shell, help/ps answered (docs/PHASE1.md) |
| Bootloader / temporary boot | Bootloader unlocked by owner (2026-12-29); no custom image flashed yet; Phase 2 `fbdiag` (FDT + fb console + 5 s hold + AVB v1.0 boot v4) and `loader/mt6897` stage-1 both boot in QEMU AArch64 CI |
| UEFI / loader | HakiOS and Scion open loaders build locally; `loader/mt6897/` stage-1 chainloader + `CYB1` handoff contract verified in QEMU AArch64 CI; Mu-Silicium MT6897 UEFI FD pending |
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

- payload/fbdiag/ -- Phase 2 AArch64 diagnostic payload (QEMU-verified, boot v4 + AVB v1.0 CI artifact)
- loader/mt6897/ -- MT6897 stage-1 chainloader and `CYB1` UEFI handoff contract (QEMU-verified)
- drivers/ -- 6 real AArch64 MMIO/arch drivers (`TOPRGU`, `GPIO`, `SPMI/RTC`, `GICv3`, `UFSHCI RO`, `Generic Timer`) + host mock-MMIO tests

Current state: off-device preparation and CI verification complete
(6 real AArch64 drivers, `fbdiag` and `stage1` booting in QEMU AArch64 CI,
`boot_fbdiag_avb.img` artifact published by CI). Bootloader unlocked by
the owner, exact stock firmware (`A171VVH.36-27`) archived locally on PC,
nothing flashed yet. Next fronts: read-only check of panel/touch variant
and `fastboot boot` support on the unlocked phone, then first auto-returning
`fbdiag` run.
