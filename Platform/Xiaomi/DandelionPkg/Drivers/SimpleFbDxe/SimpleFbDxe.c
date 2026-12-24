/** @file

  SimpleFbDxe: GOP driver for the Redmi 9A display pipeline.

  The MIPI-DSI panel is 720x1600, BGRA8888 (32 bpp), pitch = 720*4 bytes.

  Copyright (c) 2026, Dandelion UEFI Project.
  SPDX-License-Identifier: BSD-2-Clause-Patent

**/

#include <Uefi.h>
#include <Protocol/DevicePath.h>
#include <Protocol/GraphicsOutput.h>

#include <Library/BaseMemoryLib.h>
#include <Library/CacheMaintenanceLib.h>
#include <Library/DebugLib.h>
#include <Library/FrameBufferBltLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/UefiLib.h>
#include <Library/DevicePathLib.h>

#define DANDELION_FB_BASE     0x7EC50000
#define DANDELION_FB_WIDTH    720
#define DANDELION_FB_HEIGHT   1600
#define DANDELION_FB_BPP      4
#define DANDELION_FB_PITCH    (DANDELION_FB_WIDTH * DANDELION_FB_BPP)
#define DANDELION_FB_SIZE     (DANDELION_FB_PITCH * DANDELION_FB_HEIGHT)

#pragma pack(1)
typedef struct {
  VENDOR_DEVICE_PATH  Vendor;
  EFI_DEVICE_PATH     End;
} SIMPLE_FB_DEVICE_PATH;
#pragma pack()

STATIC SIMPLE_FB_DEVICE_PATH  mSimpleFbDevicePath = {
  {
    { HARDWARE_DEVICE_PATH, HW_VENDOR_DP, { sizeof (VENDOR_DEVICE_PATH), 0 }},
    { 0x8B, 0x94, 0x32, 0x7C, 0x41, 0xF7, 0x4B, 0x9C,
      0x86, 0x71, 0x41, 0xF8, 0xEA, 0x0D, 0x67, 0xB9 }
  },
  { END_DEVICE_PATH_TYPE, END_ENTIRE_DEVICE_PATH_SUBTYPE, { sizeof (EFI_DEVICE_PATH), 0 }}
};

STATIC FRAME_BUFFER_CONFIGURE                *mFrameBufferConfigure = NULL;
STATIC EFI_GRAPHICS_OUTPUT_PROTOCOL_MODE     mGraphicsMode;
STATIC EFI_GRAPHICS_OUTPUT_MODE_INFORMATION  mGraphicsInfo;

EFI_STATUS
EFIAPI
SimpleFbQueryMode (
  IN  EFI_GRAPHICS_OUTPUT_PROTOCOL          *This,
  IN  UINT32                                ModeNumber,
  OUT UINTN                                 *SizeOfInfo,
  OUT EFI_GRAPHICS_OUTPUT_MODE_INFORMATION  **Info
  )
{
  EFI_GRAPHICS_OUTPUT_MODE_INFORMATION  *ModeInfo;

  if ((This == NULL) || (Info == NULL) || (SizeOfInfo == NULL) || (ModeNumber != 0)) {
    return EFI_INVALID_PARAMETER;
  }

  ModeInfo = AllocatePool (sizeof (*ModeInfo));
  if (ModeInfo == NULL) {
    return EFI_OUT_OF_RESOURCES;
  }

  CopyMem (ModeInfo, &mGraphicsInfo, sizeof (*ModeInfo));
  *SizeOfInfo = sizeof (*ModeInfo);
  *Info       = ModeInfo;

  return EFI_SUCCESS;
}

EFI_STATUS
EFIAPI
SimpleFbSetMode (
  IN  EFI_GRAPHICS_OUTPUT_PROTOCOL  *This,
  IN  UINT32                        ModeNumber
  )
{
  if ((This == NULL) || (ModeNumber != 0)) {
    return EFI_UNSUPPORTED;
  }

  This->Mode->Mode = 0;
  return EFI_SUCCESS;
}

