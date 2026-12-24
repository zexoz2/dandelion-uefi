/*
 * BootShim for Xiaomi Redmi 9A (dandelion, MT6762G) - Visual & Ramoops Debug
 */

    .section .text.bootshim, "ax"
    .globl  _head
_head:
    b       _start                 /* 0x00: branch over header                   */
    .long   0                      /* 0x04: code0                                */
    .quad   0x0                    /* 0x08: text_offset = 0                      */
    .quad   0x00800000             /* 0x10: image_size = 8 MiB                   */
    .quad   0x0                    /* 0x18: flags                                */
    .quad   0x0                    /* 0x20: res2                                 */
    .quad   0x0                    /* 0x28: res3                                 */
    .quad   0x0                    /* 0x30: res4                                 */
    .ascii  "ARM\x64"              /* 0x38: Magic number for ARM64 Linux image   */
    .long   0                      /* 0x3c: res5                                 */

    .globl  _start
_start:
    /* 1. Рисуем яркую белую полосу вверху экрана (0x7EC50000) сразу при старте! */
    ldr     x2, =0x7EC50000
    mov     w3, #0xFFFFFFFF
    mov     x4, #0x80000
0:  str     w3, [x2], #4
    subs    x4, x4, #1
    b.ne    0b

    /* 2. Cache maintenance over the FD image (0x40080000, 8 MiB) */
    ldr     x2, =0x40080000
    mov     x3, #0x8000
    mov     x4, #(0x00800000)
    mov     x5, x2
    add     x6, x2, x4
1:  dc      civac, x5
    add     x5, x5, x3
    cmp     x5, x6
    blo     1b
    dsb     sy

    mov     x5, x2
2:  ic      ivau, x5
    add     x5, x5, x3
    cmp     x5, x6
    blo     2b
    dsb     sy
    isb

    /* 3. Disable the MediaTek watchdog (TOP_RGU @ 0x10007000) */
    ldr     x2, =0x10007000
    ldr     w3, =0x22000000
    str     w3, [x2, #0x00]
    ldr     w3, =0x1971
    str     w3, [x2, #0x08]
    ldr     w3, =0
    str     w3, [x2, #0x04]

    /* 4. Turn off MMU + D-cache at the current EL */
    mrs     x2, CurrentEL
    cmp     x2, #0xc
    b.hs    9f
    cmp     x2, #0x8
    b.hs    3f

    /* EL1 path */
    mrs     x2, sctlr_el1
    bic     x2, x2, #1
    bic     x2, x2, #4
    bic     x2, x2, #2
    msr     sctlr_el1, x2
    b       4f

3:  /* EL2 path */
    mrs     x2, sctlr_el2
    bic     x2, x2, #1
    bic     x2, x2, #4
    bic     x2, x2, #2
    msr     sctlr_el2, x2

4:  dsb     sy
    tlbi    vmalle1
    dsb     sy
    isb

    /* 5. Branch into the EDK2 FD payload: FV base 0x40088000 */
    ldr     x2, =0x40088000
    br      x2

9:  wfe
    b       9b

    .pool
