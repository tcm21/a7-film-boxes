/* Film grain added to a finished Sony A7 JPEG without unpacking it to pixels. Shared by the PC program and the camera app.
 * Every brightness block is read as its 64 frequencies, a block of a ready-made grain texture is added, and it is written again.
 * Colour blocks are copied bit for bit. Baseline 4:2:2 only, no restart markers (that is what the A7 writes).
 * Reads and writes the file in small pieces. No division by a variable, no floating point.
 * Before including: sys_open_in/out, sys_read, sys_write, sys_seek0, sys_sync, sys_close, now_ms. */
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned int u32; typedef signed char s8; typedef short s16;
#define PB 32u                        /* texture: NP patches of 32 x 32 blocks = 256 x 256 pixels; any two fit side by side */
#ifndef NP
#define NP 8u                         /* 8 or 16 */
#endif
#define BLOCKS (NP*PB*PB)
/* the texture: 64 quantiser steps it was made for, where each block's list starts (BLOCKS + 1 numbers), the lists: value << 8 | place, place 0 first,
 * then the strongest first */
struct tile { u8 q[64]; u32 at[BLOCKS + 1]; s16 e[]; };
#define TILE_MAX (64 + 4*(BLOCKS + 1) + 2*64*BLOCKS)
enum { E_OPEN = 1, E_READ, E_WRITE, E_FORMAT, E_KIND, E_DAMAGED, E_INDEX, E_ARG };
#define INB (256u<<10)
#define OUTB (128u<<10)
#define SLACK 8192u                   /* more than one 16 x 8 piece can take, read or written */
/* values that several threads use must not be static: a compiler may keep static ones in registers across a lock, or drop them */
#define SHARED __attribute__((visibility("hidden")))
SHARED u8 gi[INB + 16], go[OUTB + SLACK], mb[4096];
struct huff { u16 fast[512]; u32 maxc[18]; int off[17]; u8 sym[256]; u16 code[256]; u8 len[256]; };
SHARED struct huff H[4]; SHARED int bad, fdi, fdo, eof;
SHARED const u8 *ip, *iend; static u32 ib; SHARED u32 ipos; static int in_n;   /* ipos: place in the file of gi[0] */
SHARED u8 *op; static u32 ob; SHARED u32 opos; static int on;                   /* opos: place in the file of go[0] */
struct grain_stats { u32 in, out, total, read, write; };
SHARED struct grain_stats gs;

SHARED const u8 *msrc; SHARED u32 mleft; SHARED int nosink;       /* photo in memory instead of a file; result thrown away */
#ifdef OWN_IO            /* the save hook brings its own: from memory to memory */
static long rd(void *b, u32 n), wr(const void *b, u32 n);
#else
static long rd(void *b, u32 n) { u32 i; u8 *d = b; if (!msrc) return sys_read(fdi, b, n); if (n > mleft) n = mleft; for (i = 0; i < n; i++) d[i] = msrc[i]; msrc += n; mleft -= n; return (long)n; }
static long wr(const void *b, u32 n) { return nosink ? (long)n : sys_write(fdo, b, n); }
#endif

static void refill(void) {             /* keeps 16 bytes before ip */
    u32 k = (u32)(ip - gi), n; const u8 *s; u8 *d = gi; long r; u32 t;
    if (k > 16) { k -= 16; n = (u32)(iend - gi) - k; for (s = gi + k, r = (long)n; r > 0; r--) { *d++ = *s++; __asm__ volatile("" : : : "memory"); } ip -= k; iend -= k; ipos += k; }
    t = now_ms();
    while (!eof && iend < gi + INB) { u32 room = (u32)(gi + INB - iend); r = rd((void *)iend, room > 65536 ? 65536 : room); if (r < 0) { bad = E_READ; eof = 1; } else if (!r) eof = 1; else iend += r; }
    gs.read += now_ms() - t;
}
static void put_out(u8 *b, u32 n) { u32 t = now_ms(); while (n && !bad) { long r = wr(b, n); if (r <= 0) bad = E_WRITE; else { b += r; n -= (u32)r; } } gs.write += now_ms() - t; }
static void drain(void) { u32 n = (u32)(op - go); put_out(go, n); opos += n; op = go; }

