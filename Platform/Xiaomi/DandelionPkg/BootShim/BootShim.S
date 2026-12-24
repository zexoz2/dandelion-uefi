/*
 * BootShim for Xiaomi Redmi 9A (dandelion, MT6762G) - PC-relative jump to UEFI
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
    /* Сохраняем реальный адрес загрузки _head в x20 */
    adr     x20, _head

     /* Сохраняем реальный адрес _head (x20) в ramoops (0x47C90000) для чтения из Android */
    ldr     x2, =0x47C90000
    str     x20, [x2]

    /* Если x20 == 0x40080000 -> рисуем ЗЕЛЁНУЮ полосу, если другой -> КРАСНУЮ! */
    ldr     x5, =0x40080000
    cmp     x20, x5
    mov     w3, #0xFF00FF00        /* Зелёный (совпало 0x40080000!) */
    mov     w6, #0xFFFF0000        /* Красный (адрес другой!) */
    csel    w3, w3, w6, eq

    ldr     x2, =0x7EC50000
    mov     x4, #0x10000
0:  str     w3, [x2], #4
    subs    x4, x4, #1
    b.ne    0b

    /* 2. Очищаем D-cache над всем образом FD (от _head, 8 МБ) */
    mov     x5, x20
    mov     x3, #64
    mov     x4, #(0x00800000)
    add     x6, x20, x4
1:  dc      civac, x5
    add     x5, x5, x3
    cmp     x5, x6
    blo     1b
    dsb     sy

    /* Безопасная очистка всего I-cache */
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

    /* 4. Отключаем MMU и D-cache на текущем уровне исключений (EL1 или EL2) */
    mrs     x2, CurrentEL
    cmp     x2, #0xc
    b.hs    9f
    cmp     x2, #0x8
    b.hs    3f

    /* EL1 */
    mrs     x2, sctlr_el1
    bic     x2, x2, #1
    bic     x2, x2, #4
    bic     x2, x2, #2
    msr     sctlr_el1, x2
    b       4f

3:  /* EL2 */
    mrs     x2, sctlr_el2
    bic     x2, x2, #1
    bic     x2, x2, #4
    bic     x2, x2, #2
    msr     sctlr_el2, x2

4:  dsb     sy
    tlbi    vmalle1
    dsb     sy
    isb

    /* 5. Прыгаем в ядро EDK2 FV по смещению +0x8000 от реального адреса _head */
    add     x2, x20, #0x8000
    br      x2

9:  wfe
    b       9b

    .pool

