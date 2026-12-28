/* a7grain: installs, reads and removes the hook that adds film grain when an ILCE-7 (firmware 3.20) hands a photo to the card.
 *
 *   a7grain status|install|remove|grain|plain|looks [proc folder [grain file [where the grain starts in it]]]
 *
 * It changes only the memory of the running camera program, through /proc/<pid>/mem: spare bytes in two libraries (both must be
 * empty first) and one pointer. Everything known is checked before the first write, each write is read back, and a failure
 * puts everything back. Nothing is written to flash. "grain" switches grain on for all new JPEGs, "looks" gives each JPEG the grain of its look in
 * A7 Film Boxes, "plain" switches it off. */
#include "common.h"
#include "data.h"
#include "payload.h"        /* HOOK[], HOOK_LEN, OFF_IN */
#include "engine_info.h"    /* E_CODE, E_ALL, E_TILE, E_SUM: the grain file */
#include "expect_note.h"    /* Sony's code that this relies on */

#define CODE_OFF 0x1e300u   /* end of libptp.so's code page, zero in the file */
#define CODE_END 0x1f000u
#define DATA_OFF 0x9650u    /* end of libmprdummy.so's data page */
#define DATA_END 0xa000u
_Static_assert(HOOK_LEN <= CODE_END - CODE_OFF && DATA_OFF + sizeof(struct sd) <= DATA_END, "size");

static u8 code[(HOOK_LEN + 3) & ~3u] __attribute__((aligned(4))), zero[4096], back[4096];
static const char *FILE_; static u32 SKIP; static u32 o, m, codea, dataa, slota, lazy, orig, ours;
static struct sd D;
#ifdef FAIL_AT               /* test builds only: the n-th write fails half way */
static int nwr;
#endif
static int wr(u32 a, const void *d, u32 n)
{
#ifdef FAIL_AT
    if (++nwr == FAIL_AT) { seekfd(mem, a); sc(4, mem, (long)d, n / 2, 0, 0); return 0; }
#endif
    if (!seekfd(mem, a)) return 0;
    const u8 *p = d; while (n) { long r = sc(4, mem, (long)p, n, 0, 0); if (r <= 0) { s("  write error "); dec((int)-r); nl(); return 0; } p += r; n -= r; } return 1;
}
static int same(u32 a, const void *d, u32 n) { if (n > sizeof back || !rd(a, back, n)) return 0; const u8 *p = d; for (u32 i = 0; i < n; i++) if (back[i] != p[i]) return 0; return 1; }
static int wrv(u32 a, const void *d, u32 n) { return wr(a, d, n) && same(a, d, n); }
static u32 slot(void) { int ok; u32 v = rd32(slota, &ok); return ok ? v : 0; }
static void nap(u32 sec) { sc(162, (long)(u32[2]){ sec, 0 }, 0, 0, 0, 0); }

static int setup(void)
{
    o = B[OBJ].base; m = B[MPR].base; if (!m || !B[PTP].base || !B[MPD].base) { s("= FAIL  a library this needs is not loaded\n"); return 0; }
    codea = B[PTP].base + CODE_OFF; dataa = B[MPD].base + DATA_OFF; slota = o + SLOT_OFF; lazy = o + LAZY_OFF; orig = m + WRITE_OFF; ours = (codea + OFF_IN) | 1;
    memcpy(code, HOOK, HOOK_LEN); u32 *c = (u32 *)(void *)code; c[0] = dataa; c[1] = orig;
    return 1;
}
static int installed(void) { return slot() == ours && same(codea, code, sizeof code) && rd(dataa, &D, sizeof D) && D.magic == SD_MAGIC; }

