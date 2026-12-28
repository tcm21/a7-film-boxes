/* Runs inside the menu program when it hands a photo to the card: stands in for MprIf::WriteStill(this, param, info, count).
 * With grain on it loads the grain code once (checksum first), lets it make the photo with grain in memory of our own, and gives Sony a
 * copy of its record that points there. Sony's own record and its memory stay as they are, and anything unexpected leaves them in use:
 * then the photo is saved without grain. Afterwards a helper notes when the save has ended and gives the memory back.
 * Position independent, no library calls. */
typedef unsigned u32; typedef unsigned char u8;
#include "data.h"
#define DMB() __asm__ volatile("dmb" : : : "memory")
#define HID __attribute__((visibility("hidden")))

static inline __attribute__((always_inline)) long sc6(long n, long a, long b, long c, long d, long e, long f)
{
    register long r0 __asm__("r0") = a, r1 __asm__("r1") = b, r2 __asm__("r2") = c, r3 __asm__("r3") = d, r4 __asm__("r4") = e, r5 __asm__("r5") = f, r8 __asm__("r8") = n;
    __asm__ volatile("push {r7}\n mov r7, r8\n svc 0\n pop {r7}" : "+r"(r0) : "r"(r1), "r"(r2), "r"(r3), "r"(r4), "r"(r5), "r"(r8) : "memory", "cc");
    return r0;
}
static __attribute__((noinline)) long sc(long n, long a, long b, long c, long d) { return sc6(n, a, b, c, d, 0, 0); }
static __attribute__((noinline)) void nap(u32 ms) { u32 t[2] = { 0, 0 }; while (ms >= 1000) { ms -= 1000; t[0]++; } t[1] = ms * 1000000; while (sc(162, (long)t, (long)t, 0, 0) == -4) ; }
static void now(u32 *t) { sc(263, 1, (long)t, 0, 0); }
static __attribute__((noinline)) int look(int fd, u32 at, void *v, u32 n) { return sc6(180, fd, (long)v, n, 0, at, 0) == (long)n; }          /* pread64 */
static __attribute__((noinline)) void copy(void *d, const void *s, u32 n) { char *p = d; const char *q = s; while (n--) { *p++ = *q++; __asm__ volatile("" : : : "memory"); } }
static __attribute__((noinline)) void clear(u32 a, u32 n) { for (volatile u32 *p = (volatile u32 *)a; n; n -= 4) *p++ = 0; }
static u32 add(u32 *p, u32 v) { return __atomic_add_fetch(p, v, __ATOMIC_SEQ_CST); }
/* finds the mapping that holds all of a..b and keeps the rest of its line: rights, real address, name */
static int mapping(struct sd *d, struct log *l, struct note *e, u32 a, u32 b)
{
    int fd = sc(5, (long)d->maps, 0, 0, 0), hit = 0, n; if (fd < 0) return 0;
    u32 v = 0, from = 0, f = 0, k = 0;
    while (hit < 2 && (n = sc(3, fd, (long)l->text, sizeof l->text, 0)) > 0) for (int i = 0; i < n && hit < 2; i++) {
        char c = l->text[i];
        if (c == '\n') { if (hit) hit = 2; f = v = 0; }
        else if (hit) { if (k < sizeof e->map - 1) e->map[k++] = c; }
        else if (f == 0 && c == '-') { from = v; v = 0; f = 1; }
        else if (f == 1 && c == ' ') { f = 2; if (from <= a && b <= v) { hit = 1; l->lo = from; l->hi = v; } }
        else if (f < 2) v = v << 4 | (u32)(c <= '9' ? c - '0' : c - 'a' + 10);
    }
    sc(6, fd, 0, 0, 0); return hit && e->map[0] == 'r';
}
HID __attribute__((used, noreturn)) void helper(struct sd *d, struct note *e)
{
    struct log *l = (struct log *)d->log;
    u32 prio = 0, w; sc(156, 0, 0, (long)&prio, 0);             /* an ordinary program's priority, not the menu's */
    int fd = sc(5, (long)d->selfmem, 0, 0, 0), r = 0;
    /* the save routine's own return address stays on its stack until it has returned and Sony calls the next function */
    for (; !e->done; r++) {
        e->polls++;
        if (l->seq != e->no) e->done = 2;
        else if (fd < 0 || r >= 12000 || !look(fd, e->sp + 0x2c, &w, 4)) e->done = 3;
        else if (w != e->ret) e->done = 1;
        if (e->done) { if (e->done != 3) now(e->t2); break; }
        nap(5);
    }
    if (fd >= 0) sc(6, fd, 0, 0, 0);
    if (e->own && e->done == 1) {
        u32 k = 0; const u32 *h = (const u32 *)e->own; while (k < e->hsz / 4 && !h[k]) k++;
        e->hat = 4 * k; const u32 *w = h + e->hsz / 4; u32 a = 0, b = 0;
        for (k = e->out >> 2; k && l->seq == e->no; k--) { a += *w++; b += a; }
        if (!k) { e->sum[0] = a; e->sum[1] = b; }
        for (r = 0; r < 200 && l->seq == e->no && !d->stop; r++) nap(10);
        /* give the memory back, unless the next photo has come: it may be using it */
        if (__atomic_exchange_n(&d->in, 1, __ATOMIC_SEQ_CST) == 0) {
            if (l->seq == e->no && l->buf) { sc(91, l->buf, l->bufsz, 0, 0); l->buf = 0; }
            DMB(); d->in = 0;
        }
    }
    DMB(); for (;;) sc(1, 0, 0, 0, 0);
}
__attribute__((naked, used)) static long spawn(struct sd *d, u32 flags, u32 *top, struct note *e, u32 *alive)
{
    __asm__("push {r4, r5, r6, r7, r8, lr}\n mov r6, r0\n mov r5, r3\n ldr r4, [sp, #24]\n mov r0, r1\n mov r1, r2\n movs r2, #0\n movs r3, #0\n movs r7, #120\n svc 0\n"
            " cmp r0, #0\n bne 1f\n mov r0, r6\n mov r1, r5\n bl helper\n 1: pop {r4, r5, r6, r7, r8, pc}\n");
}
/* the grain code and its texture, from the app's folder into memory of our own; used only if every byte is right */
static int load(struct sd *d, struct note *e)
{
    const struct place *f = &d->at[d->cur & 1]; u32 tile = d->tile, z = (d->all + tile + 4095) & ~4095u, b = sc6(192, 0, z, 7, 0x22, -1, 0), at = 0, s1 = 0, s2 = 0; if (b > 0xfffff000u) { e->why = W_NOMEM; return 0; }
    int fd = sc(5, (long)f->file, 0, 0, 0), n = 0; if (fd >= 0) sc(19, fd, f->skip, 0, 0);
    while (fd >= 0 && at < d->code + tile) {
        u32 left = at < d->code ? d->code - at : d->code + tile - at; if (left > 65536) left = 65536;
        if ((n = sc(3, fd, b + (at < d->code ? at : at - d->code + d->all), left, 0)) <= 0) break;
        at += n;
    }
    if (fd >= 0) sc(6, fd, 0, 0, 0);
    if (at != d->code + tile) e->why = W_LOAD;
    else {
        for (u32 *w = (u32 *)b, k = d->code >> 2; k; k--) { s1 += *w++; s2 += s1; }
        for (u32 *w = (u32 *)(b + d->all), k = tile >> 2; k; k--) { s1 += *w++; s2 += s1; }
        if (s1 == d->sum[0] && s2 == d->sum[1]) { sc(0xf0002, b, b + d->code, 0, 0); DMB(); d->eng = b; return 1; }
        e->why = W_SUM;
    }
    sc(91, b, z, 0, 0); return 0;
}
static void drop(struct sd *d) { if (d->eng && !d->bad) { sc(91, d->eng, (d->all + d->tile + 4095) & ~4095u, 0, 0); d->eng = 0; } }
/* The box a photo was taken with. By the time a photo is saved the user may have picked another. Sony's maker note, ready in memory (record +0x38),
 * holds the colour matrix that was used, tag 0x9408, every byte b below 249 as b*b*b mod 249; and every look has its own matrix. Standard's stands in
 * it several times, also with a look on, so a look counts first. Returns 0 for Standard, 7 if none of them is there */
