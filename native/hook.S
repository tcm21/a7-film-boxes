@ Stands in for slot +0x3c of the menu's function table:
@   setValue(manager, setting, style, box, contrast, saturation, sharpness)
@ For Creative Style (0x19) with a box that has a look: freeze the camera core's two colour writers, write the look to the
@ picture processor, let Sony's function run, and write the look again in case a camera write was already under way.
@ For anything else after a look: write Sony's Standard, unfreeze, then let Sony's function set its own colours.
@ watch.c comes before it: names and power-on. Position independent; the installer fills in two words.
    .syntax unified
    .arch armv7-a
    .thumb
    .text
    .global cfg, h3c, rowname, hook_end
    .equ NAMES, 1636
    @ the data pointer is at the first look; the other fields stand before it, see boxdata.h
    .equ CUR, -88
    .equ PAGENO, -84                @ 0xf3215
    .equ MASK, -80                  @ which boxes have a look
    .equ FROZEN, -72                @ address, value, address, value
    .equ SONY, -56
    .equ DEVMEM, -40
    .equ LOOKSZ, 228
cfg:
datap:  .word 0
o3c:    .word 0
    .thumb_func
h3c:    cmp r1, #0x19
        bne 9f
        push.w {r0-r11, lr}
        sub sp, #20                 @ three arguments for Sony's function, two spare words
        ldr.w r10, datap
        cmp r3, #6
        it hi
        movhi r3, #0
        ldr r5, [r10, #MASK]
        lsrs r5, r3
        lsls r5, r5, #31
        it eq
        moveq r3, #0                @ a box without a look is like a normal style
        ldr r5, [r10, #CUR]
        orrs r5, r3
        beq 8f                      @ no look before, none now
        mov r9, r3
        movs r0, #LOOKSZ
        mla r8, r9, r0, r10
        @ the look
        add.w r0, r10, #DEVMEM
        movw r1, #0x1002            @ read and write, uncached
        movs r7, #5
        svc 0
        subs r6, r0, #0
        blt 8f
        movs r0, #0
        mov.w r1, #0x1000
        movs r2, #3
        movs r3, #1
        mov r4, r6
        ldr r5, [r10, #PAGENO]
        movs r7, #192
        svc 0
        cmn.w r0, #4096
        bhi 6f
        mov r11, r0
        mov r3, r9
        add.w r1, r10, #FROZEN
        cbnz r3, 1f
        adds r1, #SONY-FROZEN
1:      bl setters
        bl tables
        bl sony
        cmp.w r9, #0
        it ne
        blne tables
        str r9, [r10, #CUR]
        mov r0, r11
        mov.w r1, #0x1000
        movs r7, #91
        svc 0
        mov r0, r6
        movs r7, #6
        svc 0
        add sp, #20
        pop.w {r0-r11, pc}
6:      mov r0, r6
        movs r7, #6
        svc 0
8:      add sp, #20
        pop.w {r0-r11, lr}
9:      ldr.w ip, o3c
        bx ip

setters:                            @ r1: address, value, for the gamma writer and then the matrix writer
        movs r2, #4
        movs r5, #0
        movs r7, #181               @ pwrite64
        movs r3, #2
1:      ldr r4, [r1], #4
        mov r0, r6
        svc 0
        adds r1, #4
        subs r3, #1
        bne 1b
        bx lr

tables: add.w r0, r11, #0x300       @ 96 curve points, then nine matrix values at +0x50c
        add.w r1, r8, #16
        movs r2, #105
1:      ldrh r3, [r1], #2
        str r3, [r0], #4
        cmp r2, #10
        it eq
        addeq r0, #0x8c
        subs r2, #1
        bne 1b
        dsb
        bx lr

sony:   mov r4, lr
        ldrd r0, r1, [sp, #72]
        ldr r2, [sp, #80]
        strd r0, r1, [sp]
        str r2, [sp, #8]
        add r7, sp, #20
        ldm r7, {r0-r3}
        ldr.w ip, o3c
        blx ip
        str r0, [sp, #20]
        bx r4

@ The end of Sony's CmnMenuTableUtil::getStringResId, which gives the label the text number of the chosen row. Rows of boxes 1 to 6
@ set to Standard all have Standard's number, and a label given the same number again is not redrawn. So each gets its own.
    .thumb_func
rowname: mov r5, r1                 @ the row: text number at +0xc, icon number at +0x10
        blx r3
        movw r1, #0xe126            @ "Standard"
        movt r1, #0x204
        cmp r0, r1
        bne 2f
        ldr r2, [r5, #0x10]
        subs r2, r1
        movw r3, #0xe743            @ icons 0x205c869 to 0x205c86e are Standard in boxes 1 to 6
        subs r2, r3
        cmp r2, #5
        bhi 2f
        ldr r3, datap
        add.w r3, r3, r2, lsl #2
        ldr.w r3, [r3, #NAMES]
        cbz r3, 2f
        mov r0, r3
2:      adds r7, #0x14
        mov sp, r7
        pop {r4-r7, pc}
        .balign 4
hook_end:
