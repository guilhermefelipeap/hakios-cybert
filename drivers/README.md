# cybert drivers: skeleton and reuse map

Written 2026-12-29 from the wiring map (docs/CYBERT-WIRING.md)
and the HakiOS upstream driver tree. Nothing here runs on the
phone; this is the structure the code will follow, one family
at a time, each proven in QEMU/workbench before any boot.

## Already in HakiOS upstream, reusable protocol layer

- Touch: drivers/board/goodix.c speaks Goodix GT9916
  ("Berlin-D") and FocalTech FT3680 over SPI; ft5x06.c speaks
  FocalTech FT5x06-family over I2C. cybert's touch is Goodix
  GT9916S (CSOT panel) or FocalTech (Tianma panel), IRQ GPIO 9,
  reset GPIO 60. The chip protocols transfer; the bus layer
  does not (upstream is Qualcomm GENI/RPMh, cybert needs
  MediaTek SPI/I2C, pinctrl and PMIC supplies).
- Battery/backlight/buttons/hid frameworks exist upstream
  (battery.c, backlight.c, buttons.c, hid.c) with Qualcomm
  backends; cybert backends are new (MT6375 charger, MT6368
  PMIC rail).

## New MediaTek families (no upstream equivalent)

| Family | cybert hardware | Notes |
|---|---|---|
| clocks/power | MT6897 SPM/DVFS | cpufreq-hw proven on TB375FC |
| pinctrl/GPIO | MT6897 | touch IRQ/reset first users |
| PMIC/charger | MT6368 rail, MT6375 charger | SPMI; CPS wireless later |
| display | CSOT NT37706 / Tianma VT D6126A, 2712x1220 | DSI timings from live DT |
| touch bus | MTK SPI/I2C + GPIO 9/60 | protocol from upstream goodix/ft5x06 |
| UFS | ufshci 0x112b0000 | proven on TB375FC, same SoC |
| USB | ssusb 0x11201000 | gadget first (logs/screenshot) |
| connsys | MT6685 Wi-Fi/BT | gen4m family; TB375FC reached scan/WPA2 |
| audio | TFA98xx amp, FSA4480 switch | later |
| NFC | NXP PN5xx / ST21NFC | later |
| fingerprint | Goodix / Egis | later, variant unknown |
| camera | MTK imgsensor, DW9784 VCM | later |
| GPU | Mali-G615 CSF + PanVK/Metal bridge | TB375FC precedent, same GPU |
| modem | MT6897 baseband | last, if ever |

## Order

1. pinctrl/GPIO + PMIC supplies (everything else needs them)
2. display framebuffer (GOP-style, as TB375FC) + backlight
3. touch bus + upstream protocol
4. UFS read-only, USB gadget
5. battery/thermal/cpufreq
6. GPU, connsys, audio, rest
