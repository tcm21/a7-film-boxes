/* The same grain, shared between threads. One thread at a time walks through the photo's code and finds where each row of 8 lines starts;
 * any number of threads add grain to the rows; one at a time joins the results in order. Gives the same bytes as grain_run.
 * fast_begin, then fast_work from as many threads as wanted (one is enough), then fast_end when all have returned.
 * Before including: graincore.h, and futex_wait(address, value), futex_wake(address, how many). */
#define SLOTS 24u
#define INW (32u<<10)                 /* 32-bit words per row, read and written: far more than a usual row; beyond it E_BIG */
#define OUTW (64u<<10)
#define PAD 512u                      /* one 16 x 8 piece is at most 208 words */
#define MAXMCU 1024u
enum { E_BIG = 20 };
#define TBITS 11
typedef u32 __attribute__((may_alias)) w32;
struct slot { u32 start, words, dc_known, rnd; int dc, state; u16 clen[MAXMCU]; u32 in[INW + PAD], out[OUTW + PAD]; u32 bits; };
SHARED struct slot S[SLOTS];
enum { FREE, SCANNED, CODED };
SHARED struct { u32 rows, mw, scan_next, enc_next, out_next; int scan_busy, out_busy, err, done; u32 p, avail, total; int dc, end; u32 acc, an, rnd, oacc, on, scan_ms, enc_ms, out_ms, wall; const struct tile *tile; int plain; } F;
SHARED u16 skip[2][1 << TBITS];       /* scanning: bits | places << 5 | end of block << 12, for as many codes as fit; [0] brightness, [1] colour */
SHARED u32 dec[1 << TBITS];           /* brightness: value << 16 | places << 8 | bits, one code with its value */
SHARED u32 enc[256], endc[256];       /* code << 8 | length */
SHARED u32 small[512];                /* brightness values -16 to 15 after 0 to 15 zeros, ready to write: code and value << 5 | length */

/* one lock for everything shared, and one counter to sleep on */
SHARED u32 lk, gen;
static void lock(void) { u32 c = 0; if (__atomic_compare_exchange_n(&lk, &c, 1, 0, __ATOMIC_ACQUIRE, __ATOMIC_RELAXED)) return;
    if (c != 2) c = __atomic_exchange_n(&lk, 2, __ATOMIC_ACQUIRE); while (c) { futex_wait(&lk, 2); c = __atomic_exchange_n(&lk, 2, __ATOMIC_ACQUIRE); } }
static void unlock(void) { if (__atomic_exchange_n(&lk, 0, __ATOMIC_RELEASE) == 2) futex_wake(&lk, 1); }
static void rest(void) { u32 g = __atomic_load_n(&gen, __ATOMIC_RELAXED); unlock(); futex_wait(&gen, g); lock(); }   /* with the lock held */
static void wakeall(void) { __atomic_fetch_add(&gen, 1, __ATOMIC_RELAXED); futex_wake(&gen, 0x7fffffff); }

