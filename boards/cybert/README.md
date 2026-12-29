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
