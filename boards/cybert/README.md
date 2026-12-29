# Motorola Edge 60 Pro (`cybert`)

| | |
| --- | --- |
| Device | Motorola Edge 60 Pro, XT2507-1 RETBR |
| SoC | MediaTek MT6897 (Dimensity 8350 Extreme), Mali-G615 MC6; `soc.dtsi` |
| State | Skeleton only, 2026-12-28. Nothing has booted on the phone; bootloader still locked. |

## State

"Compiles", "passes host tests" and "seen on the phone" are different
statements. So far only the first two exist, and only off-device
(docs/PHASE1.md): loaders build, kernel builds from source and boots
in QEMU to its console shell.

| What | State |
| --- | --- |
| Boot on phone | Not attempted |
| Board package | Skeleton: name/soc/features/backlight placeholder |
| SoC addresses (GIC, UFS, io window) | Not filled: need live device tree |
| Touch, buttons, brightness, thermal | Not started |
| GPU / Metal (Mali-G615) | Not started; Scion mali-metal is G72 reference only |
| Sound, camera, Wi-Fi, modem, NFC | Not started |

## Where values will come from

Phase 0 inventory (docs/PHASE0.md) for the confirmed facts: variant,
RAM, storage, display size, Android build, kernel version. Block
addresses must come from the cybert live device tree and the MT6897
vendor kernel device tree, cross-checked; the device tree itself is
never committed. No address in this package is guessed: unknown keys
stay commented as TODO.

## What a boot needs besides this package

An unlocked bootloader or a verified temporary-boot path for this
exact variant/patch, a MediaTek loader/UEFI route (none exists for
cybert yet), the MT6897 driver families listed in soc.dtsi, and a
verified recovery path (Motorola Software Fix recognition + backup)
before anything invasive. Nobody can reproduce a phone boot from this
package today; that is the honest state.

## Notes

- Do not use A/B slots as dual boot: they share userdata.
- Apple ID / iCloud / App Store / iMessage are not goals of the
  upstream projects and are not promised here.

## Validation (2026-12-28)

Copied into a local HakiOS checkout and checked with its own tool:
`tools/boards.py doctor cybert` refuses the package for exactly the
expected reasons: `gic-dist`, `gic-redist` and `core-shift` missing in
soc.dtsi platform { }, plus the later UEFI/loader sections. That is
the correct state for a skeleton: the next values must come from the
device tree, not from guessing.

## SoC values filled (2026-12-28, the owner approved processing sources)

From the MT6897 vendor device tree of a sibling device
(hoshiyomiX/android_kernel_infinix_gt30pro @ c14e96b,
mt6897.dts): GIC distributor 0x0c400000, redistributor 0x0c440000
(size 0x200000), UFS host 0x112b0000, 8 cores with reg encoding
0x000..0x700 (core-shift 8), small cores cpu0-3 (A510), PSCI method
smc. The cybert device tree (Motorola-MT6897-Devs @ 4fc5436) confirms
usb0 at 11201000 in its kernel cmdline, matching the vendor tree.
Board wiring (panel, touch, PMIC) is not taken from the sibling.

Validation now: `tools/boards.py check` passes (3 boards, 3 SoCs) and
`doctor cybert` reports Step 1 ok; remaining are UEFI port, loader
section and io-base/io-size, all of which need the boot path work,
not more paper values. Values still need cross-checking against the
cybert live device tree before any boot.