static u32 look(const struct huff *h, u32 w, u32 *len) {     /* the code at the top of w; len 0 = none */
    u32 l, f = h->fast[w >> 23]; if (f) { *len = f >> 8; return f & 255; }
    for (l = 10; l < 17; l++) if (w >> 16 < h->maxc[l]) { *len = l; return h->sym[((int)(w >> (32 - l)) + h->off[l]) & 255]; }
    *len = 0; return 0;
}
static void tables(void) { u32 c, i, l, y;
    for (c = 0; c < 2; c++) for (i = 0; i < 1u << TBITS; i++) { u32 bits = 0, adv = 0, e = 0, w = i << (32 - TBITS);
        for (;;) { u32 n; y = look(&H[2 + c], w << bits, &l); if (!l) break; n = l + (y & 15); if (bits + n > TBITS) break;
            if (!(y & 15) && y != 0xF0) { bits += n; e = 1; break; }
            if (adv + (y >> 4) + 1 > 63) break; bits += n; adv += (y >> 4) + 1; if (bits >= TBITS) break; }
        skip[c][i] = (u16)(bits | adv << 5 | e << 12); }
    for (i = 0; i < 1u << TBITS; i++) { u32 w = i << (32 - TBITS), s, v; y = look(&H[2], w, &l); s = y & 15; dec[i] = 0; if (!l || !s || l + s > TBITS) continue;
        v = w << l >> (32 - s); dec[i] = (v >> (s - 1) ? v : v - ((1u << s) - 1)) << 16 | (y >> 4) << 8 | (l + s); }
    for (i = 0; i < 512; i++) { int n = (int)(i & 31) - 16; u32 a = (u32)(n < 0 ? -n : n), b; small[i] = 0; if (!a) continue; b = 32u - (u32)__builtin_clz(a); y = i >> 5 << 4 | b;
        small[i] = ((u32)H[2].code[y] << b | ((u32)(n < 0 ? n - 1 : n) & ((1u << b) - 1))) << 5 | (H[2].len[y] + b); }
    for (i = 0; i < 256; i++) { enc[i] = (u32)H[2].code[i] << 8 | H[2].len[i]; endc[i] = (u32)H[0].code[i] << 8 | H[0].len[i]; }
}
static inline u32 peek(const u32 *b, u32 p) { const u32 *a = b + (p >> 5); u32 s = p & 31; return a[0] << s | a[1] >> 1 >> (31 - s); }

/* takes the photo's code bytes without the stuffed zeros, up to word lim of the row */
static u32 unstuff(u32 *b, u32 n, u32 lim) {
    u32 *d = b + n, *e = b + lim, acc = F.acc, an = F.an; const u8 *s = ip;
    while (d < e) { u32 v;
        if (!((unsigned long)s & 3) && s + 4 <= iend) { u32 w = *(const w32 *)s; if (!((~w - 0x01010101u) & w & 0x80808080u)) { w = __builtin_bswap32(w); s += 4; if (an) { *d++ = acc | w >> an; acc = w << (32 - an); } else *d++ = w; continue; } }
        if (s + 1 >= iend) { if (eof) { F.end = 1; break; } ip = s; refill(); s = ip; continue; }
        v = *s; if (v == 0xFF) { if (s[1]) { F.end = 1; break; } s += 2; } else s++;
        acc |= v << (24 - an); an += 8; if (an == 32) { *d++ = acc; acc = 0; an = 0; } }
    ip = s; F.acc = acc; F.an = an;
    if (F.end) { u32 i; F.total = (u32)(d - b) * 32 + an; *d++ = acc; for (i = 0; i < PAD - 2; i++) d[i] = 0; }
    return (u32)(d - b);
}
static u32 skipac(const struct huff *h, const u16 *t, const u32 *b, u32 p, int *er) { u32 k = 1;
    do { u32 w = peek(b, p), e = t[w >> (32 - TBITS)], n = k + (e >> 5 & 127), l, y;
        if (e && n <= 63 + (e < 4096)) { p += e & 31; k = n; if (e >= 4096) return p; continue; }
        y = look(h, w, &l); if (!l) { *er = E_DAMAGED; return p; } p += l + (y & 15); if (!(y & 15)) { if (y != 0xF0) return p; k += 16; } else { k += (y >> 4) + 1; if (k > 64) *er = E_DAMAGED; }
    } while (k < 64);
    return p; }
static int scan_row(struct slot *s, const struct slot *prev) {
    u32 i, x, b, n, p = F.p, a = F.avail, *in = s->in; int er = 0, dc = F.dc;
    if (prev) { const u32 *o = prev->in + (p >> 5); n = a - (p >> 5) + (F.end ? PAD - 2 : 0); for (i = 0; i < n; i++) in[i] = o[i]; a -= p >> 5; if (F.end) F.total -= p & ~31u; p &= 31; }
    s->start = p; s->dc = dc; s->dc_known = prev != 0; s->rnd = F.rnd;
    for (x = 0; x < F.mw; x++) {
        if (!F.end && a < (p >> 5) + 256) { if (a + 1024 > INW) return E_BIG; a = unstuff(in, a, a + 1024); if (bad) return bad; }
        for (b = 0; b < 2; b++) { u32 w = peek(in, p), l, y = look(&H[0], w, &l) & 15; if (!l) return E_DAMAGED;
            if (y) { u32 v = w << l >> (32 - y); dc += v >> (y - 1) ? (int)v : (int)v - (int)((1u << y) - 1); } p = skipac(&H[2], skip[0], in, p + l + y, &er); }
        n = p;
        for (b = 0; b < 2; b++) { u32 l, y = look(&H[1], peek(in, p), &l) & 15; if (!l) return E_DAMAGED; p = skipac(&H[3], skip[1], in, p + l + y, &er); }
        s->clen[x] = (u16)(p - n);
        if (er || (F.end && p > F.total) || dc > 40000 || dc < -40000) return E_DAMAGED;
    }
    s->words = a; F.p = p; F.avail = a; F.dc = dc; return 0;
}

