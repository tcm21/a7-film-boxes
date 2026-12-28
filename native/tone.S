@ Split toning. Takes the place of a logging function of the camera core, av-cam +0x365be8 to +0x365c94, next to the function that packs
@ one point of Sony's colour table, whose first instruction then comes here. Sony's code still works out the whole table and sends it, for
@ live view and for each photo; this adds a look's blue and red steps on the way, by brightness, halved for each step away from grey.
@ Which look: the third byte of the instruction at +0x365cb0, in the function that decides whether live view's table is built anew.
@ Sony's reads a setting there (0x30: no toning). Ours gives a fixed value, 0x81 and up, so a new choice counts as a change of setting.
    .syntax unified
    .arch armv7-a
    .thumb
    .text
    .global pack, tone_end
tone:   bx lr                       @ whoever still wants to log
        nop
pack:   push {r4-r8, lr}            @ brightness 0-4, Cb 0-8, Cr 0-8, three signed bytes dY dCb dCr, [sp] the table
        add.w r5, r1, r1, lsl #3
        movs r6, #81
        mla r5, r6, r0, r5
        add r5, r2
        ldr r6, order
1:      add r6, pc
        ldrh.w r8, [r6, r5, lsl #1] @ where Sony's list puts this point
        ldrsb.w r5, [r3, #1]
        ldrsb.w r4, [r3, #2]
        ldrb.w r6, which
        subs r6, #0x81
        cmp r6, #NTONE - 1
        bhi 2f
        subs r1, #4                 @ steps away from grey, the larger of the two
        it mi
        rsbmi r1, r1, #0
        subs r2, #4
        it mi
        rsbmi r2, r2, #0
        cmp r1, r2
        it lt
        movlt r1, r2
        movs r7, #10
        muls r6, r7, r6
        add.w r6, r6, r0, lsl #1
        adr r7, tones
        add r6, r7
        ldrsb.w r7, [r6]
        ldrsb.w r6, [r6, #1]
        asrs r7, r1
        asrs r6, r1
        add r5, r7
        add r4, r6
        ssat r5, #7, r5
        ssat r4, #7, r4
2:      ldrb r0, [r3]
        and r0, r0, #0x7f
        lsls r0, r0, #16
        bfi r0, r5, #8, #7
        bfi r0, r4, #0, #7
        ldr r4, [sp, #24]
        str.w r0, [r4, r8, lsl #2]
        pop {r4-r8, pc}
        .balign 4
order:  .word 0x6a8f34 - 0x365be8 - (1b + 4 - tone)
tones:  .byte TONEBYTES
        .balign 4
tone_end:
        .org 0xca
which:
