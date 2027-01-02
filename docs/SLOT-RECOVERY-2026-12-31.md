# Slot recovery review (2026-12-31)

## Current evidence

Owner-provided ADB readings report active slot A, Virtual A/B enabled,
Magisk 31.1 root, and Android properties green/locked. These properties
are not independent confirmation of the bootloader state. Boot Control
HAL is registered; bootctl is not available, so bootability metadata
and the reason for the zero-filled partitions remain unknown.

| Partition | A vs local RSA package | B (owner-provided hashes) |
|---|---|---|
| boot | Exact match | 64 MiB zero-filled |
| init_boot | Modified; Magisk components found | 8 MiB zero-filled |
| vendor_boot | Different ramdisk and table; same DTB | 64 MiB zero-filled |
| dtbo | Different | Matches RSA SHA-256 |
| vbmeta | Matches RSA with zero padding | Same as A |
| vbmeta_system | Matches RSA with zero padding | Same as A |

The three B hashes match independently computed hashes of zero-filled
buffers of the respective lengths. This is strong evidence of zero
content as read through Android, not a direct fastboot verification.
A previous report of a bootable stock slot B is historical and cannot
be relied on now.

All six slot A backups (160 MiB total) were checked locally against the
owner-provided partition hashes. The A init_boot image matches the
existing local modified image byte for byte. The RSA package metadata
matches build A171VVH.36-27 and the six inspected image MD5 values match
its local flash manifest. This does not verify package signatures,
all 54 super chunks, or a complete device recovery.

## Development and recovery status

- Continue host tests, QEMU, and open-source driver development.
- Pause physical-device flash, slot switching and changes to bootloader
  lock state while the working slot A must be preserved.
- Keep historical device results separate from current recovery evidence.
- A recovery procedure needs independent bootloader-mode slot/state
  evidence, a verified backup and an owner-approved recovery plan.
  Official Motorola Software Fix may erase user data; its recovery
  operation has not been tested as part of this review.
- Do not copy slot A to slot B as an assumed fix. Virtual A/B recovery
  also depends on platform and update state beyond these six images.

No on-device writes, slot changes or recovery attempts were made during
this review. Firmware images and device backups remain outside Git.
