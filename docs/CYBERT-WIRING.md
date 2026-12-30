# cybert board wiring notes (2026-12-28)

From the public LineageOS device tree
(Motorola-MT6897-Devs/android_device_motorola_cybert @ 4fc5436),
read as text. Board-level facts only; nothing from the phone itself.

- Touch: FocalTech controller (`focaltech_touch_v3_u_mmi` recovery
  module, plus generic `touchscreen_u_mmi`). Different from the
  TB375FC's Novatek NT36532 SPI touch: touch driver is new work,
  bus/pins still to confirm from the live device tree.
- Fingerprint: multi-source HALs (FPC, Goodix, Egis) -- exact sensor
  on this unit unknown, late-stage anyway.
- NFC: NXP (`vendor.nxp.nxpnfc`, ST NFC manager package present).
- Display: 2712x1220 (Phase 0), HDR, vendor props mention PQ/HDR10
  panel handling; panel part number not in the device tree.
- Kernel: GKI, boot image with DTB included, base 0x40000000,
  pagesize 4096, cmdline `bootopt=64S3,32N2,64N2` and
  `androidboot.usbcontroller=11201000.usb0` (matches MT6897 vendor
  tree ssusb address).
- Prebuilt kernel flow in LineageOS: vendor modules from
  vendor_dlkm/system_dlkm lists in the device tree.

## Reuse map from TB375FC (same MT6897)

Their PORTING_MATRIX (from MT6768 loader to MT6897) is the template
for our own: most of the loader and kernel patches reuse as-is or
with parameters (GIC redistributor size 0x200000, core<<8, TOPRGU
0x1c00a000, OVL 0x14402000 two pipes); new work was UFS, touch,
SPMI PMIC, CSF GPU, gen4m wireless. For cybert the SoC parts carry
over; the board parts (FocalTech touch, Motorola panel/PMIC wiring,
LK/AVB behaviour, modem present unlike the tablet) are the delta.

Licence note from their matrix, applies to us too: Linux vendor
drivers are GPL-2.0 reference reading only, not copyable into
XNU/HakiOS code.

## Update 2026-12-29

- PMIC/charger part numbers are not named in the public cybert
  device tree configs searched so far. The TB375FC (same SoC) uses
  MT6363/MT6368/MT6319/MT6685 PMICs, MT6375 charger and MM8013
  gauge, and runs mainline Linux 7.2 (buntOS) -- a SoC-level
  reference only, not evidence for cybert's board.
- A second UniXNU port on the same tablet runs a macOS desktop,
  further evidence MT6897 is well explored by the community.
- Still unknown for cybert: panel part, PMIC/charger/gauge parts,
  touch bus/pins, connsys variant. Live device tree is the source
  that settles these; public configs do not.

## Device tree found (2026-12-29)

The cybert vendor device tree is public in
Motorola-MT6897-Devs/android_kernel_motorola_cybert-modules
@ a625fdc, arch/arm64/boot/dts/mediatek/: base mt6897.dts plus
mt6897-cybert-{evb,dvt,dvt2,pvt,jp-*,prc-*}-overlay.dts and
cybert-{touch,display,charger,audio,fps,ntc}.dtsi. Read as text;
not copied into this repo.

Confirmed from it:
- GIC/UFS addresses match boards/cybert/soc.dtsi (ufshci@112b0000).
- Panels (multi-source): CSOT NT37706 and Tianma VT D6126A.
- Touch follows panel: FocalTech on Tianma, Goodix GT9916S on CSOT;
  both IRQ GPIO 9, reset GPIO 60, VDD GPIO 183.
- Charger MT6375 (mt6375_chg), PMIC rail MT6368 (vtp supply),
  wireless charger CPS at I2C 0x38.
- PVT overlay exists, matching the owner's PVT hardware.

More from the same tree:
- Audio: TFA98xx speaker amp, FSA4480 USB-C switch.
- Fingerprint: Goodix or Egis (multi-source, as before).
- Camera: MediaTek imgsensor, DW9784 tele VCM, SGM37864 flash LED.
- NFC multi-source: NXP PN5xx (I2C 0x28/0x29) or ST ST21NFC (0x08).
- SAR sensor Semtech SX937x, HL7603 regulator.
- Wireless: connsys MT6685 (mediatek,mt6685-consys, wifi@18000000),
  same chip family as the TB375FC sibling.

## Exact-build dtbo analysis (2026-12-29)

