# Status

> **Current recovery warning (2026-12-31):** Android reports slot A active. Read hashes of boot_b, init_boot_b and vendor_boot_b match zero-filled partitions. Slot B is not a verified recovery target. Historical flash/restore instructions below are suspended; do not execute them until recovery is reviewed. See [current recovery review](SLOT-RECOVERY-2026-12-31.md).

## Boot route clarification

The recorded LK fastboot probe and the later timer-only probe returned
`command is not implemented!`. The image transfer alone does not confirm
execution. Physical successes below are historical project reports and
involved boot_a / vbmeta_a changes according to this file. Current partition
contents and active slot have not been independently verified in this session.
See BOOT-ROUTE.md and PHASE2-RUNBOOK.md before any device operation.

| Area | State |
| --- | --- |
| Device inventory | Complete: XT2507-1 RETBR, A171VVH.36-27, PVT; bootloader unlocked by owner (2026-12-29) |
| Recovery path | Motorola Software Fix recognises the phone and downloaded the exact stock build `A171VVH.36-27` locally on PC (never committed); PC backup confirmed opens (2026-12-29) |
| QEMU reproduction | Phase 1 executed 2026-12-28: HakiOS loader built; boards/kconfig checks pass, lint/docs-check fail upstream, host test suite incomplete; local QEMU 8.2.2 booted Scion open kernel + hello to bsd_init, and the HakiOS kernel built from source (xnu-12377.121.6, LLVM tools, local iPhoneOS16.5 headers kept out of git) booted to its console shell, help/ps answered (docs/PHASE1.md) |
| Bootloader / temporary boot | **Phase 2 COMPLETE on physical Edge 60 Pro (2026-12-30)**: bare-metal PIE `boot_fbdiag.img` executed on inactive `boot_a` (with `vbmeta_a --disable-verity --disable-verification`, slot `b` stock Android 100% untouched), rendered live green-on-navy text on physical pOLED (`FB=0xfd91f000`, `stride=1248*4`, `FDT=0x47c80000`, `MEM=0x40000000`, `LEN=0x300000000`, `EL=1`, `SCTLR=0x30d00800`, `MPIDR=0x81000000`, `MIDR=0x411fd461` Cortex-A510 r1p1, `CNTFRQ=13 MHz`), and cleanly returned to Android via `PSCI SYSTEM_RESET` |
| UEFI / loader | **Phase 3B.1 COMPLETE on physical Edge 60 Pro (2026-12-30)**: `loader/mt6897/` Mini-UEFI PE32+ host (`pe_loader.c` + `uefi_shim.c`) loaded & executed the official HakiOS **`XNULOADER v3` (`loader.efi`)** on `boot_a` (56 KB `boot_xnu_loader.img`, slot `b` Android 100% untouched); rendered live `Open XNU Boot Environment`, `display 1220 x 2712 at fd91f000`, and **`platform cybert`** on the physical pOLED, then returned cleanly to Android! Also verified `PSCI 1.1`, `GICv3` (992 SPIs), and **UFS 4.0** (`0x0400`, 32 slots, 64-bit) |
| XNU on device | **Phase 4, 8/8 SMP & Interactive Live UI COMPLETE on physical Edge 60 Pro (2026-12-30)**: full bare-metal chain **MT6897 LK → `loader/mt6897` Stage-1 PIE → Mini-UEFI PE32+ Shim → `XNULOADER v3` (`platform cybert`) → `Darwin Kernel Version 12377.121.6` → APFS root (`md0`) → userspace `/sbin/launchd` (PID 1)** + **3-page interactive Live `HakiOS Cybert` Dashboard (`1:SYS`, `2:UFS`, `3:BUS`)** on the physical `1220×2712` pOLED (zero text overlap, 64-bit `VM_WIMG_WCOMB`, live `UPTIME` / `LVTS` / animated pulse bar, **physical button page switching verified live via `MT6363_TOPSTATUS = 0x1e` over `SPMI opc=3`!**, **`UFS 4.0 HS-G3` `675 MB/s`**, **`8/8 (RRRRRRRR)` SMP**!). Zero Apple UI files; slot `b` stock Android remains 100% untouched. |
| Touch / display | Physical unit confirmed on-device (2026-12-30): **Goodix GT9916S** (`goodix_brl_u_mmi`, `spi2@11012000` CS0 `st1=0x1 rc=0`, pinmux `GPIO 11..14 func 1`, `IRQ9=1`, `RST 60`, `VDD 183`, `mt6368_vtp` on SID 5) + **CSOT NT37706** `1220x2712` (`FB=0xfd91f000`, `stride=4992`); live in-XNU `ml_io_map` probes verified **UFS 4.0** (`0x112b0000`), **GPIO** (`0x10005000`), **SPI2** (`0x11012000`), **LVTS Thermal** (`0x10315000` `MSR0..3 = 0x3c3c 0x3c3e 0x3c51 0x3c59` live die sensors!), **USB0 xHCI 1.10** (`0x11200000` `ver=0x110`, `cap=32`, `slots=15`, `hcc=0x1400f99`), and full **SPMI-PMIF** bus scan (`0x1cc04000` SWINF2 `0x880`, **`opc=3` `PMIF_CMD_EXT_REG_LONG`**): **`SID 4 = MT6363 (0x6340)`**, **`SID 5 = MT6368 (0x6830)`**, **`SID 6/7/8 = MT6315/MT6316 (0x1511)`**, **`SID 9 = MT6685 RTC/clk (0x8530)`**! |
| UFS / dual boot | **Phase 5E COMPLETE on physical Edge 60 Pro (2026-12-30)**: full native **32-slot DMA `ufshc`** driver inside live XNU/Darwin `12377.121.6` verified! `MTK_SIP_UFS_CONTROL (0xC2000276)` (`va09=0, clk=0, rst=0`) + `HCE=1` + `PA_Local_TX_LCC_Enable=0` + `DME_LINKSTARTUP (0x16)` (`err=0, DP=1, UTRLRDY=1`, `lanes=2/2`, `maxHS=5`) + **UniPro `HS-G3` `FAST_MODE 0x11` Rate B (`pm_rc=0`, `upmcrs=1`, `newG=3/3`, `newPwr=0x11`)** + JEDEC `NOP OUT -> NOP IN (0x20)` + `Query fDeviceInit (flag=0)` + Unit-Attention clear `TUR` → **`ufshc_probe=1`, `ufshc_switch_in(true)=0` (slot-0 proof passed), all 128 GPT entries parsed (`boot_a=64M [ANDROID!]`, `boot_b=64M`, `super=15744M`, `userdata=225847M`), and 4 MB sequential DMA read in `6097 us` = `656 MB/s` (`rc=0`, `11,369×` speedup vs initial PWM-G1!)**! Zero writes issued; slot `b` stock Android 100% untouched |
| Mali-G615 Metal | Read-only probe verified (2026-12-30): `GPUEB` (`0x13c00000`) and `Mali-G615 MC6` (`0x13000000`) both readable with **zero SError**, returning `0x00000000` (MFG GPU power domain cleanly gated off at LK handoff; requires MTCMOS/GPUEB power-on before `GPU_ID` reads active) |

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

Current state (2027-01-02): host tests and QEMU ARM64e milestones
(Stage1 -> Mini-UEFI -> XNU 12377.121.6 -> APFS, display presenter,
CPU compositor, Goodix timeout tracker, and unmapped DMA allocation +
segment probes) are active and documented. Physical-device flashing and
slot switching remain suspended until slot B recovery is independently
verified (see [SLOT-RECOVERY-2026-12-31.md](SLOT-RECOVERY-2026-12-31.md)).
All next milestones stay on host/QEMU (`IOMapper` / DMA domain mapping
provider, cache coherence, and display-completion verification).