static int precheck(void)
{
    bad = missing = 0;
    for (u32 i = 0; i < sizeof NCODE / sizeof NCODE[0]; i++) if (!same((NCODE[i].lib ? m : o) + NCODE[i].off, NCODE[i].exp, NCODE[i].len)) { bad++; s("  not as expected: "); s(NCODE[i].name); nl(); }
    freearea("space for code is empty", PTP, CODE_OFF, CODE_END);
    freearea("space for data is empty", MPD, DATA_OFF, DATA_END);
    return !bad && !missing;
}
/* the pointer first, then wait until no helper runs and any call has left our code, then clear. */
static int undo(u32 was)
{
    if (slot() != was && !wrv(slota, &was, 4)) return 0;
    u32 one = 1, t = 0, w = 0; int ok, quiet = 0;
    if (same(codea, code, sizeof code) && rd(dataa, &D, sizeof D) && D.magic == SD_MAGIC) {
        if (!wrv(dataa + __builtin_offsetof(struct sd, stop), &one, 4)) return 0;
        for (int i = 0; i < 25 && quiet < 2; i++) { t = rd32(dataa + __builtin_offsetof(struct sd, busy), &ok); if (!ok) return 0; w = rd32(dataa + __builtin_offsetof(struct sd, in), &ok); if (!ok) return 0; quiet = t || w ? 0 : quiet + 1; nap(1); }
        if (quiet < 2) return 0;
    }
    return wrv(codea, zero, sizeof code) & wrv(dataa, zero, sizeof D);
}
static void fill(struct place *p) { u32 n = 0; memset(p, 0, sizeof *p); p->skip = SKIP; while (FILE_[n] && n < sizeof p->file - 1) { p->file[n] = FILE_[n]; n++; } }
/* the file is where the hook will look for it. Installing an app again gives its package another name */
static int moved(void) { static struct place p; fill(&p); const u8 *a = (const u8 *)&p, *b = (const u8 *)&D.at[D.cur & 1]; for (u32 i = 0; i < sizeof p; i++) if (a[i] != b[i]) return 1; return 0; }
static int renew(void)
{
    static struct place p; u32 n = !(D.cur & 1); if (!moved()) return 1; fill(&p);
    if (!wrv(dataa + __builtin_offsetof(struct sd, at) + n * sizeof p, &p, sizeof p) || !wrv(dataa + __builtin_offsetof(struct sd, cur), &n, 4)) return 0;
    s("= OK    new place of the grain file noted\n"); return 1;
}
static int foreign(void) { u32 w; return !installed() && rd(dataa, &w, 4) && w == SD_MAGIC; }      /* another version's */
static int install(void)
{
    u32 v = slot(); if (installed()) { s("= OK    already installed\n"); return 0; }
    if (foreign()) { s("= FAIL  the grain in the camera is from another version, or damaged: take the battery out for a minute; nothing written\n"); return 1; }
    if (v != lazy && v != orig) { s("= FAIL  the pointer is not Sony's: "); h(v); s("; nothing written\n"); return 1; }
    if (!precheck()) { s("= FAIL  checks did not pass; nothing written\n"); return 1; }
    memset(&D, 0, sizeof D); D.magic = SD_MAGIC; D.version = 5; D.boxes = o + BOX_OFF; { static const struct grainof G[NLOOKS] = LOOKGRAIN; memcpy(D.look, G, sizeof G); } fill(&D.at[0]); D.limit = 7000; D.code = E_CODE; D.all = E_ALL; D.tile = E_TILE; { static const u32 S[2] = E_SUM; memcpy(D.sum, S, sizeof S); } D.orig = orig; D.was = v;
    memcpy(D.selfmem, "/proc/self/mem", 15); memcpy(D.maps, "/proc/self/maps", 16);
    const char *w = "data";
    if (wrv(dataa, &D, sizeof D) && (w = "code", wrv(codea, code, sizeof code)) && (w = "pointer", wrv(slota, &ours, 4))) { s("= OK    hook installed\n"); return 0; }
    s("= FAIL  could not write "); s(w); s(undo(v) || (slot() == v && wrv(codea, zero, sizeof code) && wrv(dataa, zero, sizeof D)) ? "; everything put back\n" : "; NOT fully put back: pull the battery\n");
    return 1;
}

