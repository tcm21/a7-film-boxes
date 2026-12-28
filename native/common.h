/* Shared by a7probe and a7hook: system calls, output, finding im.elf, reading its memory. Nothing here writes
 * anywhere but standard output. */
#include "expect.h"
typedef unsigned u32; typedef unsigned char u8; typedef unsigned long long u64;

static long sc(long n, long a, long b, long c, long d, long e)
{
    register long r0 __asm__("r0") = a, r1 __asm__("r1") = b, r2 __asm__("r2") = c, r3 __asm__("r3") = d,
                  r4 __asm__("r4") = e, r7 __asm__("r7") = n;
    __asm__ volatile("svc 0" : "+r"(r0) : "r"(r1), "r"(r2), "r"(r3), "r"(r4), "r"(r7) : "memory");
    return r0;
}
#define O_RDONLY 0
#define O_LARGEFILE 0400000
static int  open_ro(const char *p) { return sc(5, (long)p, O_RDONLY | O_LARGEFILE, 0, 0, 0); }
static long rdfd(int fd, void *b, u32 n) { return sc(3, fd, (long)b, n, 0, 0); }
static void closefd(int fd) { sc(6, fd, 0, 0, 0, 0); }
static int  seekfd(int fd, u32 a) { u64 r = 0; return sc(140, fd, 0, a, (long)&r, 0) == 0 && (u32)r == a; } /* _llseek, SET */

void *memset(void *d, int c, u32 n) { u8 *p = d; while (n--) { *p++ = c; __asm__ volatile("" : : : "memory"); } return d; }
void *memcpy(void *d, const void *s, u32 n) { u8 *p = d; const u8 *q = s; while (n--) { *p++ = *q++; __asm__ volatile("" : : : "memory"); } return d; }
static u32 len(const char *s) { u32 n = 0; while (s[n]) n++; return n; }
static int eq(const char *a, const char *b) { while (*a && *a == *b) a++, b++; return *a == *b; }
static int has(const char *h, const char *n) { u32 k = len(n); for (; *h; h++) { u32 i = 0; while (i < k && h[i] == n[i]) i++; if (i == k) return 1; } return 0; }

/* output: buffered, standard output only */
static char ob[4096]; static u32 on;
static void flush(void) { u32 i = 0; while (i < on) { long r = sc(4, 1, (long)(ob + i), on - i, 0, 0); if (r <= 0) break; i += r; } on = 0; }
static void s(const char *p) { while (*p) { if (on == sizeof ob) flush(); ob[on++] = *p++; } }
static void hx(u32 v, int digits) { char b[9]; b[digits] = 0; for (int i = digits - 1; i >= 0; i--) { b[i] = "0123456789abcdef"[v & 15]; v >>= 4; } s(b); }
static void h(u32 v) { s("0x"); hx(v, 8); }
static void dec(int v) { char b[12]; int n = 0; u32 u = v < 0 ? (s("-"), (u32)-v) : (u32)v; static const u32 T[10] = {1000000000,100000000,10000000,1000000,100000,10000,1000,100,10,1};
    for (int i = 0; i < 10; i++) { int d = 0; while (u >= T[i]) { u -= T[i]; d++; } if (d || n || i == 9) b[n++] = '0' + d; } b[n] = 0; s(b); }
static void nl(void) { s("\n"); }
static void dump(u32 off, const u8 *b, u32 n) { for (u32 i = 0; i < n; i++) { if (!(i & 31)) { s("  "); hx(off + i, 8); s(": "); } hx(b[i], 2); if ((i & 31) == 31 || i + 1 == n) nl(); } }

static int bad, missing;
static void verdict(const char *what, int ok) { s(ok == 1 ? "= OK    " : ok == 0 ? "= DIFF  " : "= UNREAD "); s(what); nl(); if (ok == 0) bad++; if (ok < 0) missing++; }

static const char *ROOT = "/proc";
static void path(char *o, const char *pid, const char *f) { const char *p[5] = { ROOT, "/", pid, "/", f }; for (int i = 0; i < 5; i++) for (const char *q = p[i]; *q; ) *o++ = *q++; *o = 0; }

static const char *const NAME[] = { "libObj.so", "libptp.so", "libmprdummy.so", "CautionConfig.so", "viewUnified2.so", "viewUnified4.so",
                             "cmn_view_processDataMgr.so", "wrapperCreativeStyle.so", "cmnFnWrapper.so" };
enum { OBJ, PTP, MPD, CC, VU2, VU4, PDM, WCS, FNW, NL };
static struct { u32 base, rx_end, rw_lo, rw_hi; } B[NL];
#define MAXSCAN 24
static struct { u32 lo, hi; } SCAN[MAXSCAN]; static int nscan;

