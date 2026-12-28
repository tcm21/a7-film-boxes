/* Sony's own function that chooses a shot's file (PICKFN, from the firmware), run as it is and with the byte the tool changes. */
#include "common.h"
#include "payload.h"
typedef u32 (*fn)(const u8 *table, u32 have);
static u8 *at;
static u32 ask(int raw, const u8 *t, u32 have) { memcpy(at, PICKFN, sizeof PICKFN); if (raw) at[6] = 0x76; __asm__ volatile("mov r7, #0xf0000\n add r7, #2\n mov r0, %0\n add r1, r0, #64\n mov r2, #0\n svc 0" : : "r"(at) : "r0", "r1", "r2", "r7", "memory"); return ((fn)((u32)at | 1))(t, have); }
static int no; static void ok(const char *n, int c) { s(c ? "PASS " : "FAIL "); s(n); nl(); if (!c) no = 1; }
__attribute__((used)) static void entry(void)
{
    static const u8 ORDER[3][3] = { { 2, 1, 4 }, { 1, 2, 4 }, { 1, 4, 2 } }; static u8 t[0x80];
    register long r0 __asm__("r0") = 0, r1 __asm__("r1") = 0x1000, r2 __asm__("r2") = 7, r3 __asm__("r3") = 0x22, r4 __asm__("r4") = -1, r5 __asm__("r5") = 0, r7 __asm__("r7") = 192;
    __asm__ volatile("svc 0" : "+r"(r0) : "r"(r1), "r"(r2), "r"(r3), "r"(r4), "r"(r5), "r"(r7) : "memory"); at = (u8 *)r0;
    for (int i = 0; i < 3; i++) {                        /* every order in which the camera takes the JPEG of a pair, as it does */
        memcpy(t + 0x74, ORDER[i], 3); s("  order "); for (int k = 0; k < 3; k++) dec(ORDER[i][k]); nl();
        ok("player as Sony made it: the JPEG of a RAW & JPEG photo", ask(0, t, 5) == 1);
        ok("  changed: its RAW", ask(1, t, 5) == 4);
        if (!i) ok("  Sony's usual order, single files: always the one there is", ask(0, t, 1) == 1 && ask(0, t, 4) == 4 && ask(1, t, 1) == 1 && ask(1, t, 4) == 4);
    }
    flush(); sc(248, no, 0, 0, 0, 0); for (;;) ;
}
__attribute__((naked, used)) void _start(void) { __asm__("bic sp, sp, #7\n bl entry\n"); }
