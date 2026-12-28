/* Runs inside the menu program, in front of hook.S. No fixed addresses, no library calls.
 *
 * w3c is what the menu's table calls. It puts the looks' names into the menu's texts, starts the watcher the first time a look is
 * picked, and goes on to hook.S. The picture processor forgets the look when the camera is switched off, so the watcher, a thread,
 * looks twice a second whether the look is still there and writes it if not. It keeps its hands off the picture processor while any
 * more of the menu program's modules are off than were off when the look was picked: then the camera is going off or coming on. */
typedef unsigned u32;
#include "boxdata.h"
#define DMB() __asm__ volatile("dmb" : : : "memory")
#define HID __attribute__((visibility("hidden")))

static inline __attribute__((always_inline)) long sc6(long n, long a, long b, long c, long d, long e, long f)
{
    register long r0 __asm__("r0") = a, r1 __asm__("r1") = b, r2 __asm__("r2") = c, r3 __asm__("r3") = d, r4 __asm__("r4") = e, r5 __asm__("r5") = f, r8 __asm__("r8") = n;
    __asm__ volatile("push {r7}\n mov r7, r8\n svc 0\n pop {r7}" : "+r"(r0) : "r"(r1), "r"(r2), "r"(r3), "r"(r4), "r"(r5), "r"(r8) : "memory", "cc");
    return r0;
}
static __attribute__((noinline)) long sc(long n, long a, long b, long c, long d, long e) { return sc6(n, a, b, c, d, e, 0); }
static void nap(u32 ms) { u32 t[2] = { 0, ms * 1000000 }; sc(162, (long)t, 0, 0, 0, 0); }
static __attribute__((noinline)) int io(int n, int fd, u32 at, long p, u32 len) { return sc6(n, fd, p, len, 0, at, 0) == (long)len; }
#define word(fd, at, v) io(180, fd, at, (long)(v), 4)                  /* pread64 */
#define put(fd, at, p, len) io(181, fd, at, (long)(p), len)            /* pwrite64 */