static u32 taken(struct sd *d, struct log *l, struct note *e, const char *p)
{
    u32 mask = *(const u32 *)(const void *)(p + BOX_MASK) | 1; u8 want[7][18]; u32 at = *(u32 *)(void *)(e->i + 0x38), n = *(u32 *)(void *)(e->i + 0x3c), hit = 7;
    for (int i = 0; i < 7; i++) for (int k = 0; k < 18; k++) {
        u32 b = ((const u8 *)p)[BOX_LOOKS + BOX_LOOK * i + BOX_MATRIX + k], v = b;
        if (b < 249) { v = b * b * b; for (int s = 16; s >= 0; s--) if (v >= 249u << s) v -= 249u << s; }
        want[i][k] = v;
    }
    if (!at || n - 18 > 0x40000) return hit;
    int fd = sc(5, (long)d->selfmem, 0, 0, 0); if (fd < 0) return hit;
    for (u32 o = 0; o + 18 <= n && hit - 1 > 5; ) {
        u32 z = n - o; if (z > sizeof l->text) z = sizeof l->text; if (!look(fd, at + o, l->text, z)) break;
        for (u32 k = 0; k + 18 <= z && hit - 1 > 5; k++) for (u32 i = 0; i < 7; i++) if (mask >> i & 1) {
            const u8 *t = (const u8 *)l->text + k; int c = 0; while (c < 18 && t[c] == want[i][c]) c++;
            if (c == 18 && (hit == 7 || (i && !hit))) { hit = i; e->at = o + k; }
        }
        o += z - 17;
    }
    sc(6, fd, 0, 0, 0); return hit;
}
/* the grain this photo gets. The look is known by its name, as A7 Film Boxes shows it; that app's data is only read */
static void choose(struct sd *d, struct log *l, struct note *e)
{
    const char *p = (const char *)d->boxes; e->box = 0;
    if (*(const u32 *)(const void *)(p + BOX_MAGIC_AT) == BOX_MAGIC) {
        u32 n = e->menu = *(const u32 *)(const void *)p, t = d->mode ? taken(d, l, e, p) : 7; e->how = t < 7 ? 1 : 2; if (t < 7) n = t;
        if (n - 1 < 6) { e->box = n; copy(e->look, p + BOX_LOOKS + BOX_LOOK * n, 15); } }
    if (d->mode == M_ALL) { e->level = ALL_LEVEL; return; }
    if (d->mode != M_LOOKS) return;
    e->why = e->box ? W_NEWLOOK : W_NOLOOK; if (!e->box) return;
    for (int i = 0; i < NLOOKS; i++) { const struct grainof *g = &d->look[i]; int k = 0; while (k < 16 && g->name[k] == e->look[k]) k++;
        if (k == 16) { e->level = g->level; e->why = e->level ? W_OFF : W_LOOK0; return; } }
}
static void take(struct sd *d, u32 *r)
{
    struct log *l = (struct log *)d->log;
    if (!l) {
        u32 z = (sizeof *l + 4095) & ~4095u; l = (struct log *)sc6(192, 0, z, 3, 0x22, -1, 0);
        if ((u32)l > 0xfffff000u) { add(&d->fails, 1); return; }
        l->magic = SD_MAGIC; l->size = sizeof *l; DMB(); d->log = (u32)l;
    }
    l->seq = l->n + 1; DMB();                                   /* tells the last photo's helper to stop; Sony has finished that save */
    for (int k = 0; d->busy; k++) { if (k == 80) { l->seq = l->n; add(&d->missed, 1); return; } nap(5); }
    if (l->buf) { sc(91, l->buf, l->bufsz, 0, 0); l->buf = 0; }  /* the last photo's, also when this one gets no grain */
    u32 k = l->n, c = r[3], new = 0; while (k >= NNOTES) k -= NNOTES;
    struct note *e = &l->e[k]; clear((u32)e, sizeof *e);
    now(e->t0); e->count = c; e->param = r[1]; e->info = r[2]; e->from = r[5]; e->sp = (u32)(r + 6); e->ret = r[6 + 0x2c / 4];
    e->tid = sc(224, 0, 0, 0, 0); e->policy = sc(157, 0, 0, 0, 0); sc(155, 0, (long)&e->prio, 0, 0); sc(242, 0, 4, (long)&e->cores, 0);
    e->no = ++l->n;
    if (c - 1 < 2) { if (r[1]) copy(e->p, (void *)r[1], 64 * c); if (r[2]) copy(e->i, (void *)r[2], INFO); }
    copy(&e->hdr, e->i + 0x48, 16); copy(&e->sn, e->i + 0x60, 8);
    u32 end = e->sn + e->ssz; choose(d, l, e);
    if (c != 1 || !e->hdr || !e->msz) e->why = W_COUNT;
    else if (e->hdr >= e->main || e->main >= e->sn || e->sn >= end || e->msz > end - e->main || !mapping(d, l, e, e->hdr, end)) e->why = W_MAP;
    else {
        copy(e->head, (void *)e->main, 16); copy(e->tail, (void *)(e->main + e->msz - 16), 16);
        if (e->level && d->bad) e->why = W_BAD;
        else if (e->level) {
            if (d->eng || load(d, e)) new = ((u32 (*)(struct sd *, struct log *, struct note *))d->eng)(d, l, e);
        }
        if (d->eng && !d->bad) sc(220, d->eng + d->code, d->all - d->code, 4, 0);     /* working memory: empty again, whatever happened */
    }
    if (d->mode == M_OFF) drop(d);
    now(e->t1); DMB(); if (new) r[2] = new;
    u32 all[2] = { ~0u, ~0u }, old[2]; if (sc(175, 2, (long)all, (long)old, 8)) { add(&d->fails, 1); return; }       /* the helper takes no signals */
    d->busy = 1; if (spawn(d, 0x250f00, l->stack + 1024, e, &d->busy) <= 0) { add(&d->fails, 1); d->busy = 0; }
    sc(175, 2, (long)old, 0, 8);
}
HID __attribute__((used)) void before(struct sd *d, u32 *r)
{
    if (d->stop) return;
    add(&d->calls, 1);
    int k = 0; while (__atomic_exchange_n(&d->in, 1, __ATOMIC_SEQ_CST)) { if (++k == 80) { add(&d->missed, 1); return; } nap(5); }
    take(d, r); DMB(); d->in = 0;
}
__attribute__((naked, used, section(".text.first"))) void first(void)
{
    __asm__(".global wdata, worig, save_in\nwdata: .word 0\nworig: .word 0\n .thumb_func\nsave_in: push {r0-r3, r12, lr}\n mov r1, sp\n ldr r0, wdata\n bl before\n"
            " pop {r0-r3, r12, lr}\n ldr.w pc, worig\n");
}
