/* The grain part of the save hook. Loaded into the menu program's memory as one piece, entered at its first byte by the thread that
 * hands the photo to the card. It checks the photo's layout and the free memory, lets four ordinary threads add the grain (graincore.h,
 * grainfast.h: the same code as A7 Grain Test), and returns Sony's record with the new addresses, or 0: save Sony's own photo.
 * The picture in memory starts at its tables (ff db): the two bytes before that are Sony's header's, so they are added when reading and left out
 * when writing. Reads only the photo, writes only its own memory. */
#include "sys_arm.h"
#define OWN_IO
#include "graincore.h"
#include "grainfast.h"
#include "data.h"
#define THREADS 4
#define ALIVE 0x250f00
extern u32 engine(struct sd *, struct log *, struct note *) __attribute__((visibility("hidden")));
__attribute__((naked, used, section(".text.first"))) void first(void) { __asm__("b engine\n"); }

__attribute__((visibility("hidden"))) void *memcpy(void *d, const void *s, u32 n) { u8 *a = d; const u8 *b = s; while (n--) { *a++ = *b++; __asm__ volatile("" : : : "memory"); } return d; }
__attribute__((visibility("hidden"))) void *memset(void *d, int c, u32 n) { u8 *a = d; while (n--) { *a++ = (u8)c; __asm__ volatile("" : : : "memory"); } return d; }
static void move(u8 *d, const u8 *s, u32 n)         /* words where possible; never reads a word that holds none of the bytes */
{
    while (n && (u32)d & 3) { *d++ = *s++; n--; __asm__ volatile("" : : : "memory"); }
    u32 *D = (u32 *)(void *)d, o = (u32)s & 3; const u32 *S_ = (const u32 *)(const void *)(s - o);
    if (!o) for (; n >= 4; n -= 4) { *D++ = *S_++; __asm__ volatile("" : : : "memory"); }
    else if (n >= 8) { u32 a = *S_++, l = 8 * o; for (; n >= 8; n -= 4) { u32 b = *S_++; *D++ = a >> l | b << (32 - l); a = b; __asm__ volatile("" : : : "memory"); } S_--; }
    d = (u8 *)D; s = (const u8 *)S_ + o; while (n--) { *d++ = *s++; __asm__ volatile("" : : : "memory"); }
}
SHARED const u8 *from; SHARED u8 *to; SHARED u32 left_in, left_out, taken, given;
static long rd(void *b, u32 n)
{
    if (!taken) { ((u8 *)b)[0] = 0xff; ((u8 *)b)[1] = 0xd8; taken = 2; return 2; }
    if (n > left_in) n = left_in;
    move(b, from, n); from += n; left_in -= n; taken += n; return (long)n;
}
static long wr(const void *b, u32 n)
{
    const u8 *s = b; u32 k = n; if (!given) { if (n < 2) return -1; s += 2; k -= 2; }
    if (k > left_out) return -1;
    move(to, s, k); to += k; left_out -= k; given += n; return (long)n;
}

static void nap(u32 ms) { u32 t[2] = { 0, ms * 1000000 }; while (sc(162, (long)t, (long)t, 0) == -4) ; }
SHARED u32 stack[THREADS][2048], alive[THREADS], ran;
__attribute__((used, visibility("hidden"))) void worker(void)
{
    u32 prio = 0; sc(156, 0, 0, (long)&prio);                        /* ordinary priority: the camera's own work comes first */
    int c = sys_core(); if (c >= 0 && c < 32) __atomic_fetch_or(&ran, 1u << c, __ATOMIC_RELAXED);
#ifdef T_SLOW          /* tests: a thread that takes too long, and one that never ends */
    while (!F.err) nap(20);
#endif
#ifdef T_STUCK
    for (;;) nap(900);
#endif
    fast_work();
    c = sys_core(); if (c >= 0 && c < 32) __atomic_fetch_or(&ran, 1u << c, __ATOMIC_RELAXED);
    for (;;) sc(1, 0, 0, 0);
}
__attribute__((naked, used)) static long spawn(u32 flags, u32 *top, u32 *tid)
{
    __asm__("push {r4, r7, r8, lr}\n mov r4, r2\n mov r2, #0\n mov r3, #0\n mov r7, #120\n svc 0\n cmp r0, #0\n popne {r4, r7, r8, pc}\n bl worker\n");
}
static int alive_now(void) { int n = 0; for (int i = 0; i < THREADS; i++) n += __atomic_load_n(&alive[i], __ATOMIC_ACQUIRE) != 0; return n; }