dtbo.img from the owner's exact A171VVH.36-27 firmware
(kept local, never published): 12 DT overlays. Both panels
present (csot,nt37706 and tm,vtd6126a), so multi-source is
confirmed in the exact build; the unit's variant still
needs the live device tree. Touch buses in `fragment@78`:
BOTH `goodix,gt9916S` (`goodix_ts_spi@0`, CS 0) and
`focaltech,fts` (`focaltech@1`, CS 1) sit on the same SPI
controller (corrected 2026-12-29 from direct `dtbo.img`
parse). Goodix fingerprint (`goodix,goodix-fp`) is present
in `fragment@56`/`fragment@57`.

Backlight in the exact build is mediatek,disp-conn-leds /
mtk_leds with max/min-brightness (no longer a "soft"
placeholder). Exact-build overlays also confirm: TFA98xx
amp (I2C 0x34/0x35), FSA4480 USB-C switch (0x42), ST21NFC,
Semtech SX937x SAR, HL7603 regulator, DW9784 tele VCM,
SGM37864 flash (0x63), MT6368. Buttons/RTC are not in the
overlays; they live in the base tree.

Base device tree lives in vendor_boot.img (DTB ~400 KB;
boot.img is kernel-only, header v4). Buttons: gpio-keys
node in the base tree. RTC: mt6685_rtc under SPMI
0x1cc04000, same MT6685 family as connsys. Firmware files
stay local, never published.

Buttons also route through the MT6363 PMIC keys
(mt6363keys / mediatek,mt6363-keys) besides gpio-keys.
Display pipeline blocks in the base DTB include
disp-ccorr 0x14005000, disp-chist0 0x14006000,
disp-color 0x14208000, disp-dither 0x1420a000 and
disp1-wdma1 0x1421c000. Reserved-memory regions include
ccci modem and ssmr CMA areas.

Exact-build base DTB (`vendor_boot.img`, `A171VVH.36-27`, inspected
read-only 2026-12-29; file stays local) additionally confirms:
- SPMI bus `0x1cc04000` (`spmi-pmif-mpu@1cc04900` size `0x500`) slaves:
  - SID `4`: MT6363 main PMIC (`pmic@4`)
  - SID `5`: MT6368 second PMIC (`second_pmic@5`, codec/accdet/consys)
  - SID `6`, `7`, `8`: MT6319 extbucks (`mt6319@6..8`)
  - `mt6685_mfd`: MT6685 (`mt6685_rtc` + `mt6685-consys`)
- SoC blocks matching `boards/cybert/soc.dtsi` and MMIO drivers:
  - `gpio@10005000` (`0x1000`), `ufshci@112b0000` (`0x3000`),
    `systimer@1cc10000` (`0x1000`), `mem-mapped-systimer@1cc13000`,
    `lvts@10315000` (`mediatek,mt6897-lvts` thermal, `0x1000`)
  - SPI bus assignments from `dtbo.img` `__fixups__`: `spi2` = touch
    (`fragment@78`, Goodix CS0 + FocalTech CS1), `spi1` = fingerprint
    (`fragment@56`, `goodix,goodix-fp` CS0)
  - Display pipes: `dsi@1400d000` / `dsi@1420d000`, `ovlsys-config@14400000`,
    `disp-ovl0..3` (`0x14402000..0x14405000`),
    `disp1-ovl0..3` (`0x14602000..0x14605000`)
- `lk.img` string audit (read-only) shows active `ramoops`/`pstore`/`mrdump`
  and `AVB`/`vbmeta` handling, confirming LK injects crash/log regions into
  the live FDT and checks AVB footers on `boot_a`.

## Confirmed on the physical phone (2026-12-30, read-only `adb`)

Verified directly on the owner's unlocked `XT2507-1 RETBR` (`PVT`,
`A171VVH.36-27`, `ro.boot.slot_suffix=_b`, `ro.boot.verifiedbootstate=orange`,
`ro.boot.flash.locked=0`):

- **Physical touch IC (settles multi-source)**: `goodix_ts` (`/dev/input/event10`,
  module `goodix_brl_u_mmi` = **Goodix GT9916S Berlin-D** on `spi_mt65xx` `spi2` CS0),
  pairing with the **CSOT NT37706** `1220x2712` video-mode pOLED panel.
- **Live `ramoops` physical layout** (from `/proc/cmdline`):
  - `ramoops.mem_address = 0x48090000`
  - `ramoops.mem_size = 0xe0000` (896 KiB)
  - `ramoops.pmsg_size = 0x80000` (512 KiB)
  - `ramoops.console_size = 0x40000` (256 KiB)
  - `console = ttynull` (production UART silent)
- **Additional live modules/inputs confirmed**: `goodix_fp` (`gf-keys`, `spi1`),
  `mtk-pmic-keys` (`MT6363`), `mtk-kpd`, `gpio-keys`, `snd_soc_tfa9864`,
  `mt6897-mt6368` audio codec, `mali_kbase_mt6897_r44`, `wlan_drv_gen4m_6897`,
  `bt_drv_6897`.
