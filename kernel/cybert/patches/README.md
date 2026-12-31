# XNU / HakiOS Reproducible Bring-Up Patches for `cybert` (Motorola Edge 60 Pro, MT6897)

These are the exact minimal, open-source changes applied on top of upstream
`hakios-xnu-kernel` to boot **Darwin Kernel Version 12377.121.6 + APFS +
`/sbin/launchd` (PID 1)** on the physical Motorola Edge 60 Pro (`XT2507-1 RETBR`)
via `loader/mt6897/` (Mini-UEFI PE32+ host + `XNULOADER v3`, no EDK2 required):

1. **`arch/arm64/boot/src/console.c` (`SCTLR_EL1.C` guard)**
   - Skip `dc cvac` / `dc civac` in `flush_dcache()`, `clean_dcache()`, and
     `clean_mapped_dcache()` when D-cache is disabled (`(SCTLR_EL1 & (1<<2)) == 0`).
   - Prevents MT6897 ATF/TEE firewall Data Abort (`ESR=0x92000000` at `FAR=0x48800000`).
   - Build `loader.efi` with `LOADER_CFLAGS="-mstrict-align"` for MMU-off execution.

2. **`osfmk/console/video_console.c` (opaque 32-bit alpha `0xFF000000`)**
   - OR `0xFF000000U` into `vc_color_fore` and `vc_color_back` when `vinfo.v_depth == 32`.
   - Required by MT6897 `DISP_OVL` so white XNU console text is visible on the `1220×2712` pOLED.

3. **`osfmk/arm64/sleh.c` (lock-free 1x boot SError guard)**
   - On `source == PLAT_ERR_SRC_ASYNC`, absorb a single spurious bootloader-pending
     SError on first interrupt unmask; panic with `esr`, `far`, and `pc` if a second occurs.

4. **`osfmk/arm64/psci_smp.c` (pure `cntpct_el0` secondary wait)**
   - Replace `delay_for_interval(1, NSEC_PER_MSEC)` inside `psci_smp_start_cpu()` with a pure `cntpct_el0` busy-wait loop (with `FlushPoC_DcacheRegion` fault polling).
   - Fixes the MT6897 early timer-unmask deadlock when booting secondary cores: **`CYBERT SMP READY: 8/8 (RRRRRRRR)`** across all 4× Cortex-A510 & 4× Cortex-A715 cores!

5. **`bsd/dev/board/drivers.c` (`cybert_mt6897_probe`)**
   - Runs only when `board->name == "cybert"`.
   - Probes via `ml_io_map`:
     - **UFS 4.0** (`0x112b0000`, `VER=0x0400`, `CAP=0x55c7051f`): `MTK_SIP_UFS_CONTROL (0xC2000276)` (`va09=0, clk=0, rst=0`) + `HCE=1` + `DME_SET(0x155E, 0)` + `DME_LINKSTARTUP (0x16)` (`lanes=2/2, maxHS=5`) + **UniPro `HS-G3` `FAST_MODE 0x11` Rate B (`pm_rc=0, upmcrs=1, newG=3/3`)** + JEDEC `NOP OUT -> NOP IN (0x20)` + `Query fDeviceInit (flag=0)` + Unit-Attention clear `TUR` → native 32-slot **`ufshc_probe=1`, `ufshc_switch_in(true)=0`, all 128 GPT entries (`boot_a=64M [ANDROID!]`, `boot_b=64M`, `super=15744M`, `userdata=225847M`), 4 MB sequential DMA read = `6097 us` (`656 MB/s`, `rc=0`)**; zero writes
     - **GPIO** (`0x10005000`, Goodix GT9916S `IRQ 9`, `RST 60`, `VDD 183`, SPI2 pinmux `GPIO 11..14 func 1`)
     - **SPI2** (`0x11012000`, `mediatek,mt6985-spi`, FIFO xfer `rc=0`)
     - **SPMI-PMIF** (`0x1cc04000`, SWINF2 `0x880`, **`opc=3` `PMIF_CMD_EXT_REG_LONG`**): full bus scan verified live (`SID 4 = MT6363 0x6340`, `SID 5 = MT6368 0x6830`, `SID 6/7/8 = 0x1511`, `SID 9 = MT6685 0x8530`)
     - **LVTS Thermal** (`0x10315000`, `MSR0..3 = 0x3c3c 0x3c3e 0x3c51 0x3c59`, all 4 die sensors live)
     - **USB0 / SSUSB** (`0x11201000`, `r00=0x20`, `r04=0xff`, `r10=0x20`, powered and responding read-only)
     - **GPUEB / Mali-G615 MC6** (`0x13c00000` / `0x13000000`, readable with zero SError; returns `0` because MFG power domain is gated off at LK handoff)
     - **Live Dashboard** (`kernel/cybert/cybert_dash.h`): 3-page interactive (`1:SYS`, `2:UFS`, `3:BUS`) open-source `1220×2712` pOLED system dashboard (`VM_WIMG_WCOMB`, 64-bit writes, zero overlap, live `UPTIME` + `LVTS` + heartbeat bar, **physical button switching verified live via `MT6363_TOPSTATUS = 0x1e` over `SPMI opc=3`**)

## Build & Pack Flow (WSL2 Ubuntu 24.04)

```bash
# 1. Build loader.efi with cybert board package and -mstrict-align
LOADER_CFLAGS="-mstrict-align" arch/arm64/boot/build.sh

# 2. Build XNU kernel (LLVM 20 + local iPhoneOS16.5.sdk outside Git)
XNU_CLANG_DIR=/usr/lib/llvm-20/bin DARWIN_SDK=~/xnu-build/sdks/iPhoneOS16.5.sdk \
    TOOLCHAIN=llvm ./kernel/build.sh

# 3. Build open-source APFS PID 1 ramdisk (zero Apple files)
XNU_CLANG_DIR=/usr/lib/llvm-20/bin ./tools/qemu-root.sh ~/xnu-build/root-cybert.img

# 4. Package XNUP payload + MT6897 Stage-1 + Mini-UEFI + XNULOADER v3
python3 arch/arm64/boot/mkpayload.py -o ~/xnu-build/payload-cybert.bin \
    kernel=~/xnu-build/xnu-12377-hakios/BUILD/obj/mach.development.bcm2837 \
    ramdisk=~/xnu-build/root-cybert.img \
    --cmdline "-v debug=0x144 keepsyms=1 cpus=1 rd=md0"

sh loader/mt6897/build.sh \
    --with-efi /path/to/loader.efi \
    --with-payload ~/xnu-build/payload-cybert.bin
```
