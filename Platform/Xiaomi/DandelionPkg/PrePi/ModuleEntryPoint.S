/*
 * BootShim for Xiaomi Redmi 9A (dandelion, MT6762G) - EL2->EL1 drop + UEFI jump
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
    adr     x20, _head

    /* 1. Рисуем зелёную стартовую полосу в 0x7EC50000 */
    ldr     x2, =0x7EC50000
    mov     w3, #0xFF00FF00
    mov     x4, #0x10000
0:  str     w3, [x2], #4
    subs    x4, x4, #1
    b.ne    0b

    /* 2. Очищаем D-cache над всем образом FD (8 МБ) */
    mov     x5, x20
    mov     x3, #64
    mov     x4, #(0x00800000)
    add     x6, x20, x4
1:  dc      civac, x5
    add     x5, x5, x3
    cmp     x5, x6
    blo     1b
    dsb     sy

    ic      iallu
    dsb     sy
    isb

    /* 3. Отключаем MediaTek Watchdog (TOP_RGU @ 0x10007000) */
    ldr     x2, =0x10007000
    ldr     w3, =0x22000000
    str     w3, [x2, #0x00]
    ldr     w3, =0x1971
    str     w3, [x2, #0x08]
    ldr     w3, =0
    str     w3, [x2, #0x04]

    /* 4. Проверяем CurrentEL: если EL2 -> сбрасываемся в EL1h! */
    mrs     x2, CurrentEL
    cmp     x2, #0x8               /* EL2? */
    b.ne    4f

    /* Настраиваем EL2 для чистого перехода в 64-битный EL1 */
    mrs     x2, hcr_el2
    orr     x2, x2, #(1 << 31)     /* RW = 1 (AArch64 в EL1) */
    msr     hcr_el2, x2

    mov     x2, #0x33ff
    msr     cptr_el2, x2           /* Разрешаем FP/SIMD в EL1 */
    msr     hstr_el2, xzr

    /* Отключаем MMU/кэши в EL1 заранее */
    ldr     x2, =0x30d00800
    msr     sctlr_el1, x2

    /* Возврат через eret в режим EL1h (0x3c5: D,A,I,F замаскированы + EL1h) */
    mov     x2, #0x3c5
    msr     spsr_el2, x2
    adr     x2, 4f
    msr     elr_el2, x2
    eret

4:  /* Теперь мы гарантированно в EL1 с выключенным MMU */
    mrs     x2, sctlr_el1
    bic     x2, x2, #1             /* M = 0 */
    bic     x2, x2, #4             /* C = 0 */
    bic     x2, x2, #2             /* A = 0 */
    msr     sctlr_el1, x2

    dsb     sy
    tlbi    vmalle1
    dsb     sy
    isb

    /* 5. Прыгаем в ядро EDK2 FV по смещению +0x8000 */
    add     x2, x20, #0x8000
    br      x2

    .pool
