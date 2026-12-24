/** @file
*
*  Copyright (c) 2011-2023, Arm Limited. All rights reserved.
*  Copyright (c) 2026, Dandelion UEFI Project.
*
*  SPDX-License-Identifier: BSD-2-Clause-Patent
*
**/

#include <PiPei.h>
#include <Pi/PiBootMode.h>

#include <Library/PeCoffLib.h>
#include <Library/PrePiLib.h>
#include <Library/PrintLib.h>
#include <Library/PrePiHobListPointerLib.h>
#include <Library/TimerLib.h>
#include <Library/PerformanceLib.h>
#include <Library/CacheMaintenanceLib.h>
#include <Library/ArmGenericTimerCounterLib.h>

#include <Ppi/GuidedSectionExtraction.h>
#include <Ppi/ArmMpCoreInfo.h>

#include "PrePi.h"

#define MTK_WDT_MODE_REG     0x00
#define MTK_WDT_LENGTH_REG   0x04
#define MTK_WDT_RESTART_REG  0x08
#define MTK_WDT_MODE_STOP    0x22000000
#define MTK_WDT_RESTART_VAL  0x1971

VOID
DandelionDisableWatchdog (
  VOID
  )
{
  UINTN  Base;

  Base = (UINTN)FixedPcdGet64 (PcdWatchdogBase);

  MmioWrite32 (Base + MTK_WDT_MODE_REG, MTK_WDT_MODE_STOP);
  MmioWrite32 (Base + MTK_WDT_LENGTH_REG, 0);
  MmioWrite32 (Base + MTK_WDT_RESTART_REG, MTK_WDT_RESTART_VAL);
}

VOID
PrePiMain (
  IN  UINTN   UefiMemoryBase,
  IN  UINTN   StacksBase,
  IN  UINT64  StartTimeStamp
  )
{
  EFI_HOB_HANDOFF_INFO_TABLE  *HobList;
  EFI_STATUS                  Status;
  UINTN                       StacksSize;
  volatile UINT32             *Fb = (volatile UINT32 *)(UINTN)0x7EC50000;

  ArchInitialize ();
  DandelionDisableWatchdog ();

  // МАЯЧОК 1: ЖЁЛТЫЙ (ArchInitialize пройден!)
  for (UINTN i = 0; i < 0x10000; i++) { Fb[i] = 0xFFFFFF00; }

  HobList = HobConstructor (
              (VOID *)UefiMemoryBase,
              FixedPcdGet32 (PcdSystemMemoryUefiRegionSize),
              (VOID *)UefiMemoryBase,
              (VOID *)StacksBase
              );
  PrePeiSetHobList (HobList);

  InvalidateDataCacheRange ((VOID *)(UINTN)PcdGet64 (PcdFdBaseAddress), PcdGet32 (PcdFdSize));
  ProcessLibraryConstructorList ();

  Status = MemoryPeim (UefiMemoryBase, FixedPcdGet32 (PcdSystemMemoryUefiRegionSize));
  ASSERT_EFI_ERROR (Status);

  // МАЯЧОК 2: ГОЛУБОЙ (MMU и MemoryPeim пройдены!)
  for (UINTN i = 0; i < 0x10000; i++) { Fb[i] = 0xFF00FFFF; }

  StacksSize = PcdGet32 (PcdCPUCorePrimaryStackSize);
  BuildStackHob (StacksBase, StacksSize);
  BuildCpuHob (ArmGetPhysicalAddressBits (), PcdGet8 (PcdPrePiCpuIoSize));
  SetBootMode (BOOT_WITH_FULL_CONFIGURATION);

  Status = PlatformPeim ();
  ASSERT_EFI_ERROR (Status);

  PERF_START (NULL, "PEI", NULL, StartTimeStamp);

  Status = DecompressFirstFv ();
  ASSERT_EFI_ERROR (Status);

  // МАЯЧОК 3: СИНИЙ (Распаковка FVMAIN пройдена!)
  for (UINTN i = 0; i < 0x10000; i++) { Fb[i] = 0xFF0000FF; }

  Status = LoadDxeCoreFromFv (NULL, SIZE_128KB);
  ASSERT_EFI_ERROR (Status);
}

VOID
CEntryPoint (
  IN  UINTN  MpId,
  IN  UINTN  UefiMemoryBase,
  IN  UINTN  StacksBase
  )
{
  UINT64  StartTimeStamp;

  if (PerformanceMeasurementEnabled ()) {
    StartTimeStamp = GetPerformanceCounter ();
  } else {
    StartTimeStamp = 0;
  }

  ArmDisableDataCache ();
  ArmInvalidateInstructionCache ();
  ArmEnableInstructionCache ();

  PrePiMain (UefiMemoryBase, StacksBase, StartTimeStamp);

  ASSERT (FALSE);
}

VOID
RelocatePeCoffImage (
  IN  EFI_PEI_FV_HANDLE         FwVolHeader,
  IN  PE_COFF_LOADER_READ_FILE  ImageRead
  )
{
  EFI_PEI_FILE_HANDLE           FileHandle;
  VOID                          *SectionData;
  PE_COFF_LOADER_IMAGE_CONTEXT  ImageContext;
  EFI_STATUS                    Status;

  FileHandle = NULL;
  Status     = FfsFindNextFile (
                 EFI_FV_FILETYPE_SECURITY_CORE,
                 FwVolHeader,
                 &FileHandle
                 );
  ASSERT_EFI_ERROR (Status);

  Status = FfsFindSectionData (EFI_SECTION_PE32, FileHandle, &SectionData);
  if (EFI_ERROR (Status)) {
    Status = FfsFindSectionData (EFI_SECTION_TE, FileHandle, &SectionData);
  }

  ASSERT_EFI_ERROR (Status);

  ZeroMem (&ImageContext, sizeof ImageContext);

  ImageContext.Handle    = (EFI_HANDLE)SectionData;
  ImageContext.ImageRead = ImageRead;
  PeCoffLoaderGetImageInfo (&ImageContext);

  if (ImageContext.ImageAddress != (UINTN)SectionData) {
    ImageContext.ImageAddress = (UINTN)SectionData;
    PeCoffLoaderRelocateImage (&ImageContext);
  }
}
