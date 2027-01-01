# HakiOS Cybert

Experimental bare-metal XNU/Darwin bring-up for the Motorola Edge 60 Pro (`cybert`, MediaTek MT6897 / Dimensity 8350 Extreme, Mali-G615 MC6).

The goal is a real dual-boot experience: choose Android or iOS at power-on and, when iOS is selected, run XNU directly on the hardware without a Linux/Android kernel underneath during the session.

## Status

Phase 0 inventory is complete for XT2507-1 RETBR on A171VVH.36-27. The owner unlocked the bootloader on 2026-12-29; no partition has been written by this project. Exact stock firmware is archived locally on the owner's PC, never published.

See [docs/PLAN.md](docs/PLAN.md) and [docs/PHASE0.md](docs/PHASE0.md).

## Upstream and references

- HakiOS: https://github.com/oosexgang/hakios-xnu-kernel
- Scion: https://github.com/Scion-Project/scion-kernel
- Motorola MT6897 community trees: https://github.com/Motorola-MT6897-Devs

This repository does not contain Apple firmware, IPSW files, system images, vendor firmware, device identifiers, or private backups.

## Safety

This is a research project, not a ROM. Do not unlock a bootloader, use an exploit, or write partitions based on this repository until the exact variant, build, recovery firmware, and backup path are documented and tested.

## Contributing

Hardware facts must cite their source. Claims must distinguish clearly between:

- seen on the physical phone;
- built but not run;
- run only in QEMU or host tests.

Never commit Apple files, vendor firmware, serial numbers, IMEI, or private logs containing identifiers.
