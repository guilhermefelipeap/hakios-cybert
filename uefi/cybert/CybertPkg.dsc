## @file
#  CybertPkg.dsc — Mu-Silicium UEFI platform description for Motorola Edge 60 Pro
#  (cybert, XT2507-1 RETBR, MediaTek MT6897, Mali-G615 MC6, 12 GB RAM).
#
#  Target integration: drop into Mu-Silicium Platforms/MediaTek/CybertPkg/
#  and wire DarwinBoot DXE + SimpleFbDxe once live framebuffer PA is captured.
##

[Defines]
  PLATFORM_NAME                  = CybertPkg
  PLATFORM_GUID                  = 52659943-3780-488a-bb90-689725070001
  PLATFORM_VERSION               = 0.1
  DSC_SPECIFICATION              = 0x0001001A
  OUTPUT_DIRECTORY               = Build/CybertPkg
  SUPPORTED_ARCHITECTURES        = AARCH64
  BUILD_TARGETS                  = DEBUG|RELEASE
  SKUID_IDENTIFIER               = DEFAULT
  FLASH_DEFINITION               = CybertPkg/CybertPkg.fdf

[PcdsFixedAtBuild.common]
  # Device identity
  gCybertTokenSpaceGuid.PcdCybertFbWidth|1220
  gCybertTokenSpaceGuid.PcdCybertFbHeight|2712
  gCybertTokenSpaceGuid.PcdCybertCoreCount|8
  gCybertTokenSpaceGuid.PcdCybertCoreShift|8

  # ARM GICv3 (confirmed from A171VVH.36-27 stock DTB & TB375FC MT6897)
  gArmTokenSpaceGuid.PcdGicDistributorBase|0x0C400000
  gArmTokenSpaceGuid.PcdGicRedistributorsBase|0x0C440000

  # ARM Generic Timer (MT6897 13 MHz systimer)
  gArmTokenSpaceGuid.PcdArmArchTimerFreqInHz|13000000
  gArmTokenSpaceGuid.PcdArmArchTimerSecIntrNum|29
  gArmTokenSpaceGuid.PcdArmArchTimerIntrNum|30
  gArmTokenSpaceGuid.PcdArmArchTimerVirtIntrNum|27
  gArmTokenSpaceGuid.PcdArmArchTimerHypIntrNum|26

  # DRAM base & UEFI FD load region (safe above 0x40000000 stage-1 image)
  gArmTokenSpaceGuid.PcdSystemMemoryBase|0x40000000
  gArmTokenSpaceGuid.PcdSystemMemorySize|0xC0000000
  gArmTokenSpaceGuid.PcdFdBaseAddress|0x42000000
  gArmTokenSpaceGuid.PcdFdSize|0x00300000

[LibraryClasses.common]
  PlatformMemoryMapLib|CybertPkg/Library/PlatformMemoryMapLib/PlatformMemoryMapLib.inf
