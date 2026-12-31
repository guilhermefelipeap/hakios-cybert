# HakiOS on Motorola Edge 60 Pro (`cybert`, MT6897)

**Open-source XNU / Darwin (`12377.121.6`)** + **APFS** + **`/sbin/launchd` (PID 1)** + **interactive 4-page `1220×2712` pOLED Dashboard** running bare-metal on a real **Motorola Edge 60 Pro (`cybert`, `XT2507-1 RETBR`, MediaTek Dimensity 8350 Extreme / `MT6897`, 12 GB LPDDR5X, 256 GB UFS 4.0)**.

All on-device tests ran strictly on inactive **slot `a`** (`vbmeta_a` + `boot_a`) with **zero writes to UFS**; stock Android on **slot `b`** (`A171VVH.36-27`) remained **100% untouched** throughout bring-up. No Apple or Motorola proprietary binaries are included in this repository.

**Contents:** [Status](#status) · [Latest verified metrics](#latest-verified-metrics) · [Repository layout](#repository-layout) · [Quick start (open-source)](#quick-start-open-source) · [Restore stock Android](#restore-stock-android) · [Open items](#open-items)

## Off-device diagnostics

[Stage1, XNU, APFS and the interactive panel](docs/STAGE1-XNU-QEMU.md) covers the
Linux/WSL setup and the required sibling source tree. Run `make test` for the
host tests, `make panel-preview` for an offline WebAssembly demo with sample
data, or `make test-goodix-panel CPUS=4` for the 64-cell synthetic touch test
on QEMU. The QEMU integration tests require local kernel and loader artifacts.

The board test checks the OVL framebuffer pitch and 36-bit address range
independently of the Mali shader, L2 and MCU status. Register reads are
mocked. These checks establish neither GPU rendering nor physical touch
operation. The diagnostic panel draws on the CPU.

## Status

| Subsystem | Status | Verified details (real device, 2026-12-30) |
| --- | --- | --- |
| Bootloader / chainloader | **works** | `MT6897 LK → loader/mt6897 Stage-1 PIE → Mini-UEFI PE32+ Shim → XNULOADER v3` (`platform cybert`, no EDK2 required) |
| XNU / Darwin kernel | **works** | `Darwin Kernel Version 12377.121.6`, `BSD root: md0`, open-source `APFS`, `/sbin/launchd` (PID 1) |
| CPU SMP | **works** | **`CYBERT SMP READY: 8/8 (RRRRRRRR)`** — 4× Cortex-A510 (`0x000..0x300`) + 4× Cortex-A715 (`0x400..0x700`), pure `cntpct_el0` wait in `psci_smp_start_cpu()` |
| Timer / GICv3 | **works** | `CNTFRQ = 13 MHz` (`0x00c65d40`), `GICv3` (`0x0c400000`, 992 SPIs), `PSCI 1.1` (`0x00010001` via SMC) |
| Display (`pOLED`) | **works** | CSOT NT37706 `1220×2712`, `FB = 0xfd91f000`, `stride = 1248×4 = 4992 B`, opaque `0xFF` alpha, `VM_WIMG_WCOMB` 64-bit writes |
| Interactive Live UI | **works** | [`kernel/cybert/cybert_dash.h`](kernel/cybert/cybert_dash.h) — 4-page dashboard (`1:SYS`, `2:UFS`, `3:BUS`, `4:GPT` live 12-partition read-only browser), zero text overlap, live `UPTIME` + `LVTS` + animated pulse bar |
| Physical buttons | **works** | Live page switching verified via **`MT6363_TOPSTATUS = 0x1e`** over `SPMI opc=3` |
| UFS 4.0 (256 GB) | **works** | Native **32-slot DMA `ufshc`** (`0x112b0000`), `MTK_SIP_UFS_CONTROL (0xC2000276)`, UniPro **`HS-G3` `FAST_MODE 0x11` 2 lanes Rate B** (`pm_rc=0, upmcrs=1, newG=3/3`), **128/128 GPT parsed**, **4 MB sequential DMA read = `656–675 MB/s`** (`rc=0`, **zero writes**) |
| SPMI-PMIF / PMIC | **works** | `SWINF2 @ 0x1cc04880` (`opc=3`, `PMIF_CMD_EXT_REG_LONG`): `SID 4 = MT6363 (0x6340)`, `SID 5 = MT6368 (0x6830)`, `SID 6/7/8 = MT6315/16 (0x1511)`, `SID 9 = MT6685 (0x8530)` |
| Thermal (`LVTS`) | **works** | `0x10315000`, `MSR0..3 = 0x3c3c 0x3c3e 0x3c51 0x3c59` (4/4 live die sensors) |
| USB3 (`xHCI`) | **probed** | `xHCI 1.10` at `0x11200000` (`ver=0x110`, `cap=32`, `slots=15`, `hcc=0x1400f99`) |
| GPIO / SPI2 / Touch | **probed** | Goodix GT9916S (`IRQ9=1`, `RST 60`, `VDD 183`, pinmux `GPIO 11..14 func 1`, `spi2@11012000` CS0 `st1=0x1 rc=0`); `mt6368_vtp` offset still open |
| GPU (`Mali-G615 MC6`) | **probed** | `GPUEB @ 0x13c00000` and `Mali @ 0x13000000` readable with **zero SError**; `0x00000000` while `MFG` power domain is gated off at LK handoff |
| Wi-Fi / BT / Audio / Camera | **not yet** | Out of scope for current bring-up phase |

## Latest verified metrics

- **Boot chain**: `MT6897 LK → boot_xnu_cybert.img (6.7 MB, boot v4, no AVBf) → XNU 12377.121.6 → APFS → /sbin/launchd → 4-page Live Dashboard`.
- **UFS 4.0 speedup**: `69,317,018 us` (`0.06 MB/s`, initial PWM-G1 + `msleep`) → `6,929,888 us` (`0.58 MB/s`, `ufshc_read_spin`) → **`6,097 us` (`656–675 MB/s`, UniPro `HS-G3` 2 lanes)** — **`11,369×` faster**, zero writes.
- **GPT LUN 2 (128/128 entries)**: `boot_a = 64 MB [ANDROID!]`, `boot_b = 64 MB`, `super = 15,744 MB`, `userdata = 225,847 MB`.
- **Host tests**: 23/23 driver model & MMIO mock test suites passing (`sh drivers/tests/run-all.sh`).

## Repository layout

```text
hakios-cybert/
├── boards/cybert/          # Board & SoC DTSI definitions (mt6897)
├── docs/                   # Status, wiring, recovery, and bring-up notes
├── drivers/                # 15 freestanding AArch64 drivers + 23 host tests
├── kernel/cybert/          # Board init, cybert_dash.h (4-page UI), reproducible patch notes
├── loader/mt6897/          # Stage-1 PIE chainloader, PE32+ loader, Mini-UEFI shim
├── payload/fbdiag/         # Minimal bare-metal framebuffer diagnostic payload
├── tools/                  # Image verification & packaging utilities
└── uefi/cybert/            # EDK2 platform package description
```

## Quick start (open-source)

```bash
# 1. Build loader.efi with -mstrict-align (MMU-off Device-memory safety)
LOADER_CFLAGS="-mstrict-align" arch/arm64/boot/build.sh

# 2. Build XNU kernel (LLVM 20 + local SDK headers outside Git)
XNU_SRC=/home/felli/xnu-build/xnu-12377-hakios \
XNUDEPS=/home/felli/xnu-build/xnu-12377-hakios-deps \
DARWIN_SDK=/home/felli/xnu-build/sdks/iPhoneOS16.5.sdk \
XNU_CLANG_DIR=/usr/lib/llvm-20/bin \
TOOLCHAIN=llvm ./kernel/build.sh

# 3. Build open-source APFS PID 1 ramdisk (zero Apple files)
XNU_CLANG_DIR=/usr/lib/llvm-20/bin ./tools/qemu-root.sh /home/felli/xnu-build/root-cybert.img

# 4. Pack payload + boot_xnu_cybert.img (Android boot v4 without custom AVBf)
python3 arch/arm64/boot/mkpayload.py -o /home/felli/xnu-build/payload-cybert.bin \
  kernel=/home/felli/xnu-build/xnu-12377-hakios/BUILD/obj/mach.development.bcm2837 \
  ramdisk=/home/felli/xnu-build/root-cybert.img \
  --cmdline "-v debug=0x144 keepsyms=1 cpus=8 park_small=0 rd=md0"

sh loader/mt6897/build.sh \
  --with-efi /home/felli/xnu-build/hakios/arch/arm64/boot/loader.efi \
  --with-payload /home/felli/xnu-build/payload-cybert.bin
```

Flash strictly to inactive **slot `a`** (official Motorola `fastboot.exe` v35.0.2):

```powershell
$fb = "C:\Program Files\Software Fix\fastboot.exe"
& $fb flash boot_a loader\mt6897\build\boot_xnu_cybert.img
& $fb set_active a
& $fb reboot
```

## Restore stock Android

```powershell
$fb = "C:\Program Files\Software Fix\fastboot.exe"
$rom = "C:\ProgramData\RSA\Download\RomFiles\CYBERT_G_SYS_A171VVH.36_27_subsidy_DEFAULT_regulatory_DEFAULT_cid50_CFC.xml"
& $fb set_active b
& $fb flash vbmeta_a "$rom\vbmeta.img"
& $fb flash boot_a "$rom\boot.img"
& $fb reboot
```

## Open items

- Separate `Power` / `Vol+` / `Vol-` key events on `MT6363` for bidirectional Dashboard navigation.
- UFS 4.0 `HS-Gear 4/5` calibrated link training and read-only partition exposure to open-source userspace.
- Confirm `mt6368_vtp` (`MT6368`, SID 5) register offset from open-source kernel documentation to power Goodix GT9916S.
- `GPUEB` (`0x13c00000`) / `MFG` power domain bring-up for `Mali-G615 MC6`.

## License & scope

This repository contains only open-source bring-up code and documentation for the Motorola Edge 60 Pro (`cybert`, `MT6897`). Apple iOS IPSW / proprietary rootfs images and Motorola vendor firmware are never included, extracted, or redistributed here.