#define PUT(v, n) do { u32 v_ = (v), n_ = (n), r_ = on_ + n_; if (r_ < 32) { ac_ |= v_ << (32 - r_); on_ = r_; } else { r_ -= 32; *o++ = ac_ | v_ >> r_; ac_ = r_ ? v_ << (32 - r_) : 0; on_ = r_; } } while (0)
static inline u32 bright(int dc) { int d = (dc * q[0] >> 3) + 128; return d < 0 ? 0 : d > 255 ? 255 : (u32)d; }
static inline int newdc(int dc, int z) { int d = dc; if (z) { d += z; if (d > dhi) d = dc > dhi ? dc : dhi; if (d < dlo) d = dc < dlo ? dc : dlo; } return d; }
static inline u32 patch(u32 rnd, u32 x, u32 pl) { u32 r = (rnd ^ (x >> 4) * 0x9E3779B1u) * 0x85EBCA6Bu, pa = (r ^ r >> 15) >> 9 & (NP - 1); return pa == pl ? (pa + 5) & (NP - 1) : pa; }
/* the block's values into z; mm: which places hold something, place 0 at the top */
static __attribute__((noinline)) u32 read_ac(const u32 *in, u32 p, s16 *z, u32 *mm) { u32 k, m0 = 0, m1 = 0;
    for (k = 1; k < 64; k++) { u32 w = peek(in, p), e = dec[w >> (32 - TBITS)]; int v;
        if (e) { k += e >> 8 & 255; p += e & 255; v = (int)e >> 16; }
        else { u32 l, c = look(&H[2], w, &l); p += l; if (!(c & 15)) { if (c != 0xF0) break; k += 15; continue; }
            k += c >> 4; c &= 15; e = w << l >> (32 - c); p += c; v = e >> (c - 1) ? (int)e : (int)e - (int)((1u << c) - 1); }
        z[k & 63] = (s16)v; if (k & 32) m1 |= 0x80000000u >> (k & 31); else m0 |= 0x80000000u >> (k & 31); }
    mm[0] = m0; mm[1] = m1; return p; }
static __attribute__((noinline)) void grain_plain(const s16 *g, const s16 *ge, int f, s16 *z, u32 *mm) {
    for (; g < ge; g++) { int e = *g, v = ((e >> 8) * f + 32) >> 6; u32 k = (u32)e & 63, bit, *mp_; if (!v) return;      /* all weaker ones are 0 too */
        mp_ = mm + (k >> 5); bit = 0x80000000u >> (k & 31); if (*mp_ & bit) z[k] = (s16)(z[k] + v); else { z[k] = (s16)v; *mp_ |= bit; } } }
static __attribute__((noinline)) void grain_steps(const s16 *g, const s16 *ge, const s16 *f, s16 *z, u32 *mm) {
    for (; g < ge; g++) { int e = *g, v; u32 k = (u32)e & 63, bit = 0x80000000u >> (k & 31), *mp_ = mm + (k >> 5); v = ((e >> 8) * f[k] + 32) >> 6;
        if (*mp_ & bit) z[k] = (s16)(z[k] + v); else { z[k] = (s16)v; *mp_ |= bit; } } }
