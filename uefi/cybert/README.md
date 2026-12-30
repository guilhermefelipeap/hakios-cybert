# `uefi/cybert` — Mu-Silicium MT6897 UEFI Platform Skeleton (`cybert`)

Platform memory map and integration notes for porting **Mu-Silicium + DarwinBoot**
to the Motorola Edge 60 Pro (`cybert`, XT2507-1 RETBR, MediaTek MT6897 / Dimensity
8350 Extreme, 12 GB RAM, 1220×2712 pOLED).

## Architecture (proven on MT6897 sibling TB375FC)

```text
Motorola LK -> loader/mt6897 (stage1, arms TOPRGU 30 s, builds CYB1 handoff)
  -> Mu-Silicium UEFI FD (_FVH, GOP framebuffer + DarwinBoot)
  -> HakiOS XNU (xnu-12377) + boards/cybert
```

## Key MT6897 / `cybert` deltas vs Qualcomm / MT6768

1. **GICv3 shifted by `+0x400000`**: `GICD = 0x0c400000`, `GICR = 0x0c440000`
   (size `0x200000`, 8 cores, `core-shift = 8`).
2. **UART warning**: MT6897 `uart0` is `0x11001000` and `uart1` is `0x11002000`.
   Do **not** let HakiOS/UEFI poll `0x11002000` unconditionally (its clock may be
   gated in production, causing a silent hang).
3. **12 GB DRAM ceiling**: `0x40000000` .. `0x3_4000_0000`. Keep early UEFI
   identity/L1 page tables under 8 GiB or explicitly map the upper 4 GiB bank
   after reading live FDT `/memory`.
4. **Live runtime reservations**: never map/overwrite ATF/TEE/GenieZone,
   `ccci` modem, `ssmr` CMA, `mrdump`/`ramoops`, or active `DISP_OVL` framebuffer
   addresses reported by `fbdiag` / live FDT.

## Files

- `Include/CybertMemoryMap.h`: confirmed physical base addresses and sizes from
  exact `A171VVH.36-27` stock DTB + TB375FC MT6897 SoC reference.
- `loader/mt6897/qemu_stage2_stub.S`: emulated `_FVH` stage-2 target proving the
  binary `stage1_jump_uefi()` + `CYB1` handoff contract in 4-core QEMU AArch64 CI.