static int mk(struct huff *h, const u8 *p) {
    u32 c = 0, k = 0, l, i, j; const u8 *s = p + 16;
    for (i = 0; i < 512; i++) h->fast[i] = 0;
    for (i = 0; i < 256; i++) h->len[i] = 0, h->sym[i] = 0;
    for (l = 1; l <= 16; l++) { h->off[l] = (int)k - (int)c;
        for (i = 0; i < p[l - 1]; i++, k++, c++) { if (k > 255 || c >= 1u << l || h->len[s[k]]) return 0; h->sym[k] = s[k]; h->code[s[k]] = (u16)c; h->len[s[k]] = (u8)l;
            if (l <= 9) for (j = 0; j < 1u << (9 - l); j++) h->fast[(c << (9 - l)) | j] = (u16)(l << 8 | s[k]); }
        h->maxc[l] = c << (16 - l); c <<= 1; }
    return 1;
}
#define FILL() while (in_n <= 24) { u32 v_ = ip < iend ? *ip : 0; if (v_ == 0xFF) { if (ip[1] == 0) ip += 2; else v_ = 0; } else ip++; ib |= v_ << (24 - in_n); in_n += 8; }
#define DROP(n) do { ib <<= (n); in_n -= (n); } while (0)
static inline void put(u32 v, int n) { ob |= v << (32 - on - n); on += n; while (on >= 8) { u8 b = (u8)(ob >> 24); *op++ = b; if (b == 0xFF) *op++ = 0; ob <<= 8; on -= 8; } }
static inline u32 sym(const struct huff *h) {
    u32 f, t, l; FILL(); f = h->fast[ib >> 23]; if (f) { DROP(f >> 8); return f & 255; }
    t = ib >> 16; for (l = 10; l < 17 && t >= h->maxc[l]; l++) { }
    if (l > 16) { bad = E_DAMAGED; return 0; }
    f = h->sym[((int)(t >> (16 - l)) + h->off[l]) & 255]; DROP(l); return f;
}
static inline int ext(u32 s) { u32 v; int r; if (!s) return 0; FILL(); v = ib >> (32 - s); DROP(s); r = (int)v; return v >> (s - 1) ? r : r - (int)((1u << s) - 1); }
static inline void code(const struct huff *h, u32 y) { u32 l = h->len[y]; if (!l) { bad = E_DAMAGED; return; } put(h->code[y], (int)l); }
static inline void val(const struct huff *h, u32 run, int v) {
    u32 a = (u32)(v < 0 ? -v : v), s = a ? 32u - (u32)__builtin_clz(a) : 0; code(h, run << 4 | s);
    if (s) put((u32)(v < 0 ? v + (int)((1u << s) - 1) : v), (int)s);
}
/* the MPF index says how long the main picture is and where the second, screen-size one starts: both move when the file grows */
static int le; static u32 g4(const u8 *p) { return le ? p[0] | (u32)p[1] << 8 | (u32)p[2] << 16 | (u32)p[3] << 24 : p[3] | (u32)p[2] << 8 | (u32)p[1] << 16 | (u32)p[0] << 24; }
static u32 g2(const u8 *p) { return le ? p[0] | (u32)p[1] << 8 : p[1] | (u32)p[0] << 8; }
static void p4(u8 *p, u32 v) { int i; for (i = 0; i < 4; i++) p[le ? i : 3 - i] = (u8)(v >> (8 * i)); }
static int mpf(u8 *b, u32 room, u32 grow) {
    u32 o, k, c, n, v, j; if (room < 8) return 0; le = b[0] == 'I'; o = g4(b + 4); if (o > room - 2) return 0; c = g2(b + o); if (c > 64 || o + 2 + c * 12 > room) return 0;
    for (k = 0; k < c; k++) { u8 *t = b + o + 2 + k * 12; if (g2(t) != 0xB002) continue; n = g4(t + 4); v = g4(t + 8); if (n > room || v > room - n) return 0;
        for (j = 0; j + 16 <= n; j += 16) { u8 *e = b + v + j; if (!j) p4(e + 4, g4(e + 4) + grow); else if (g4(e + 8)) p4(e + 8, g4(e + 8) + grow); } return 1; }
    return 0;
}
/* strength over brightness: a little at black, full from about 70 to 150, none at white (of 16) */
static const u8 tone[17] = {3,7,10,13,15,16,16,16,16,15,14,12,10,7,4,2,0};
SHARED u8 lv[256], q[64]; SHARED s16 sm[65][64]; static u32 sm_div(u32 a, u32 b) { u32 r = 0, i; for (i = 24; i--; ) if (a >> i >= b) { a -= b << i; r |= 1u << i; } return r; }

SHARED u32 W, Ht, mp, ml, t0; SHARED int dlo, dhi;
static u32 first_rnd(u32 seed) { u32 r = seed * 0x9E3779B1u ^ 0x2545F491u; return r ? r : 1; }
static void shut(void) { if (fdi >= 0) sys_close(fdi); if (fdo >= 0 && sys_close(fdo) < 0 && !bad) bad = E_WRITE; fdi = fdo = -1; }

