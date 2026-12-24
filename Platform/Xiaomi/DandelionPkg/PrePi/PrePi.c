#include <AsmMacroLib.h>

ASM_FUNC(_ModuleEntryPoint)
  msr   tpidr_el0, xzr
  bl    ArmEnableVFP
  bl    ASM_PFX(ArmReadMpidr)
  mov   x20, x0

_SetupStackPosition:
  LDR_LIT(x1, PcdGet64 (PcdSystemMemoryBase))
  LDR_LIT(x2, PcdGet64 (PcdSystemMemorySize))
  sub   x2, x2, #1
  add   x1, x1, x2

  LDR_LIT(x2, PcdGet64 (PcdFdBaseAddress))
  MOV32 (w3, FixedPcdGet32 (PcdFdSize) - 1)
  add   x3, x3, x2

  MOV32 (x4, FixedPcdGet32 (PcdSystemMemoryUefiRegionSize))

  subs  x0, x1, x3
  b.mi  _SetupStack
  cmp   x0, x4
  b.ge  _SetupStack

  mov   x1, x2

_SetupStack:
  adds  x21, x1, #1
  b.cs  _SetupOverflowStack

_SetupAlignedStack:
  mov   x1, x21
  b     _GetBaseUefiMemory

_SetupOverflowStack:
  and   x1, x1, ~EFI_PAGE_MASK

_GetBaseUefiMemory:
  sub   x21, x1, x4

_GetStackBase:
  mov   sp, x1

  MOV32 (x2, FixedPcdGet32 (PcdCPUCorePrimaryStackSize))
  sub   x22, x1, x2

  mov   x0, x20
  mov   x1, x21
  mov   x2, x22
  mov   x29, xzr

  bl    ASM_PFX(CEntryPoint)

_NeverReturn:
  b _NeverReturn