static char mapbuf[8192];
static int hexd(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; }
static u32 rhex(const char **p) { u32 v = 0; while (hexd(**p) >= 0) v = v << 4 | hexd(*(*p)++); return v; }
static void mapline(const char *l, int show)
{
    const char *p = l; u32 lo = rhex(&p); if (*p++ != '-') return; u32 hi = rhex(&p); if (*p++ != ' ') return;
    const char *perm = p; if (len(p) < 6) return; p += 5; u32 off = rhex(&p);
    const char *nm = ""; for (const char *q = p; *q; q++) if (*q == '/') nm = q + 1;
    int hit = -1; for (int i = 0; i < NL; i++) if (eq(nm, NAME[i])) hit = i;
    if (hit >= 0) {
        if (!off && !B[hit].base) { B[hit].base = lo; B[hit].rx_end = hi; }
        if (perm[1] == 'w' && !B[hit].rw_lo) { B[hit].rw_lo = lo; B[hit].rw_hi = hi; }
    }
    /* places a live object can be: the heap and the writable data of the menu libraries */
    static u32 libend;                       /* a library's zero-filled data follows it as an unnamed line */
    int tail = !*nm && !has(l, "[") && lo == libend;
    if (perm[0] == 'r' && perm[1] == 'w' && perm[3] == 'p' && (hit >= 0 || tail || has(l, "[heap]")) && nscan < MAXSCAN) { SCAN[nscan].lo = lo; SCAN[nscan++].hi = hi; }
    libend = hit >= 0 ? hi : 0;
    if (show && (*nm || has(l, "["))) { s("  "); s(l); nl(); }
}
static int maps(const char *pid, int show)
{
    char fn[64]; path(fn, pid, "maps"); int fd = open_ro(fn); if (fd < 0) return 0;
    memset(B, 0, sizeof B); nscan = 0;
    u32 n = 0; long r;
    while ((r = rdfd(fd, mapbuf + n, sizeof mapbuf - 1 - n)) > 0) {
        n += r; u32 st = 0;
        for (u32 i = 0; i < n; i++) if (mapbuf[i] == '\n') { mapbuf[i] = 0; mapline(mapbuf + st, show); st = i + 1; }
        if (!st && n == sizeof mapbuf - 1) st = n;                 /* absurdly long line: drop it */
        for (u32 i = st; i < n; i++) mapbuf[i - st] = mapbuf[i];
        n -= st;
    }
    closefd(fd); return B[OBJ].base != 0;
}

static int mem = -1;
static u8 buf[4096];
static int failed;
static int fail(u32 a, long e) { if (!failed++) { s("  first failed read at "); h(a); s(", error "); dec((int)-e); nl(); } return 0; }
static int rd(u32 a, void *d, u32 n) { if (!seekfd(mem, a)) return fail(a, -29); u8 *p = d; while (n) { long r = rdfd(mem, p, n); if (r <= 0) return fail(a, r); p += r; a += r; n -= r; } return 1; }
static u32 rd32(u32 a, int *ok) { u32 v = 0; *ok = rd(a, &v, 4); return v; }

static int crc(u32 a, u32 n, u32 *out)
{
    u32 c = ~0u;
    while (n) { u32 k = n < sizeof buf ? n : sizeof buf; if (!rd(a, buf, k)) return 0;
        for (u32 i = 0; i < k; i++) { c ^= buf[i]; for (int b = 0; b < 8; b++) c = c >> 1 ^ (c & 1 ? 0xedb88320u : 0); } a += k; n -= k; }
    *out = ~c; return 1;
}
__attribute__((unused)) static void crccheck(const char *t, u32 base, u32 n, u32 want) { u32 v = 0; int ok = base && crc(base, n, &v); verdict(t, ok ? v == want : -1); if (ok && v != want) { s("  crc "); h(v); s(" expected "); h(want); nl(); } }
static void freearea(const char *t, int lib, u32 a, u32 e)
{
    u32 n = e - a; int st = -1;
    if (B[lib].base && n <= sizeof buf && rd(B[lib].base + a, buf, n)) { st = 1; for (u32 i = 0; i < n; i++) if (buf[i]) st = 0; }
    verdict(t, st); if (st == 0) dump(a, buf, n);
}

static char pid[16];
/* Find the camera program and fill B[]. show: also print the process list and its memory map. */
static int find(int show)
{
    /* find the camera program: a process that has libObj.so, im.elf if there are several */
    static char de[2048], cl[128]; char fn[64]; int found = 0;
    int d = open_ro(ROOT); if (d < 0) { s("= FAIL  cannot open /proc\n"); return 0; }
    long r;
    while ((r = sc(217, d, (long)de, sizeof de, 0, 0)) > 0)        /* getdents64 */
        for (long i = 0; i < r; ) {
            char *nm = de + i + 19; i += *(unsigned short *)(de + i + 16);
            if (*nm < '1' || *nm > '9' || len(nm) > 8) continue;
            path(fn, nm, "cmdline"); int c = open_ro(fn); if (c < 0) continue;
            long k = rdfd(c, cl, sizeof cl - 1); closefd(c); if (k <= 0) continue; cl[k] = 0;   /* kernel threads have none */
            int ok = maps(nm, 0), im = has(cl, "im.elf");
            if (show) { s("process "); s(nm); s(" "); s(cl); if (ok) s(" (has libObj)"); nl(); }
            if (ok && (!found || (found == 1 && im))) { memcpy(pid, nm, len(nm) + 1); found = 1 + im; }
        }
    closefd(d);
    if (!found) { s("= FAIL  no process has libObj.so loaded\n"); return 0; }
    if (!show) return maps(pid, 0);
    s("\nmaps of "); s(pid); nl(); maps(pid, 1); nl();
    for (int i = 0; i < NL; i++) { s(NAME[i]); if (B[i].base) { s(" base "); h(B[i].base); s(" end "); h(B[i].rx_end); s(" rw "); h(B[i].rw_lo); s("-"); h(B[i].rw_hi); } else s(" not loaded"); nl(); }
    nl();
    return 1;
}