EFI_STATUS
EFIAPI
SimpleFbBlt (
  IN  EFI_GRAPHICS_OUTPUT_PROTOCOL            *This,
  IN  OUT EFI_GRAPHICS_OUTPUT_BLT_PIXEL       *BltBuffer  OPTIONAL,
  IN  EFI_GRAPHICS_OUTPUT_BLT_OPERATION       BltOperation,
  IN  UINTN                                   SourceX,
  IN  UINTN                                   SourceY,
  IN  UINTN                                   DestinationX,
  IN  UINTN                                   DestinationY,
  IN  UINTN                                   Width,
  IN  UINTN                                   Height,
  IN  UINTN                                   Delta
  )
{
  RETURN_STATUS  Status;

  Status = FrameBufferBlt (
             mFrameBufferConfigure,
             BltBuffer,
             BltOperation,
             SourceX,
             SourceY,
             DestinationX,
             DestinationY,
             Width,
             Height,
             Delta
             );

  if (!RETURN_ERROR (Status)) {
    WriteBackInvalidateDataCacheRange (
      (VOID *)(UINTN)mGraphicsMode.FrameBufferBase,
      mGraphicsMode.FrameBufferSize
      );
  }

  return (EFI_STATUS)Status;
}

STATIC EFI_GRAPHICS_OUTPUT_PROTOCOL  mGraphicsOutput = {
  SimpleFbQueryMode,
  SimpleFbSetMode,
  SimpleFbBlt,
  NULL
};

EFI_STATUS
EFIAPI
SimpleFbDxeInitialize (
  IN EFI_HANDLE        ImageHandle,
  IN EFI_SYSTEM_TABLE  *SystemTable
  )
{
  EFI_STATUS  Status;
  EFI_HANDLE  Handle;
  UINTN       ConfigureSize;
  VOID        *FrameBuffer;

  FrameBuffer = (VOID *)(UINTN)DANDELION_FB_BASE;

  ZeroMem (FrameBuffer, DANDELION_FB_SIZE);

  mGraphicsInfo.Version                       = 0;
  mGraphicsInfo.HorizontalResolution          = DANDELION_FB_WIDTH;
  mGraphicsInfo.VerticalResolution            = DANDELION_FB_HEIGHT;
  mGraphicsInfo.PixelFormat                   = PixelBlueGreenRedReserved8BitPerColor;
  mGraphicsInfo.PixelInformation.RedMask      = 0x00FF0000;
  mGraphicsInfo.PixelInformation.GreenMask    = 0x0000FF00;
  mGraphicsInfo.PixelInformation.BlueMask     = 0x000000FF;
  mGraphicsInfo.PixelInformation.ReservedMask = 0xFF000000;
  mGraphicsInfo.PixelsPerScanLine             = DANDELION_FB_WIDTH;

  mGraphicsMode.MaxMode         = 1;
  mGraphicsMode.Mode            = 0;
  mGraphicsMode.Info            = &mGraphicsInfo;
  mGraphicsMode.SizeOfInfo      = sizeof (mGraphicsInfo);
  mGraphicsMode.FrameBufferBase = (EFI_PHYSICAL_ADDRESS)(UINTN)FrameBuffer;
  mGraphicsMode.FrameBufferSize = DANDELION_FB_SIZE;

  ConfigureSize = 0;
  Status        = FrameBufferBltConfigure (
                    FrameBuffer,
                    &mGraphicsInfo,
                    NULL,
                    &ConfigureSize
                    );
  ASSERT (Status == RETURN_BUFFER_TOO_SMALL);

  mFrameBufferConfigure = AllocatePool (ConfigureSize);
  if (mFrameBufferConfigure == NULL) {
    DEBUG ((DEBUG_ERROR, "%a: failed to allocate blt configure\n", __func__));
    return EFI_OUT_OF_RESOURCES;
  }

  Status = FrameBufferBltConfigure (
             FrameBuffer,
             &mGraphicsInfo,
             mFrameBufferConfigure,
             &ConfigureSize
             );
  if (RETURN_ERROR (Status)) {
    DEBUG ((DEBUG_ERROR, "%a: FrameBufferBltConfigure failed: %r\n", __func__, Status));
    return (EFI_STATUS)Status;
  }

  mGraphicsOutput.Mode = &mGraphicsMode;

  WriteBackInvalidateDataCacheRange (FrameBuffer, DANDELION_FB_SIZE);

  Handle = NULL;
  Status = gBS->InstallMultipleProtocolInterfaces (
                  &Handle,
                  &gEfiDevicePathProtocolGuid,
                  &mSimpleFbDevicePath,
                  &gEfiGraphicsOutputProtocolGuid,
                  &mGraphicsOutput,
                  NULL
                  );
  if (EFI_ERROR (Status)) {
    DEBUG ((DEBUG_ERROR, "%a: failed to install GOP: %r\n", __func__, Status));
    return Status;
  }

  return EFI_SUCCESS;
}