/* opens the files, reads the photo's header and copies it, and makes the strength tables. Returns 0 or E_... */
static int grain_head(const char *src, const char *dst, const struct tile *tile, u32 level) {
    u32 i, x, scan = 0, have = 0; const u8 *tq = tile->q;
    W = Ht = mp = ml = 0; t0 = now_ms();
    bad = 0; eof = 0; ib = ob = 0; in_n = on = 0; ipos = opos = 0; ip = iend = gi; op = go; gs.in = gs.out = gs.total = gs.read = gs.write = 0; fdo = -1;
    if (level > 15) return E_ARG;
    fdi = -1; if (!msrc) { fdi = (int)sys_open_in(src); if (fdi < 0) return E_OPEN; }
    refill();
    for (i = 2; !scan && !bad; ) {
        u32 m, l, e; const u8 *p = gi + i + 4; if (gi + i + 4 > iend || gi[i] != 0xFF || gi[0] != 0xFF || gi[1] != 0xD8) { bad = E_FORMAT; break; }
        m = gi[i + 1]; l = (u32)gi[i + 2] << 8 | gi[i + 3]; e = i + 2 + l; if (l < 2 || gi + e > iend) { bad = E_FORMAT; break; }
        if (m == 0xDB) { while (p + 65 <= gi + e) { if (p[0] > 3) bad = E_KIND; if (!p[0]) { for (x = 0; x < 64; x++) q[x] = p[1 + x]; have |= 1; } p += 65; } }
        else if (m == 0xC4) { while (p + 17 <= gi + e) { u32 k = 0, t = (u32)(p[0] >> 4) * 2 + (p[0] & 1); for (x = 0; x < 16; x++) k += p[1 + x]; if (p[0] & 0xEE || k > 256 || p + 17 + k > gi + e || !mk(&H[t], p + 1)) { bad = E_FORMAT; break; } have |= 2u << t; p += 17 + k; } }
        else if (m == 0xC0) { if (l < 17 || p[0] != 8 || p[5] != 3 || p[7] != 0x21 || p[8] || p[10] != 0x11 || p[13] != 0x11) bad = E_KIND; else { Ht = (u32)p[1] << 8 | p[2]; W = (u32)p[3] << 8 | p[4]; } }
        else if (m == 0xDD || (m > 0xC0 && m < 0xD0 && m != 0xC8 && m != 0xCC)) bad = E_KIND;
        else if (m == 0xE2 && l > 14 && p[0] == 'M' && p[1] == 'P' && p[2] == 'F' && !p[3]) { if (l - 6 > sizeof mb) bad = E_INDEX; else { mp = i + 8; ml = l - 6; for (x = 0; x < ml; x++) mb[x] = gi[mp + x]; } }
        else if (m == 0xDA) { if (l != 12 || p[0] != 3 || p[2] != 0 || p[4] != 0x11 || p[6] != 0x11) bad = E_KIND; scan = e; }
        i = e;
    }
    if (!bad && (have != 31 || !W || !Ht)) bad = E_FORMAT;
    for (i = 0; i < 64; i++) if (!q[i] || !tq[i]) bad = bad ? bad : E_FORMAT;
    if (bad) { shut(); return bad; }
    if (!nosink) { fdo = (int)sys_open_out(dst); if (fdo < 0) { shut(); return E_WRITE; } }
    for (i = 0; i < 256; i++) lv[i] = (u8)(((((u32)tone[i >> 4] * (16 - (i & 15)) + (u32)tone[(i >> 4) + 1] * (i & 15)) * level) + 30) / 60);
    /* the texture is divided by the steps of one JPEG quality: turn it into this photo's */
    for (i = 0; i < 65; i++) for (x = 0; x < 64; x++) sm[i][x] = (s16)(q[x] == tq[x] ? i : sm_div(2 * i * tq[x] + q[x], 2u * q[x]));
    dhi = (int)sm_div(1023, q[0]); dlo = -(int)sm_div(1024, q[0]);
    put_out(gi, scan); opos = scan; ip = gi + scan;
    return bad;
}
/* after the main picture: whatever follows it is copied as it is, and the index is corrected */
static int grain_tail(void) { u32 eoi;
    if (!bad) {                         /* whatever follows the main picture is copied as it is */
        ip = ip - gi > 8 ? ip - 8 : gi; if (!eof) refill();
        while (ip < iend - 1 && !(ip[0] == 0xFF && ip[1] == 0xD9)) ip++;
        if (ip >= iend - 1) bad = E_DAMAGED;
        eoi = ipos + (u32)(ip - gi); drain();
        if (!bad && mp && !mpf(mb, ml, opos - eoi)) bad = E_INDEX;
        while (!bad && ip < iend) { u32 n = (u32)(iend - ip); put_out((u8 *)ip, n); opos += n; ip = iend; refill(); }
        gs.in = ipos + (u32)(iend - gi);
        if (!bad && mp) { if (!nosink && sys_seek(fdo, mp) != (long)mp) bad = E_WRITE; put_out(mb, ml); }
        if (!bad && !nosink) { u32 t = now_ms(); if (sys_sync(fdo) < 0) bad = E_WRITE; gs.write += now_ms() - t; }
    }
    shut();
    gs.out = opos; gs.total = now_ms() - t0; return bad;
}

