# Status

| Area | State |
| --- | --- |
| Device inventory | Complete: XT2507-1 RETBR, A171VVH.36-27, PVT; bootloader unlocked by owner (2026-12-29) |
| Recovery path | Motorola Software Fix recognises the phone and downloaded the exact stock build `A171VVH.36-27` locally on PC (never committed); PC backup confirmed opens (2026-12-29) |
| QEMU reproduction | Phase 1 executed 2026-12-28: HakiOS loader built; boards/kconfig checks pass, lint/docs-check fail upstream, host test suite incomplete; local QEMU 8.2.2 booted Scion open kernel + hello to bsd_init, and the HakiOS kernel built from source (xnu-12377.121.6, LLVM tools, local iPhoneOS16.5 headers kept out of git) booted to its console shell, help/ps answered (docs/PHASE1.md) |
| Bootloader / temporary boot | **Phase 2 COMPLETE on physical Edge 60 Pro (2026-12-30)**: bare-metal PIE `boot_fbdiag.img` executed on inactive `boot_a` (with `vbmeta_a --disable-verity --disable-verification`, slot `b` stock Android 100% untouched), rendered live green-on-navy text on physical pOLED (`FB=0xfd91f000`, `stride=1248*4`, `FDT=0x47c80000`, `MEM=0x40000000`, `LEN=0x300000000`, `EL=1`, `SCTLR=0x30d00800`, `MPIDR=0x81000000`, `MIDR=0x411fd461` Cortex-A510 r1p1, `CNTFRQ=13 MHz`), and cleanly returned to Android via `PSCI SYSTEM_RESET` |
| UEFI / loader | **Phase 3B.1 COMPLETE on physical Edge 60 Pro (2026-12-30)**: `loader/mt6897/` Mini-UEFI PE32+ host (`pe_loader.c` + `uefi_shim.c`) loaded & executed the official HakiOS **`XNULOADER v3` (`loader.efi`)** on `boot_a` (56 KB `boot_xnu_loader.img`, slot `b` Android 100% untouched); rendered live `Open XNU Boot Environment`, `display 1220 x 2712 at fd91f000`, and **`platform cybert`** on the physical pOLED, then returned cleanly to Android! Also verified `PSCI 1.1`, `GICv3` (992 SPIs), and **UFS 4.0** (`0x0400`, 32 slots, 64-bit) |
| XNU on device | **Phase 3B COMPLETE on physical Edge 60 Pro (2026-12-30)**: compiled **`mach.development.bcm2837`** (`Darwin Kernel Version 12377.121.6` + HakiOS + `cybert` board table) and booted it live on `boot_a` via `loader/mt6897/` Mini-UEFI + `XNULOADER v3` (`platform cybert`, `FB=0xfd91f000`, `stride=4992`, `CPACR_EL1.FPEN`, `-mstrict-align`, `SCTLR.C` guard, opaque alpha `0xFF` in `video_console.c`, lock-free boot SError guard in `sleh.c`). Native white-on-black XNU kernel console ran live on the physical pOLED through `vm_cache_geometry_colors`, `zone_meta`, `bufferhdr`, `iBoot Stage 2`, `IONVRAM`, `vm: creating swapout thread`, **`MAC Framework successfully initialized`**, and **`mini10: MobileFramebuffer`**! Slot `b` stock Android remains 100% untouched. |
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