static u32 field(const char *t, const char *name)                    /* a number in kB from /proc/meminfo */
{
    for (; *t; ) { const char *a = t, *b = name; while (*b && *a == *b) a++, b++;
        if (!*b) { u32 v = 0; while (*a == ' ' || *a == '\t') a++; while (*a >= '0' && *a <= '9') v = v * 10 + (u32)(*a++ - '0'); return v; }
        while (*t && *t != '\n') t++; if (*t) t++; }
    return 0;
}
static int memory(struct log *l, struct note *e, u32 need)
{
    long n = 0, r; int fd = (int)sys_open_in("/proc/meminfo"); if (fd < 0) return 0;
    while (n < (long)sizeof l->text - 1 && (r = sys_read(fd, l->text + n, sizeof l->text - 1 - n)) > 0) n += r;
    sys_close(fd); l->text[n] = 0;
    e->freekb = field(l->text, "MemFree:"); e->filekb = field(l->text, "Active(file):") + field(l->text, "Inactive(file):"); e->needkb = need >> 10;
    return e->freekb + e->filekb >= e->needkb + (24u << 10);         /* 24 MB stay with the camera */
}
u32 engine(struct sd *d, struct log *l, struct note *e)
{
    u32 t = now_ms(), gap = e->sn - e->main - e->msz; int r, i;
    if (e->hdr & 4095 || e->hsz & 4095 || e->hsz - 4096 > 0x3f000 || e->main != e->hdr + e->hsz || e->msz - 4096 > 24u << 20 ||
        e->sn < e->main + e->msz || gap > 0x10000 || e->ssz - 1024 > 4u << 20 || e->head[0] != 0xff || e->head[1] != 0xdb || e->tail[14] != 0xff || e->tail[15] != 0xd9) { e->why = W_SHAPE; return 0; }
    /* the picture may grow by 10 MB; 1 to 5 are usual. Only what is written takes up memory */
    u32 cap = (e->msz + (10u << 20) + 4095) & ~4095u, all = e->hsz + cap + ((e->ssz + 4095) & ~4095u) + 4096 + SPARE;
    if (!memory(l, e, e->msz + ((e->level > 4 ? 5u : 3u) << 20) + e->ssz + (2u << 20))) { e->why = W_MEM; return 0; }
    if (l->buf) { sys_free(l->buf, l->bufsz); l->buf = 0; }          /* the last photo's: Sony has finished with it */
#ifdef T_NOMEM
    u32 b = 0;
#else
    u32 b = (u32)sys_alloc(all);
#endif
    if (!b) { e->why = W_NOMEM; return 0; }
    l->buf = b; l->bufsz = all;
    from = (const u8 *)e->main; left_in = e->msz; taken = given = 0; to = (u8 *)(b + e->hsz); left_out = cap; msrc = from; nosink = 1;
    e->seed = e->t0[1] ^ e->t0[0] * 0x9E3779B1u ^ e->no;
    r = fast_begin(0, 0, (const struct tile *)(d->eng + d->all), e->level, e->seed); e->ms[0] = now_ms() - t;
    if (!r) {
        u32 on[2] = { ~0u, ~0u }, was[2]; ran = 0; int started = 0;
        if (!sc4(175, 2, (long)on, (long)was, 8)) {                  /* our threads take no signals */
            for (i = 0; i < THREADS; i++) { alive[i] = 1; if (spawn(ALIVE, stack[i] + 2048, &alive[i]) > 0) started++; else alive[i] = 0; }
            sc4(175, 2, (long)was, 0, 8);
        }
        u32 t1 = now_ms(); if (!started) F.err = E_ARG;
        while (alive_now() && now_ms() - t1 < d->limit) nap(4);
        if (alive_now()) { __atomic_store_n(&F.err, E_ARG, __ATOMIC_SEQ_CST); wakeall(); e->why = W_TIME; for (i = 0; i < 500 && alive_now(); i++) nap(4); }
        if (alive_now()) { d->bad = e->why = W_STUCK; l->buf = 0; return 0; }       /* never touched again */
        r = fast_end(); e->ms[1] = F.scan_ms; e->ms[2] = F.enc_ms; e->ms[3] = F.out_ms; e->seen = ran;
    }
    e->ms[4] = now_ms() - t; e->err = (u32)r;
    if (r || left_in || given < 4096) { if (e->why != W_TIME) e->why = W_KIND; sys_free(b, all); l->buf = 0; return 0; }
    e->out = given - 2;
    u32 sn = (b + e->hsz + e->out + 4095) & ~4095u, t2 = now_ms();
    move((u8 *)sn, (const u8 *)e->sn, e->ssz); e->ms[5] = now_ms() - t2;
    for (u32 k = 0; k < INFO / 4; k++) l->rec[k] = ((const u32 *)(const void *)e->i)[k];
    l->rec[0x48 / 4] = b; l->rec[0x50 / 4] = b + e->hsz; l->rec[0x54 / 4] = e->out; l->rec[0x60 / 4] = sn;
    e->own = b; e->room = all; e->why = W_GRAIN; return (u32)l->rec;
}