/* level 0 to 15, 0 = no grain: the copy equals the photo. Returns 0 or E_...; gs holds sizes and times. lim: stop early, for counting.
 * One thread, the plain way: the reference for the fast version, and its stand-in for unusual photos */
static int grain_run(const char *src, const char *dst, const struct tile *tile, u32 level, u32 seed, u32 lim) {
    u32 x, y, pa = 0, pl = 16, row = 0, rnd = first_rnd(seed); int dc = 0, odc = 0, r = grain_head(src, dst, tile, level);
    if (r) return r;
    { u32 mw = (W + 15) >> 4, mh = (Ht + 7) >> 3, cnt = 0; const struct huff *yd = &H[0], *ya = &H[2], *cd = &H[1], *ca = &H[3];
    for (y = 0; y < mh && cnt < lim && !bad; y++) {
        if (!(y & (PB - 1))) { rnd ^= rnd << 13; rnd ^= rnd >> 17; rnd ^= rnd << 5; row = rnd; }
        pl = 16;
        for (x = 0; x < mw && cnt < lim; x++, cnt++) { u32 b;
            if (!(x & 15)) { u32 r = (row ^ (x >> 4) * 0x9E3779B1u) * 0x85EBCA6Bu; pa = (r ^ r >> 15) >> 9 & (NP - 1); if (pa == pl) pa = (pa + 5) & (NP - 1); pl = pa; }   /* which patch */
            if ((u32)(iend - ip) < SLACK && !eof) refill();
            if (op >= go + OUTB) drain();
            if (bad) break;
            if (ip >= iend) { bad = E_DAMAGED; break; }
            for (b = 0; b < 2; b++) { s16 z[64]; int g[64]; const s16 *e, *ee; const s16 *f; u32 k, m, s; int d;
                dc += ext(sym(yd) & 15); d = (dc * q[0] >> 3) + 128; if (d < 0) d = 0; if (d > 255) d = 255;
                k = (pa * PB + (y & (PB - 1))) * PB + ((x * 2 + b) & (PB - 1)); e = tile->e + tile->at[k]; ee = tile->e + tile->at[k + 1]; for (k = 0; k < 64; k++) g[k] = 0;
                for (; e < ee; e++) g[*e & 63] = *e >> 8;
                f = sm[lv[d]];
                for (k = 0; k < 64; k += 2) { z[k] = (s16)((g[k] * f[k] + 32) >> 6); z[k + 1] = (s16)((g[k + 1] * f[k + 1] + 32) >> 6); }
                for (k = 1; k < 64; k++) { s = sym(ya); if (!(s & 15)) { if (s != 0xF0) break; k += 15; continue; } k += s >> 4; if (k > 63) { bad = E_DAMAGED; break; } z[k] = (s16)(z[k] + ext(s & 15)); }
                d = dc; if (z[0]) { d += z[0]; if (d > dhi) d = dc > dhi ? dc : dhi; if (d < dlo) d = dc < dlo ? dc : dlo; }
                val(yd, 0, d - odc); odc = d;
                for (k = 1, m = 0; k < 64; k++) { int a = z[k]; if (!a) { m++; continue; } while (m > 15) { code(ya, 0xF0); m -= 16; }
                    if (a > 1023) a = 1023; if (a < -1023) a = -1023;
                    val(ya, m, a); m = 0; }
                if (m) code(ya, 0); }
            for (b = 0; b < 2; b++) { u32 k, s, w; s = sym(cd) & 15; code(cd, s); if (s) { FILL(); w = ib >> (32 - s); DROP(s); put(w, (int)s); }
                for (k = 1; k < 64; k++) { s = sym(ca); code(ca, s); if (!(s & 15)) { if (s != 0xF0) break; k += 15; continue; }
                    k += s >> 4; if (k > 63) { bad = E_DAMAGED; break; } s &= 15; FILL(); w = ib >> (32 - s); DROP(s); put(w, (int)s); } } }
    }
    if (on) put((1u << (8 - on)) - 1, 8 - on);
    if (cnt >= lim) { shut(); return bad; } }
    return grain_tail();
}