static void when(const u32 *t) { dec(t[0]); s("."); u32 ns = t[1]; static const u32 P[3] = { 100000000, 10000000, 1000000 }; for (int i = 0; i < 3; i++) { int d = 0; while (ns >= P[i]) { ns -= P[i]; d++; } dec(d); } }
static int since(const u32 *a, const u32 *b) { int n = (int)(b[1] - a[1]), k = 0; int neg = n < 0; if (neg) n = -n; while (n >= 1000000) { n -= 1000000; k++; } return (int)(b[0] - a[0]) * 1000 + (neg ? -k : k); }
static void hexes(const u8 *b, int n) { for (int i = 0; i < n; i++) { hx(b[i], 2); s(" "); } }
static void rows(const char *t, const u8 *b, u32 n) { s(t); nl(); for (u32 i = 0; i < n; i += 32) { u32 x = 0; for (u32 k = 0; k < 32 && i + k < n; k++) x |= b[i + k]; if (x) dump(i, b + i, n - i < 32 ? n - i : 32); } }
/* dump() starts a new line at multiples of 32 of its own count, so each row above is one line */

static void show(void)
{
    s("= Photos seen: "); dec((int)D.calls); s(", passed on without a look: "); dec((int)D.missed); s(", helper problems: "); dec((int)D.fails); nl();
    if (D.mode == M_ALL) s("= Grain: ALWAYS, fine, level 4\n"); else if (D.mode == M_LOOKS) s("= Grain: WITH THE LOOKS\n"); else s("= Grain: off\n");
    { u32 w[22]; char n[16]; if (rd(D.boxes, w, sizeof w) && w[BOX_MAGIC_AT / 4] == BOX_MAGIC) {
        if (w[0] - 1 >= 6 || !rd(D.boxes + BOX_LOOKS + BOX_LOOK * w[0], n, 16)) s("= Look on now: none\n");
        else { n[15] = 0; s("= Look on now: "); s(n); const struct grainof *g = 0; for (int i = 0; i < NLOOKS; i++) if (eq(n, D.look[i].name)) g = &D.look[i];
            if (!g) s(", not known here: no grain"); else if (!g->level) s(", has no grain"); else { s(", grain level "); dec(g->level); } nl(); } }
      else s("= Film Boxes looks: not installed\n"); }
    if (D.bad) s("= Grain is no longer used until you remove and install the hook again\n");
    s("  grain code at "); h(D.eng); s(", file "); s(D.at[D.cur & 1].file); s(" from "); dec((int)D.at[D.cur & 1].skip); nl(); if (moved()) s("= Note: the grain file has moved, install again\n");
    static struct log L; if (!D.log) { s("  no photo noted yet\n"); return; }
    if (!rd(D.log, &L, 16) || L.magic != SD_MAGIC || L.size != sizeof L || !rd(D.log, &L, sizeof L)) { s("= DIFF  the notes cannot be read\n"); return; }
    static const char *const WHY[] = { "no grain (off)", "GRAIN", "NO GRAIN: not a single JPEG", "NO GRAIN: photo not readable as one piece", "NO GRAIN: unexpected layout", "NO GRAIN: grain file missing", "NO GRAIN: grain file damaged",
        "NO GRAIN: too little memory free", "NO GRAIN: no memory", "NO GRAIN: photo of another kind", "NO GRAIN: took too long", "NO GRAIN: grain got stuck", "NO GRAIN: grain got stuck earlier", "no grain (no look on)", "no grain (this look has none)", "no grain (look not known)" };
    u32 first = L.n > NNOTES ? L.n - NNOTES : 0, prev[2] = { 0, 0 };
    for (u32 k = first; k < L.n; k++) {
        const struct note *e = 0; for (int i = 0; i < NNOTES; i++) if (L.e[i].no == k + 1) e = &L.e[i];
        if (!e) continue;
        s("= Photo "); dec(e->no); s(": "); s(WHY[e->why < 16 ? e->why : 12]); if (e->box) { s(", "); s(e->look); } if (e->why == W_GRAIN) { s(", level "); dec(e->level); } if (e->err) { s(", code "); dec(e->err); }
        s(", "); dec((int)e->msz); if (e->out) { s(" to "); dec((int)e->out); } s(" bytes");
        if (e->ms[4]) { s(", grain "); dec((int)e->ms[4]); s(" ms"); }
        if (e->done == 1 || e->done == 2) { s(e->done == 1 ? ", all " : ", all less than "); dec(since(e->t0, e->t2)); s(" ms"); } else s(e->done ? ", end not seen" : ", still saving"); nl();
        s("  at "); when(e->t0); s(" s"); if (prev[0]) { s(", "); dec(since(prev, e->t0)); s(" ms after the one before"); } prev[0] = e->t0[0]; prev[1] = e->t0[1];
        s("; our part took "); dec(since(e->t0, e->t1)); s(" ms; end "); dec(e->done); s(", rounds "); dec(e->polls); nl();
        s("  memory before: free "); dec((int)e->freekb); s(" kB, file cache "); dec((int)e->filekb); s(" kB, wanted "); dec((int)e->needkb); s(" kB\n");
        s("  times: begin "); dec((int)e->ms[0]); s(", reading "); dec((int)e->ms[1]); s(", adding "); dec((int)e->ms[2]); s(", joining "); dec((int)e->ms[3]); s(", preview "); dec((int)e->ms[5]); s(" ms; cores used "); h(e->seen); s("; level "); dec(e->level); s(", seed "); h(e->seed); nl();
        s("  thread "); dec(e->tid); s(", policy "); dec(e->policy); s(", priority "); dec(e->prio); s(", cores "); h(e->cores); s(", stack "); h(e->sp); s(", from "); h(e->from); s(", back to "); h(e->ret); s(" libObj+"); h(e->ret - o); s(", count "); dec(e->count); nl();
        s("  header space "); h(e->hdr); s("+"); dec((int)e->hsz); s(", picture "); h(e->main); s("+"); dec((int)e->msz); s(", preview "); h(e->sn); s("+"); dec((int)e->ssz); nl();
        s("  mapping: "); s(e->map); nl(); s("  picture begins "); hexes(e->head, 16); s(" ends "); hexes(e->tail, 16); nl();
        s("  look: box "); dec(e->box); s(e->how == 1 ? ", from the photo, at " : e->how == 2 ? ", NOT in the photo, from the menu, " : ", not looked for, "); dec(e->at); s("; box in the menu when saved: "); dec(e->menu); nl();
        if (e->own) { s("  our memory "); h(e->own); s("+"); dec((int)e->room); s(", checksum "); hx(e->sum[0], 8); hx(e->sum[1], 8); s(", Sony's header there: "); dec((int)(e->hsz - e->hat)); s(" bytes\n"); }
        rows("  Sony's parameters:", e->p, sizeof e->p); rows("  Sony's record:", e->i, sizeof e->i);
    }
}
static int status(void)
{
    int in = installed(); u32 v = slot();
    s(in ? "= Hook: INSTALLED\n" : foreign() ? "= Hook: ANOTHER VERSION\n" : v == lazy || v == orig ? "= Hook: not installed\n" : "= Hook: UNEXPECTED pointer\n");
    s("  camera program "); s(pid); s(", pointer "); h(v); s(v == lazy ? " (Sony's, not used yet)" : v == orig ? " (Sony's)" : v == ours ? " (ours)" : ""); nl();
    if (in) { freearea("space after the code still empty", PTP, CODE_OFF + sizeof code, CODE_END); freearea("space after the data still empty", MPD, DATA_OFF + sizeof D, DATA_END); show(); }
    return 0;
}
static int remove_(void)
{
    u32 v = slot(); if (v == lazy || v == orig) { s("= OK    not installed, nothing to remove\n"); return 0; }
    if (!installed()) { s("= FAIL  this is not our hook as installed; left alone. Pull the battery to clear it.\n"); return 1; }
    show(); if (D.was != lazy && D.was != orig) D.was = orig;
    int ok = undo(D.was); s(ok ? "= OK    hook removed\n" : "= FAIL  not fully removed: pull the battery\n"); return !ok;
}
static int goodfile(void)                       /* the grain in the package is the one this program was built with */
{
    static const u32 S[2] = E_SUM; static u32 w[4096]; u32 left = E_CODE + E_TILE, a = 0, b = 0; int fd = open_ro(FILE_), ok = fd >= 0; if (ok) sc(19, fd, SKIP, 0, 0, 0);
    while (ok && left) { u32 k = 0, max = left < sizeof w ? left : sizeof w; long r; while (k < max && (r = sc(3, fd, (long)w + k, max - k, 0, 0)) > 0) k += r; if (k < max) { ok = 0; break; } for (u32 i = 0; i < k / 4; i++) { a += w[i]; b += a; } left -= k; }
    if (a != S[0] || b != S[1]) ok = 0;
    if (fd >= 0) sc(6, fd, 0, 0, 0, 0);
    return ok;
}
static int mode(u32 v)
{
    if (v && !goodfile()) { s("= FAIL  the grain file is missing or damaged; nothing changed\n"); return 1; }
    if (!installed()) { if (!v) { s("= OK    not installed, no grain\n"); return 0; } if (install() || !installed()) return 1; }
    if (v && !renew()) { s("= FAIL  could not note the place of the grain file\n"); return 1; }
    int ok = wrv(dataa + __builtin_offsetof(struct sd, mode), &v, 4); s(ok ? "= OK    set\n" : "= FAIL  could not set it\n"); return !ok;
}
static int run(int argc, char **argv)
{
    static const char *const C[] = { "status", "install", "remove", "grain", "plain", "looks" };
    const char *cmd = argc > 1 ? argv[1] : ""; if (argc > 2) ROOT = argv[2];
    if (argc > 4) for (const char *p = argv[4]; *p >= '0' && *p <= '9'; p++) SKIP = SKIP * 10 + (u32)(*p - '0');
    static char near[72]; { const char *p = argc > 3 ? argv[3] : argv[0]; u32 n = 0, cut = 0; for (; p[n] && n < 60; n++) { near[n] = p[n]; if (p[n] == '/') cut = n + 1; } if (argc <= 3) memcpy(near + cut, "grain.bin", 10); FILE_ = near; if (cut > 60 - 10 && argc <= 3) { s("= FAIL  folder name too long\n"); return 1; } }
    int c = -1; for (int i = 0; i < 6; i++) if (eq(cmd, C[i])) c = i;
    s("a7grain 1 "); s(cmd); s(", for ILCE-7 firmware 3.20\n"); if (c < 0) { s("= FAIL  usage: a7grain status|install|remove|grain|plain|looks\n"); return 1; }
    if (!find(0) || !setup()) return 1;
    char fn[64]; path(fn, pid, "mem"); mem = c ? sc(5, (long)fn, 2 | O_LARGEFILE, 0, 0, 0) : open_ro(fn);
    if (mem < 0) { s("= FAIL  cannot open memory, error "); dec(-mem); nl(); return 1; }
    int r = c == 0 ? status() : c == 1 ? install() : c == 2 ? remove_() : mode(c == 3 ? M_ALL : c == 5 ? M_LOOKS : M_OFF);
    if (c) status();
    return r;
}
__attribute__((used)) static void entry(long *sp) { int r = run(sp[0], (char **)(sp + 1)); flush(); sc(248, r, 0, 0, 0, 0); for (;;) ; }
__attribute__((naked, used)) void _start(void) { __asm__("mov r0, sp\n bic sp, sp, #7\n bl entry\n"); }