/* the look's split toning, for the camera core's next table */
static __attribute__((noinline)) void tone(struct data *d, int fd, u32 box)
{
    struct tone *t = &d->x.tone; u32 v, n = d->l[box].tone, want = n ? SEL(n) : t->sel;
    if (t->at && word(fd, t->at, &v) && v == t->pack && word(fd, t->sel_at, &v) && v != want) put(fd, t->sel_at, &want, 4);
}
/* the frozen writers and the look, written if they are not there */
static void check(struct data *d, u32 cur)
{
    int fd = sc(5, (long)d->devmem, 2 | 0x101000, 0, 0, 0); if (fd < 0) return;
    for (int i = 0; i < 4; i += 2) {
        u32 v; if (!word(fd, d->frozen[i], &v)) goto odd;
        if (v == d->frozen[i + 1]) continue;
        if (v != d->sony[i + 1] || !put(fd, d->frozen[i], &d->frozen[i + 1], 4)) goto odd;
    }
    tone(d, fd, cur);
    volatile u32 *p = (volatile u32 *)sc6(192, 0, 0x1000, 3, 1, fd, d->pageno);
    if ((u32)p < 0xfffff000u) {
        const struct look *l = &d->l[cur]; u32 first = p[0xc0]; int bad = 0;
        for (int w = 0; w < 2 && (!w || bad); w++) {
            volatile u32 *q = p + 0xc0; const unsigned short *g = l->g;
            for (int i = 0; i < 105; i++) { if (i == 96) q = p + 0x143 - 96; if (w) q[i] = g[i]; else if ((unsigned short)q[i] != g[i]) bad = 1; }
        }
        DMB(); if (bad) { d->x.last = first; d->x.fixes++; }
        sc(91, (long)p, 0x1000, 0, 0, 0);
    }
    goto out;
odd: d->x.odd++;
out: sc(6, fd, 0, 0, 0, 0);
}
static u32 off(int fd)                                         /* how many modules are not on */
{
    u32 p, v, n = 0; if (!word(fd, MODULES, &p)) return ~0u;
    for (int i = 0; p && i < 99; i++) { if (!word(fd, p + 0x14, &v)) return ~0u; if (v - 3 < 4) n++; if (!word(fd, p, &p)) return ~0u; }
    return n;
}
HID __attribute__((used, noreturn)) void watch(struct data *d)
{
    struct ext *x = &d->x; u32 seq = x->seq, prio = 0, on = 0;
    sc(156, 0, 0, (long)&prio, 0, 0);                          /* an ordinary program's priority, not the menu's */
    for (;;) {
        nap(500);
        if (x->stop) { x->thread = 0; DMB(); for (;;) sc(1, 0, 0, 0, 0, 0); }
        x->ticks++;
        u32 now = x->seq; if (now != seq) { seq = now; on = 0; continue; }   /* a style was just picked: hands off for now */
        if (!d->cur) continue;
        int fd = sc(5, (long)d->selfmem, 0, 0, 0, 0); if (fd < 0) continue;
        u32 n = off(fd); sc(6, fd, 0, 0, 0, 0);
        if (n > x->base) { if (on) x->wakes++; on = 0; continue; }
        if (on < 2) { on++; continue; }                        /* let the camera settle */
        x->writing = 1; DMB();
        u32 c = d->cur; if (x->seq == seq && c && c < NLOOK) check(d, c);
        DMB(); x->writing = 0;
    }
}
__attribute__((naked, used)) static long spawn(struct data *d, u32 flags, u32 *top)
{
    __asm__("push {r4, r7, lr}\n mov r4, r0\n mov r0, r1\n mov r1, r2\n movs r2, #0\n movs r3, #0\n movs r7, #120\n svc 0\n"
            " cmp r0, #0\n bne 1f\n mov r0, r4\n bl watch\n 1: pop {r4, r7, pc}\n");
}
HID __attribute__((used)) void before(struct data *d, u32 setting, u32 style, u32 box)
{
    (void)style; if (setting != 0x19) return;
    struct ext *x = &d->x; if (box >= NLOOK || !(d->mask >> box & 1)) box = 0;
    x->seq++; DMB();
    for (int i = 0; x->writing && i < 100; i++) nap(1);        /* let the watcher finish a repair */
    int fd = sc(5, (long)d->selfmem, 2, 0, 0, 0);
    if (fd >= 0) {
        for (int i = 0; i < NBOX; i++) {                       /* a box keeps Sony's name if the menu language changed. A text without a place is at 0, where its number never stands */
            const struct text *t = &x->t[i]; u32 v; if (!(d->mask >> i & 2)) continue;
            x->names[i] = word(fd, t->at, &v) && v == t->id && put(fd, t->at + 4, d->l[i + 1].name, 16) ? v - 0x1c000000 : STD_TEXT;
            put(fd, d->dial + DIAL_LEN * i, &x->names[i], 4);  /* the rear dial's row */
        }
        if (box) x->base = off(fd);
        sc(6, fd, 0, 0, 0, 0);
    }
    fd = sc(5, (long)d->devmem, 2 | 0x101000, 0, 0, 0); tone(d, fd, box); sc(6, fd, 0, 0, 0, 0);      /* a bad fd: tone does nothing */
    if (box && !x->thread && !x->stop) {
        u32 all[2] = { ~0u, ~0u }, old[2]; if (sc(175, 2, (long)all, (long)old, 8, 0)) return;    /* the watcher takes no signals */
        x->thread = 1; if (spawn(d, 0x50f00, x->stack + sizeof x->stack / 4) <= 0) x->thread = 0;
        sc(175, 2, (long)old, 0, 8, 0);
    }
}
__attribute__((naked, used, section(".text.first"))) void w3c(void)
{
    __asm__(".global wdata\nwdata: .word 0\nwhook: .word 0\n .thumb_func\n .global w3c_in\nw3c_in: push {r0-r3, r12, lr}\n ldr r0, wdata\n bl before\n"
            " pop {r0-r3, r12, lr}\n ldr.w pc, whook\n");
}