static int code_row(struct slot *s, u32 y, u32 prnd) {
    const u32 *in = s->in, line = (y & (PB - 1)) * PB; s16 z[64]; u32 *o = s->out, *lim = s->out + OUTW, ac_ = 0, on_ = 0, p = s->start, x, b, k, pa = 0, pl = 16; int dc = s->dc, odc = 0;
    if (s->dc_known) { u32 l = F.mw - 1, z = 0; for (x = 0; x <= l; x += 16) z = patch(prnd, x, x ? z : 16);   /* what the row above ended with */
        odc = newdc(dc, ((F.tile->e[F.tile->at[(z * PB + ((y - 1) & (PB - 1))) * PB + ((l * 2 + 1) & (PB - 1))]] >> 8) * sm[lv[bright(dc)]][0] + 32) >> 6); }
    for (x = 0; x < F.mw; x++) {
        if (!(x & 15)) pl = pa = patch(s->rnd, x, pl);
        if (o > lim) return E_BIG;
        for (b = 0; b < 2; b++) { const s16 *g, *ge, *f; u32 w, l, c, m, m0, m1, mm[2]; int d, v;
            w = peek(in, p); c = look(&H[0], w, &l) & 15; p += l + c; if (c) { u32 e = w << l >> (32 - c); dc += e >> (c - 1) ? (int)e : (int)e - (int)((1u << c) - 1); }
            p = read_ac(in, p, z, mm);
            k = pa * PB * PB + line + ((x * 2 + b) & (PB - 1)); g = F.tile->e + F.tile->at[k]; ge = F.tile->e + F.tile->at[k + 1]; f = sm[lv[bright(dc)]];
            d = newdc(dc, ((*g++ >> 8) * f[0] + 32) >> 6); v = d - odc; odc = d; w = v ? 32u - (u32)__builtin_clz((u32)(v < 0 ? -v : v)) : 0; c = endc[w]; if (!(c & 255)) return E_DAMAGED;
            PUT((c >> 8) << w | (w ? (u32)(v < 0 ? v - 1 : v) & ((1u << w) - 1) : 0), (c & 255) + w);
            if (F.plain) grain_plain(g, ge, f[0], z, mm); else grain_steps(g, ge, f, z, mm);
            for (m = 0, k = 0, m0 = mm[0], m1 = mm[1]; k < 64; k += 32, m0 = m1) while (m0) { u32 n = (u32)__builtin_clz(m0), run; m0 ^= 0x80000000u >> n; n += k; v = z[n]; if (!v) continue;      /* m: the last place written */
                run = n - m - 1; m = n; while (run > 15) { c = enc[0xF0]; PUT(c >> 8, c & 255); run -= 16; }
                if ((u32)(v + 16) < 32) { c = small[run << 5 | (u32)(v + 16)]; PUT(c >> 5, c & 31); continue; }
                if (v > 1023) v = 1023; if (v < -1023) v = -1023;
                w = 32u - (u32)__builtin_clz((u32)(v < 0 ? -v : v)); c = enc[run << 4 | w];
                PUT((c >> 8) << w | ((u32)(v + (v >> 31)) & ((1u << w) - 1)), (c & 255) + w); }
            if (m != 63) { c = enc[0]; PUT(c >> 8, c & 255); } }
        for (k = s->clen[x]; k > 31; k -= 31, p += 31) PUT(peek(in, p) >> 1, 31);
        if (k) { PUT(peek(in, p) >> (32 - k), k); p += k; }
    }
    s->bits = (u32)(o - s->out) * 32 + on_; *o = ac_; return 0;
}
/* joins a finished row to the file: shifted to where the last one ended, zeros stuffed after every FF */
static void byte_out(u32 b) { *op++ = (u8)b; if ((b & 255) == 0xFF) *op++ = 0; }
static void join_row(const struct slot *s) {
    const u32 *a = s->out; u32 n = s->bits, acc = F.oacc, on_ = F.on, k;       /* on_: 0 to 31 bits waiting, at the top of acc */
    while (n) { u32 w = *a++, t = n < 32 ? n : 32; n -= t;
        if (t == 32) { u32 v = on_ ? acc | w >> on_ : w; acc = on_ ? w << (32 - on_) : 0;
            if (!((~v - 0x01010101u) & v & 0x80808080u)) { op[0] = (u8)(v >> 24); op[1] = (u8)(v >> 16); op[2] = (u8)(v >> 8); op[3] = (u8)v; op += 4; } else for (k = 32; k; k -= 8) byte_out(v >> (k - 8) & 255);
        } else { w &= ~0u << (32 - t); acc |= w >> on_; if (on_ + t >= 32) { for (k = 32; k; k -= 8) byte_out(acc >> (k - 8) & 255); acc = on_ ? w << (32 - on_) : 0; on_ = on_ + t - 32; } else on_ += t; }
        if (op >= go + OUTB) { drain(); if (bad) return; } }
    F.oacc = acc; F.on = on_;
}
static int fast_begin(const char *src, const char *dst, const struct tile *tile, u32 level, u32 seed) { u32 i;
    int r = grain_head(src, dst, tile, level); if (r) return r;
    F.mw = (W + 15) >> 4; F.rows = (Ht + 7) >> 3; if (F.mw > MAXMCU) { shut(); return E_BIG; }
    F.scan_next = F.enc_next = F.out_next = 0; F.scan_busy = F.out_busy = F.err = F.done = 0; F.p = F.avail = F.total = 0; F.dc = F.end = 0; F.acc = F.an = F.oacc = F.on = 0; F.scan_ms = F.enc_ms = F.out_ms = 0;
    F.rnd = first_rnd(seed); F.tile = tile; F.plain = 1; for (i = 0; i < 64; i++) if (q[i] != tile->q[i]) F.plain = 0;
    for (i = 0; i < 256; i++) if ((((i & 15) - 1 < 10) || !i || i == 0xF0) && !H[2].len[i]) { shut(); return E_BIG; }      /* a code we may need is missing: the plain version says when */
    for (i = 0; i < SLOTS; i++) S[i].state = FREE; lk = gen = 0; tables(); return 0;
}
static void fast_work(void) {
    lock();
    while (!F.err && !F.done) { u32 n, t; struct slot *s; int r;
        s = &S[F.out_next % SLOTS]; t = now_ms();
        if (!F.out_busy && F.out_next < F.enc_next && s->state == CODED) { F.out_busy = 1; unlock(); join_row(s); r = bad; lock();
            F.out_ms += now_ms() - t; F.out_busy = 0; s->state = FREE; if (r && !F.err) F.err = r; if (++F.out_next == F.rows) F.done = 1; wakeall(); }
        else if (!F.scan_busy && F.scan_next < F.rows && F.scan_next - F.out_next < SLOTS && (F.scan_next - F.enc_next < 6 || F.scan_next == F.enc_next)) { n = F.scan_next; s = &S[n % SLOTS]; F.scan_busy = 1; unlock();
            if (!(n & (PB - 1))) { F.rnd ^= F.rnd << 13; F.rnd ^= F.rnd >> 17; F.rnd ^= F.rnd << 5; }
            r = scan_row(s, n ? &S[(n - 1) % SLOTS] : 0); lock(); F.scan_ms += now_ms() - t; F.scan_busy = 0; if (r) { if (!F.err) F.err = r; } else { s->state = SCANNED; F.scan_next++; } wakeall(); }
        else if (F.enc_next < F.scan_next) { u32 pr; n = F.enc_next++; s = &S[n % SLOTS]; pr = n ? S[(n - 1) % SLOTS].rnd : 0; unlock(); r = code_row(s, n, pr); lock();
            F.enc_ms += now_ms() - t; if (r) { if (!F.err) F.err = r; } else s->state = CODED; wakeall(); }
        else rest();
    }
    wakeall(); unlock();
}
static int fast_end(void) { u32 k;
    if (F.err) { if (!bad) bad = F.err; k = (u32)bad; shut(); gs.total = now_ms() - t0; return (int)k; }
    for (k = F.on; k >= 8; k -= 8) { byte_out(F.oacc >> 24); F.oacc <<= 8; } if (k) byte_out((F.oacc >> 24 | ((1u << (8 - k)) - 1)) & 255);
    F.wall = now_ms() - t0; return grain_tail();
}
