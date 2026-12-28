/* a7boxes: puts film looks into Creative Style's Style Boxes 1 to 6 on a Sony ILCE-7, firmware 3.20.
 *
 *   a7boxes status|remove [proc folder]
 *   a7boxes recheck [proc folder]                  status, once the camera has come on fully: it may just have been switched on
 *   a7boxes install a,b,c,d,e,f [proc folder]      the look for boxes 1 to 6: a number in looks.h, 0 for Sony's own
 *   a7boxes raw N file [proc folder]               look N (0 = none) for developing a RAW, until the file exists or a minute is over
 *   a7boxes pair N file [proc folder]              the same for a RAW & JPEG photo: Sony's player takes the RAW meanwhile (RAW-JPEG.md)
 *   a7boxes preview file [proc folder]             the looks the app asks for in the file, on the live picture, until it says stop
 *
 * It changes memory only, never flash. Installing writes a data area, a code area (both must be empty first) and one function
 * address in the running camera program. From then on the hook (hook.S) works by itself. Every known byte is checked before
 * the first write, each write is read back, and a failure puts everything back.
 * After an off/on the picture processor has forgotten the look; the watcher (watch.c) writes it again.
 */
#include "common.h"
#include "boxdata.h"        /* struct data; looks.h: LOOKS[] */
#include "payload.h"        /* HOOK[], WATCH[], UIPC_TAIL[] and their sizes, SIG[][] */

#define CODE_OFF 0x132aec0u /* end of libObj.so's last code page, zero in the file */
#define CODE_END 0x132b000u
#define DATA_OFF 0x14a9520u /* end of its last data page */
#define DATA_END 0x14aa000u
#define SLOT (VT_OFF + 0x3cu)
#define AVCAM 0x83541000u
#define PA_GAMMA (AVCAM + 0x5f09a0u)      /* the camera core's two colour writers */
#define PA_MATRIX (AVCAM + 0x5f0b6cu)
#define ISP 0xf3215000u     /* the picture processor's page: curve at +0x300, matrix at +0x50c */
#define MAGIC 0x58423741u
_Static_assert(DATA_OFF + sizeof(struct data) <= DATA_END, "size");
#define NT NBOX
/* Help texts for things this camera lacks: no program file mentions their numbers, and in all 33 menu languages each has room for
 * at least 28 bytes. The menu shows a box's name through one of them. */
static const u32 IDS[NT] = { 0x1e04e96bu, 0x1e04e96du, 0x1e04f22cu, 0x1e04f63au, 0x1e04f66eu, 0x1e04f686u };
static u8 want[NBOX];                                      /* the look for each box, 0 = Sony's own */

static char lang[24]; static struct data D, live; static u32 code[(HOOK_LEN + 3) / 4], wcode[(WATCH_LEN + 3) / 4], zero[sizeof(struct data) / 4]; static u8 back[4096];
#define ROW_OFF 0x869832u    /* CmnMenuTableUtil::getStringResId; ROWFN[] is its code */
#define ROW_AT 0x8698a0u     /* in it: blx r3 and half of the next instruction, one aligned word */
static u32 rowa, roworig, rowours;
static u32 o, codea, dataa, watcha, orig, ours, texta, textn, uipc, mpr; static int dm = -1; static volatile u32 *isp;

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
static int differ(const void *a, const void *b, u32 n) { const u8 *p = a, *q = b; while (n--) if (*p++ != *q++) return 1; return 0; }
static int same(u32 a, const void *d, u32 n) { return n <= sizeof back && rd(a, back, n) && !differ(back, d, n); }
static int wrv(u32 a, const void *d, u32 n) { return wr(a, d, n) && same(a, d, n); }
static void pause_(int sec) { sc(162, (long)(u32[2]){ sec, 0 }, 0, 0, 0, 0); }
static void nap(u32 ms) { sc(162, (long)(u32[2]){ 0, ms * 1000000 }, 0, 0, 0, 0); }
static u32 branch(u32 from, u32 to) { int d = (int)(to - from - 4); u32 s1 = d < 0, i1 = (d >> 23 & 1) ^ s1 ^ 1, i2 = (d >> 22 & 1) ^ s1 ^ 1; return (0xf000u | s1 << 10 | (d >> 12 & 0x3ff)) | (0x9000u | i1 << 13 | i2 << 11 | (d >> 1 & 0x7ff)) << 16; }   /* b.w */

/* the camera core's memory */
static int cam_open(void)
{
    if (dm >= 0) return 1;
    dm = sc(5, (long)"/dev/mem", 2 | 0x101000 | O_LARGEFILE, 0, 0, 0); if (dm < 0) { s("  cannot open the camera core's memory, error "); dec(-dm); nl(); return 0; }
    register long r0 __asm__("r0") = 0, r1 __asm__("r1") = 0x1000, r2 __asm__("r2") = 3, r3 __asm__("r3") = 1, r4 __asm__("r4") = dm, r5 __asm__("r5") = ISP >> 12, r7 __asm__("r7") = 192;
    __asm__ volatile("svc 0" : "+r"(r0) : "r"(r1), "r"(r2), "r"(r3), "r"(r4), "r"(r5), "r"(r7) : "memory");
    if ((u32)r0 > 0xfffff000u) { s("  cannot reach the picture processor\n"); return 0; }
    isp = (volatile u32 *)r0; return 1;
}
static int cam_rd(u32 a, void *d, u32 n) { return seekfd(dm, a) && rdfd(dm, d, n) == (long)n; }
static int cam_wr(u32 a, u32 v) { u32 x; return seekfd(dm, a) && sc(4, dm, (long)&v, 4, 0, 0) == 4 && cam_rd(a, &x, 4) && x == v; }
/* 0 = Sony's, 1 = frozen, -1 = something else */
static int writer(int i)
{
    u8 b[32]; if (!cam_rd(i ? PA_MATRIX : PA_GAMMA, b, 32)) return -1;
    if (!differ(b, SIG[i], 32)) return 0;
    return b[0] == 0x70 && b[1] == 0x47 && !differ(b + 2, SIG[i] + 2, 30) ? 1 : -1;
}
/* Split toning, tone.S: the camera core's own table, with our steps added by code that stands where a logging function was. */
#define PA_TONE (AVCAM + 0x365be8u)
#define PA_PACK (AVCAM + 0x365ba4u)
#define PA_SEL (AVCAM + 0x365cb0u)
#define PA_CHECK (AVCAM + 0x365c94u)      /* the function PA_SEL is in */
static int cam_same(u32 a, const u8 *d, u32 n) { u8 b[TONE_LEN]; return cam_rd(a, b, n) && !differ(b, d, n); }
static int cam_put(u32 a, u32 v)
{
    u32 x; if (cam_rd(a, &x, 4) && x == v) return 1;
#ifdef FAIL_AT
    if (++nwr == FAIL_AT) return 0;
#endif
    return cam_wr(a, v);
}
static u32 w32(const u8 *p) { return p[0] | p[1] << 8 | p[2] << 16 | (u32)p[3] << 24; }
/* 0 = Sony's program, 1 = ours, -1 = something else. No look's toning may be chosen in Sony's. */
static int toned(void)
{
    u8 b[64]; u32 p, v; if (!cam_rd(PA_PACK, &p, 4) || !cam_rd(PA_SEL, &v, 4) || !cam_rd(PA_PACK, b, 64) || differ(b + 4, PACKFN + 4, 60)) return -1;
    if (!cam_rd(PA_CHECK, b, 48)) return -1;
    memcpy(b + (PA_SEL - PA_CHECK), CHECKFN + (PA_SEL - PA_CHECK), 4); if (differ(b, CHECKFN, 48)) return -1;
    int own = v == w32(CHECKFN + (PA_SEL - PA_CHECK)), sel = own; for (u32 n = 1; n <= NTONE; n++) if (v == SEL(n)) sel = 1;
    if (p == w32(PACKFN) && own && cam_same(PA_TONE, LOGFN, TONE_LEN)) return 0;
    return p == branch(PA_PACK, PA_TONE + OFF_PACK) && sel && cam_same(PA_TONE, TONECODE, TONE_LEN) ? 1 : -1;
}
static int tone_pick(u32 n) { return toned() != 1 || cam_put(PA_SEL, n ? SEL(n) : w32(CHECKFN + (PA_SEL - PA_CHECK))); }
/* The processor may keep old copies of program lines. Reading 2 MB pushes them out; the pause lets the camera run other code. */
static void core_settle(void) { for (u32 i = 0; i < 512; i++) cam_rd(AVCAM + i * sizeof back, back, sizeof back); pause_(1); }
static int tone_in(void)
{
    if (toned() != 0) return toned() == 1;
    for (u32 i = 0; i < TONE_LEN; i += 4) if (!cam_put(PA_TONE + i, w32(TONECODE + i))) return 0;      /* the first word ends the logging function */
    core_settle(); return cam_put(PA_PACK, branch(PA_PACK, PA_TONE + OFF_PACK)) && toned() == 1;
}
/* Sony's program back. The camera is given time to build its table without toning, and to leave our code. */
static int tone_out(void)
{
    if (!toned()) return 1;
    if (!cam_put(PA_SEL, w32(CHECKFN + (PA_SEL - PA_CHECK)))) return 0;
    nap(500); if (!cam_put(PA_PACK, w32(PACKFN))) return 0;
    core_settle(); for (u32 i = TONE_LEN; i; i -= 4) if (!cam_put(PA_TONE + i - 4, w32(LOGFN + i - 4))) return 0;
    return !toned();
}
static int setters(const u32 *v) { int a = cam_wr(v[0], v[1]), b = cam_wr(v[2], v[3]); return a && b; }
/* Only for the preview: more modules are off than when it began, so the camera is going off or coming on. Then the picture processor is not touched. */
static u32 calm = ~0u;
static u32 off(void)
{
    u32 p, w[6], n = 0; if (!rd(MODULES, &p, 4)) return ~0u;
    for (int i = 0; p && i < 99; i++) { if (!rd(p, w, 24)) return ~0u; if (w[5] - 3 < 4) n++; p = w[0]; } return n;
}
static int gone(void) { return calm != ~0u && off() > calm; }
static void tables(const struct look *l) { if (gone()) return; for (int i = 0; i < 96; i++) isp[0xc0 + i] = l->g[i]; for (int i = 0; i < 9; i++) isp[0x143 + i] = (unsigned short)l->m[i]; __asm__ volatile("dsb" : : : "memory"); }
static int shown(const struct look *l) { if (gone()) return 1; for (int i = 0; i < 96; i++) if (isp[0xc0 + i] != l->g[i]) return 0; for (int i = 0; i < 9; i++) if ((isp[0x143 + i] & 0xffff) != (unsigned short)l->m[i]) return 0; return 1; }

/* 0 = Sony's, 1 = ours, -1 = something else or unreadable */
static int slot(void) { int ok; u32 v = rd32(o + SLOT, &ok); return !ok ? -1 : v == orig ? 0 : v == ours ? 1 : -1; }

/* The rear dial's text for box i + 1: 0 = Sony's "Standard", 1 = our name's number, -1 = something else or unreadable */
static u32 diala(int i) { return B[CC].base + DIAL_OFF + 8 + DIAL_LEN * i; }
static int dial(int i)
{
    u8 b[DIAL_LEN]; u32 v; if (!B[CC].base || !rd(diala(i) - 8, b, sizeof b)) return -1;
    memcpy(&v, b + 8, 4); memcpy(b + 8, DIALREC + DIAL_LEN * i + 8, 4); if (differ(b, DIALREC + DIAL_LEN * i, sizeof b)) return -1;
    return v == STD_TEXT ? 0 : v == IDS[i] - 0x1c000000u ? 1 : -1;
}
static int dials(void) { for (int i = 0; i < NBOX; i++) if (dial(i) < 0) return 0; return 1; }

static int row(void) { int ok; u32 v = rd32(rowa, &ok); return !ok ? -1 : v == roworig ? 0 : v == rowours ? 1 : -1; }

/* where the menu's texts, in whatever language is on, and libosal_uipc.so are */
static void mapname(const char *l)
{
    const char *p = l, *q = ""; u32 lo = rhex(&p), hi = *p == '-' ? (p++, rhex(&p)) : lo; for (const char *z = l; *z; z++) if (*z == '/') q = z + 1;
    for (int k = 0; k < 2; k++) { while (*p && *p != ' ') p++; if (*p) p++; }
    if (rhex(&p)) return;
    if (has(q, "string_") == 1 && has(q, ".uxc") && !has(q, "_guide") && !texta) { texta = lo; textn = hi - lo; u32 i = 0; for (q += 7; *q && *q != '.' && i < sizeof lang - 1; ) lang[i++] = *q++; lang[i] = 0; }
    if (eq(q, "libosal_uipc.so") && !uipc) uipc = lo;
    if (eq(q, "libmpr.so") && !mpr) mpr = lo;
}
static void findmore(void)
{
    char fn[64]; path(fn, pid, "maps"); int fd = open_ro(fn); if (fd < 0) return; u32 n = 0; long r; texta = uipc = mpr = 0;
    while ((r = rdfd(fd, mapbuf + n, sizeof mapbuf - 1 - n)) > 0) { n += r; u32 st = 0;
        for (u32 i = 0; i < n; i++) if (mapbuf[i] == '\n') { mapbuf[i] = 0; mapname(mapbuf + st); st = i + 1; }
        if (!st && n == sizeof mapbuf - 1) st = n;
        for (u32 i = st; i < n; i++) mapbuf[i - st] = mapbuf[i];
        n -= st; }
    closefd(fd);
}

/* The place of each box's text: its number must stand there once, with 16 bytes before the next number. */
static int findtexts(void)
{
    u32 at[NT] = { 0 }, w[6]; int cnt[NT] = { 0 }, nt = 0;
    for (int k = 0; k < NT; k++) D.x.t[k].id = IDS[k];        /* also without a place: the watcher compares only this */
    if (!texta || textn > 0x200000 || !rd(texta, w, 4) || w[0] != 0x07637875u) return 0;
    for (u32 a = 0; a < textn; a += sizeof buf) {
        u32 n = textn - a < sizeof buf ? textn - a : sizeof buf; if (!rd(texta + a, buf, n)) return 0;
        for (u32 i = 0; i + 4 <= n; i += 4) { u32 v = buf[i] | buf[i + 1] << 8 | buf[i + 2] << 16 | (u32)buf[i + 3] << 24; if (v >> 16 == 0x1e04) for (int k = 0; k < NT; k++) if (v == IDS[k]) { at[k] = texta + a + i; cnt[k]++; } }
    }
    for (int k = 0; k < NT; k++) {
        if (cnt[k] != 1 || at[k] + 24 > texta + textn || !rd(at[k], w, 24)) continue;
        int room = 1; for (int i = 1; i < 5; i++) if (w[i] >> 16 == 0x1e04) room = 0;
        if (room) { D.x.t[k].at = at[k]; memcpy(D.x.t[k].own, w + 1, 16); nt++; }
    }
    return nt;
}
static void setup(void)
{
    o = B[OBJ].base; codea = o + CODE_OFF; dataa = o + DATA_OFF; orig = o + VT_EXP[15]; findmore(); watcha = uipc + WATCH_OFF; ours = (watcha + OFF_W3C) | 1;
    rowa = o + ROW_AT; memcpy(&roworig, ROWFN + (ROW_AT - ROW_OFF), 4); rowours = branch(rowa, codea + OFF_ROWNAME);
    memcpy(code, HOOK, HOOK_LEN); code[0] = dataa + 88; code[1] = orig; memcpy(wcode, WATCH, WATCH_LEN); wcode[0] = dataa; wcode[1] = (codea + OFF_H3C) | 1;
    memset(&D, 0, sizeof D); D.pageno = ISP >> 12; D.dial = diala(0);
    for (int i = 0; i < 2; i++) { D.sony[2 * i] = D.frozen[2 * i] = i ? PA_MATRIX : PA_GAMMA; memcpy(&D.sony[2 * i + 1], SIG[i], 4); D.frozen[2 * i + 1] = (D.sony[2 * i + 1] & 0xffff0000u) | 0x4770; }
    memcpy(D.devmem, "/dev/mem", 9); memcpy(D.selfmem, "/proc/self/mem", 15); D.magic = MAGIC; D.version = 7; D.l[0] = LOOKS[0];
    for (int i = 0; i < NBOX; i++) if (want[i]) { D.mask |= 2u << i; D.l[i + 1] = LOOKS[want[i]]; if (LOOKS[want[i]].tone) D.x.tone.at = 1; }
    struct tone *t = &D.x.tone; if (!t->at) return;
    t->at = PA_PACK; t->pack = branch(PA_PACK, PA_TONE + OFF_PACK); t->sel_at = PA_SEL; t->sel = w32(CHECKFN + (PA_SEL - PA_CHECK));
}
/* our data as installed? What the hook and the watcher change may differ, and so may Standard's curve, the texts' places and the
 * choice of looks, as long as each is one of ours. */
static int data_ok(void)
{
    if (!rd(dataa, &live, sizeof live) || live.cur >= NLOOK || live.mask & ~0x7eu) return 0;
    D.cur = live.cur; D.mask = live.mask; memcpy(D.l[0].g, live.l[0].g, sizeof D.l[0].g);
    for (int i = 1; i < NLOOK; i++) {
        int k = 1; if (!(live.mask >> i & 1)) { memset(&D.l[i], 0, sizeof D.l[i]); continue; }
        while (k < NALL && differ(&LOOKS[k], &live.l[i], sizeof LOOKS[k])) k++;
        if (k == NALL) return 0;
        D.l[i] = LOOKS[k];
    }
    return !differ(&D, &live, __builtin_offsetof(struct data, x));
}

static int precheck(void)
{
    bad = missing = 0; int ok;
    for (u32 i = 0; i < sizeof CODE / sizeof CODE[0]; i++) if (!same(o + CODE[i].off, CODE[i].exp, CODE[i].len)) { bad++; s("  not as expected: "); s(CODE[i].name); nl(); }
    for (int i = 0; i < VT_N; i++) { u32 v = rd32(o + VT_OFF + 4 * i, &ok); if (!ok || v != o + VT_EXP[i]) { bad++; s("  not as expected: table entry "); dec(i); nl(); } }
    u32 ob_ = rd32(o + INS_GOT_OFF, &ok); if (!ok || rd32(ob_, &ok) != o + VT_OFF || !ok) { bad++; s("  the live menu manager is not there yet: open the camera's MENU once, then try again\n"); }
    freearea("space for code is empty", OBJ, CODE_OFF, CODE_END);
    freearea("space for the looks is empty", OBJ, DATA_OFF, DATA_END);
    if (!uipc || !same(uipc + WATCH_OFF - sizeof UIPC_TAIL, UIPC_TAIL, sizeof UIPC_TAIL)) { bad++; s("  libosal_uipc.so is not as expected\n"); }
    else verdict("space for the watcher is empty", same(watcha, zero, WATCH_END - WATCH_OFF));
    if (!same(IM_OFF, IMCODE, sizeof IMCODE)) { bad++; s("  not as expected: the menu program's module list\n"); }
    if (!same(o + ROW_OFF, ROWFN, sizeof ROWFN)) { bad++; s("  not as expected: the menu's text function\n"); }
    for (int i = 0; i < NBOX; i++) if (dial(i)) { bad++; s("  not as expected: the rear dial's text of box "); dec(i + 1); nl(); }
    if (!cam_open()) return 0;
    int a = writer(0), b = writer(1);
    if (a == 1 || b == 1) { bad++; s("= A Recipe Lab look is on. Store FACTORY (ST) there first, then try again.\n"); }
    if (a < 0 || b < 0) { bad++; s("  the camera core's colour functions are not as expected\n"); }
    if (toned()) { bad++; s("  the camera core's colour table code is not as expected\n"); }
    return !bad && !missing;
}

static int undo(void)
{
    if (slot() && !wrv(o + SLOT, &orig, 4)) return 0;     /* the table still points at our code: leave the code alone */
    if (row() && !wrv(rowa, &roworig, 4)) return 0;
    pause_(2);                                            /* let any call in progress leave our code */
    int f = 0; u32 x_ = dataa + __builtin_offsetof(struct data, x), one = 1, th = 0;
    if (rd(x_ + 8, &th, 4) && th) {                       /* and the watcher end */
        if (!wrv(x_ + 12, &one, 4)) return 0;
        for (int i = 0; th && i < 6; i++) { pause_(1); if (!rd(x_ + 8, &th, 4)) return 0; }
        if (th) return 0;
        pause_(1); }
    if (cam_open() && !tone_out()) return 0;
    /* a look is on: Sony's Standard back, then let the camera set its own colours again */
    if (writer(0) == 1 || writer(1) == 1) { if (!setters(D.sony)) f = 1; if (rd(dataa, &live, sizeof live) && live.magic == MAGIC) tables(&live.l[0]); }
    if (rd(dataa, &live, sizeof live) && live.magic == MAGIC) for (int i = 0; i < NT; i++) { u32 id = 0, at = live.x.t[i].at; if (at && rd(at, &id, 4) && id == IDS[i] && !wrv(at + 4, live.x.t[i].own, 16)) f = 1; }
    for (u32 i = 0, std = STD_TEXT; i < NBOX; i++) if (dial(i) == 1 && !wrv(diala(i), &std, 4)) f = 1;
    if (!wrv(watcha, zero, sizeof wcode)) f = 1;
    if (!wrv(codea, zero, sizeof code)) f = 1;
    if (!wrv(dataa, zero, sizeof D)) f = 1;
    return !f;
}

static int intact(void) { return row() == 1 && dials() && same(codea, code, sizeof code) && same(watcha, wcode, sizeof wcode) && data_ok() && cam_open() && toned() >= 0; }
static int foreign(void)
{
    int old = rd(dataa, &live, sizeof live) && live.magic == MAGIC && live.version != D.version;
    s(old ? "= FAIL  looks of an older version are installed. Take the battery out for a minute, then try again.\n" : "= FAIL  this is not as installed; left alone. Pull the battery to clear it.\n"); return 1;
}
/* live is already what D asks for, names included */
static int wanted(void)
{
    if (live.mask != D.mask || (D.x.tone.at && toned() != 1)) return 0;
    for (int i = 0; i < NBOX; i++) {
        if (!(D.mask >> i & 2)) continue;
        if (differ(&live.l[i + 1], &D.l[i + 1], sizeof D.l[0]) || live.x.t[i].at != D.x.t[i].at || dial(i) != !!D.x.t[i].at) return 0;
        if (D.x.t[i].at && !same(D.x.t[i].at + 4, D.l[i + 1].name, 16)) return 0;
    }
    return 1;
}
static int names(void) { for (int i = 0; i < NBOX; i++) if (D.x.names[i] && !wrv(D.x.t[i].at + 4, D.l[i + 1].name, 16)) return 0; return 1; }
static int dialnames(void) { for (int i = 0; i < NBOX; i++) if (D.x.names[i] && !wrv(diala(i), &D.x.names[i], 4)) return 0; return 1; }
static int install(void)
{
    int a = slot();
    if (a < 0) { s("= FAIL  the menu table is not Sony's; nothing written\n"); return 1; }
    int any = 0; for (int i = 0; i < NBOX; i++) any |= want[i]; if (!any) { s("= FAIL  no box has a look; nothing written\n"); return 1; }
    if (a == 1) {
        if (!intact()) return foreign();
        setup(); findtexts();
        if (wanted()) { s("= OK    already installed\n"); return 0; }
        s("  taking the old choice out first\n");
        if (!undo()) { s("= FAIL  the old looks are not fully removed: pull the battery\n"); return 1; }
        setup();
    }
    if (!precheck()) { s("= FAIL  checks did not pass; nothing written\n"); return 1; }
    int nt = findtexts(); s("  menu language "); s(*lang ? lang : "?"); s(", texts found: "); dec(nt); nl();
    if (nt < NT) s("= Note: not all menu texts found, so some boxes keep Sony's name\n");
    for (int i = 0; i < NBOX; i++) if (D.mask >> i & 2 && D.x.t[i].at) D.x.names[i] = IDS[i] - 0x1c000000u;
    /* the camera's own Standard, if that is what it shows now */
    int st = isp[0xc0] < isp[0xc0 + 95] && isp[0xc0 + 95] == 1023; for (int i = 1; i < 96; i++) if (isp[0xc0 + i] < isp[0xbf + i] || isp[0xc0 + i] > 1023) st = 0;
    for (int i = 0; i < 9; i++) if ((isp[0x143 + i] & 0xffff) != (unsigned short)LOOKS[0].m[i]) st = 0;
    if (st) for (int i = 0; i < 96; i++) D.l[0].g[i] = isp[0xc0 + i];
    s(st ? "  Standard's curve read from the camera\n" : "  Standard's curve: the worked-out one\n"); s("  curve now"); for (int i = 0; i < 96; i += 8) { s(" "); dec(isp[0xc0 + i]); } s(" "); dec(isp[0xc0 + 95]); nl();
    const char *w = "looks";
    if (wrv(dataa, &D, sizeof D) && (w = "code", wrv(codea, code, sizeof code)) && (w = "watcher", wrv(watcha, wcode, sizeof wcode)) && (w = "names", names()) && (w = "name code", wrv(rowa, &rowours, 4)) && (w = "dial names", dialnames()) && (w = "toning", !D.x.tone.at || tone_in()) && (w = "address", wrv(o + SLOT, &ours, 4))) { s("= OK    looks installed\n"); return 0; }
    s("= FAIL  could not write "); s(w); s(undo() ? "; everything put back\n" : "; NOT fully put back: pull the battery\n");
    return 1;
}

/* Which file of a shot Sony's player takes: PICKFN looks at three choices in turn, and its byte 6 says where the first one stands.
 * 0x74 is Sony's (JPEG before RAW), 0x76 the last choice (RAW). 0 = Sony's, 1 = RAW first, -1 = something else or unreadable */
#define PICK_AT 6
static int player(void)
{
    u8 b[sizeof PICKFN]; if (!mpr || !rd(mpr + PICK_OFF, b, sizeof b)) return -1;
    u8 k = b[PICK_AT]; b[PICK_AT] = PICKFN[PICK_AT];
    return differ(b, PICKFN, sizeof b) ? -1 : k == PICKFN[PICK_AT] ? 0 : k == 0x76 ? 1 : -1;
}
static int player_set(int raw) { u8 k = raw ? 0x76 : PICKFN[PICK_AT]; return wrv(mpr + PICK_OFF + PICK_AT, &k, 1) && player() == raw; }
static int player_back(void) { for (int i = 0; i < 5; i++) if (!player() || player_set(0)) return 1; return 0; }

static void uptime(void)
{
    char fn[64]; const char *u = "/uptime"; u32 i = 0; for (const char *q = ROOT; *q; ) fn[i++] = *q++; while (*u) fn[i++] = *u++; fn[i] = 0;
    int fd = open_ro(fn); if (fd >= 0) { char t[64]; long r = rdfd(fd, t, 63); closefd(fd); if (r > 0) { t[r] = 0; s("  uptime "); s(t); } }
}
/* the module list, for the report: number and state of each */
static void modules(void)
{
    int ok; u32 p = rd32(MODULES, &ok); s("  modules off at the last pick: "); dec((int)live.x.base); s("; states now");
    for (int i = 0; ok && p && i < 99; i++) { u32 st = rd32(p + 0x14, &ok), e = ok ? rd32(p + 8, &ok) : 0, id = ok && e ? rd32(e + 12, &ok) & 0xffff : 0; if (!ok) break; s(" "); hx(id, 3); s(":"); dec(st); p = rd32(p, &ok); }
    nl();
}
static int status(void)
{
    int a = slot(); s(a == 1 ? "= Looks: INSTALLED\n" : !a ? "= Looks: not installed\n" : "= Looks: UNEXPECTED menu table\n");
    s("  camera program "); s(pid); nl(); uptime(); int c = cam_open(), x = c ? writer(0) : -1, y = c ? writer(1) : -1;
    s("  colour writers "); dec(x); s(" "); dec(y); s(" (0 = Sony's, 1 = held)\n");
    if (c) { s("  matrix now"); for (int i = 0; i < 9; i++) { s(" "); dec((short)isp[0x143 + i]); } s("\n  curve now"); for (int i = 0; i < 96; i += 8) { s(" "); dec(isp[0xc0 + i]); } nl(); }
    if (c) {
        static const u8 GREY[5][2] = { { 12, 0 }, { 255, 0 }, { 37, 0 }, { 24, 1 }, { 62, 0 } };             /* where the greys are in a built table */
        int k = toned(); u32 v = 0; cam_rd(PA_SEL, &v, 4); s(!k ? a == 1 && rd(dataa, &live, sizeof live) && live.x.tone.at ? "= Toning: gone from the camera core. Choose Install looks again\n" : "  toning code: none\n" : k < 0 ? "= DIFF  toning code: not as expected\n" : "= Toning: ");
        if (k == 1) { v = v >> 16 & 0xff; if (v == 0x30) s("ready, none chosen"); else s(v == 0x81 ? "Kodachrome 64" : v == 0x82 ? "Ektachrome" : "Velvia 50"); nl(); }
        s("  colour table switch "); dec(isp[0x340] & 1); for (u32 m = 0; m < 2; m++) { s(m ? "; photo greys" : "; live view greys"); for (int i = 0; i < 5; i++) { u32 x = 0; cam_rd(0x83e3b764u + 1620 * m + 4 * (GREY[i][0] + 256 * GREY[i][1]), &x, 4); s(" "); dec((int)(x << 17) >> 25); s("/"); dec((int)(x << 25) >> 25); } } nl();
    }
    int k = player(); s(!k ? "  player: as Sony made it\n" : k < 0 ? "  player: not as expected, so no RAW & JPEG photos\n" : "= FAIL  the player still takes the RAW first: take the battery out for a minute\n");
    if (a != 1) return 0;
    verdict("hook code intact", same(codea, code, sizeof code)); verdict("watcher code intact", same(watcha, wcode, sizeof wcode)); verdict("name code intact", row() == 1); verdict("rear dial's names intact", dials()); verdict("look data intact", data_ok());
    freearea("space after the looks still empty", OBJ, DATA_OFF + sizeof D, DATA_END);
    s("= Look on now: "); s(!live.cur || live.cur >= NLOOK ? "none" : live.l[live.cur].name); nl(); s("  watcher "); s(live.x.thread ? "running" : "not started"); s(", rounds "); dec(live.x.ticks); s(", went off "); dec(live.x.wakes); s(", looks put right "); dec(live.x.fixes); if (live.x.fixes) { s(", last curve started at "); dec(live.x.last); } s(", strange "); dec(live.x.odd); nl(); modules();
    if (live.cur && live.cur < NLOOK && c) verdict("the picture processor has this look", x == 1 && y == 1 && shown(&live.l[live.cur]));
    for (int i = 0; i < NBOX; i++) {
        const struct text *t = &live.x.t[i]; s("= Box "); dec(i + 1); s(": "); if (!(live.mask >> i & 2)) { s("Sony's own\n"); continue; }
        s(live.l[i + 1].name); char n[17]; u32 id = 0; n[16] = 0;
        if (!t->at) s(" (name not shown)\n"); else if (rd(t->at, &id, 4) && id == t->id && rd(t->at + 4, n, 16) && !differ(n, live.l[i + 1].name, 16)) s(!live.x.names[i] || live.x.names[i] == STD_TEXT ? " (name off)\n" : dial(i) == 1 ? "\n" : " (not on the rear dial)\n");
        else s(" (the menu language changed: choose Install looks again for the name)\n");
    }
    return 0;
}

static int remove_(void)
{
    int a = slot();
    if (!a) { s("= OK    not installed, nothing to remove\n"); return 0; }
    if (a < 0 || !intact()) return foreign();
    int ok = undo(); s(ok ? "= OK    looks removed\n" : "= FAIL  not fully removed: pull the battery\n"); return !ok;
}

#define EXT(f) (dataa + __builtin_offsetof(struct data, x) + __builtin_offsetof(struct ext, f))
#ifndef RAW_WAIT
#define RAW_WAIT 600         /* tenths of a second */
#endif
/* write a look and see that it stays: a write of the camera's own may still be under way */
static int hold(const struct look *l) { int k = 0; if (!setters(D.frozen)) return 0; for (int i = 0; i < 6 && k < 2; i++) { if (shown(l)) k++; else { tables(l); k = 0; } nap(50); } return k == 2; }
/* the colours a normal style had */
static int own(const u32 *was) { int ok = setters(D.sony); if (gone()) return ok; for (int i = 0; i < 105; i++) isp[i < 96 ? 0xc0 + i : 0x143 + i - 96] = was[i]; __asm__ volatile("dsb" : : : "memory"); return ok; }
/* Puts back what was on, or what was picked in the menu meanwhile: that counts. The menu first counts a pick (seq), then writes the
 * look, and only then notes the box (cur). So a pick is given time to be noted, and all is looked at again afterwards, in case
 * another one came. A normal style notes nothing here, as no look counts as on. 0 = done, 1 = not fully, -1 = memory unreadable */
static int settle(u32 seq, u32 cur, const u32 *was)
{
    int f = 1;
    for (int r = 0; r < 5; r++) {
        u32 q, c, q2, c2; if (!rd(EXT(seq), &q, 4) || !rd(dataa, &c, 4)) return -1;
        if (q == seq) { c = cur; if (cur) { int noted = wr(dataa, &cur, 4); f = !hold(&live.l[cur]) || !noted; } else f = was ? !own(was) : 0; if (!tone_pick(live.l[cur].tone)) f = 1; }
        else {
            for (int i = 0; !c && i < 20; i++) { nap(100); if (!rd(dataa, &c, 4)) return -1; }
            if (c && c < NLOOK) f = !hold(&live.l[c]); else { f = !setters(D.sony); tables(&live.l[0]); }
            if (c < NLOOK && !tone_pick(live.l[c].tone)) f = 1;
            nap(300);
        }
        if (!rd(EXT(seq), &q2, 4) || !rd(dataa, &c2, 4)) return -1;
        if (q2 == q && c2 == c) return f;
    }
    return 1;
}
/* the app sends an order again if the shell drops it: only one of them works */
static int only(const char *file)
{
    char lock[200]; u32 i = 0; while (file[i] && i < sizeof lock - 2) { lock[i] = file[i]; i++; } lock[i] = 'l'; lock[i + 1] = 0; if (!i || file[i]) { s("= FAIL  no file name\n"); return 0; }
    int fd = sc(5, (long)lock, 1 | 0100 | 0200, 0600, 0, 0); if (fd < 0) { s("= FAIL  already started, or no room; nothing changed\n"); return 0; } closefd(fd); return 1;
}
/* tells the watcher that no look is on, and waits until it has seen that: its next round has begun */
static int quiet(void)
{
    u32 none = 0, t0 = 0, v; if (!wrv(dataa, &none, 4)) return 0;
    if (!live.x.thread) return 1;
    if (!rd(EXT(ticks), &t0, 4)) return 0;
    for (int i = 0; i < 40; i++) { nap(100); if (!rd(EXT(ticks), &v, 4)) return 0; if (v != t0) return 1; }
    return 0;
}
/* Sony's player develops a RAW with the curve and matrix that are in the picture processor. So: the watcher is told that no look is
 * on, the wanted look is written, and all is put back when the app has its picture. This runs apart from the app and ends by itself. */
static int raw(u32 n, const char *file, int pair)
{
    u32 i, cur = 0, seq = 0, v = 0, was[105]; int a = slot(), fixes = 0, ok = 1;
    int fd = open_ro(file); if (fd >= 0) { closefd(fd); s("= FAIL  too late, nothing changed\n"); return 1; }
    if (!only(file)) return 1;
    int p = player();                                         /* RAW first already: a run before this one was killed */
    if (p == 1 && !player_back()) { s("= FAIL  the player still takes the RAW first: take the battery out for a minute\n"); return 1; }
    if (p < 0 && pair) { s("= FAIL  the camera's player is not as expected, so RAW & JPEG photos cannot be developed; nothing changed\n"); return 1; }
    if (a < 0 || (a == 1 && !intact())) return foreign();
    if (!cam_open()) { s("= FAIL  nothing changed\n"); return 1; }
    if (a == 1) { cur = live.cur; seq = live.x.seq; }
    int w = writer(0), z = writer(1);
    if (w != z || w != !!cur) { s("= FAIL  the camera's colours are not settled; nothing changed. Wait a few seconds and try again. If it stays so, take the battery out for a minute.\n"); return 1; }
    for (i = 0; i < 105; i++) was[i] = isp[i < 96 ? 0xc0 + i : 0x143 + i - 96];
    if (cur && !quiet()) { ok = 0; goto back; }
    if (n) ok = hold(&LOOKS[n]); else if (cur) { ok = setters(D.sony); tables(&live.l[0]); }
    if (ok) ok = tone_pick(LOOKS[n].tone);
    if (LOOKS[n].tone) s(toned() == 1 ? "  split toning: asked for\n" : "  split toning: not in, as no box has a look with it\n");
    if (ok && pair) ok = player_set(1);
    if (!ok) goto back;
    v = seq; s("= RAW READY  "); s(n ? LOOKS[n].name : "no look"); nl(); flush();
    for (i = 0; i < RAW_WAIT; i++) { fd = open_ro(file); if (fd >= 0) { closefd(fd); break; } nap(100); if (a == 1 && (!rd(EXT(seq), &v, 4) || v != seq)) break; if (n && !shown(&LOOKS[n])) { tables(&LOOKS[n]); fixes++; } }
    if (a == 1 && v != seq) s("  the app did not say it was done: a style was picked in the menu\n");
    else if (i == RAW_WAIT) s("  the app did not say it was done\n");
back:                                                         /* the player first */
    p = !pair || player_back(); if (!p) s("= FAIL  the player still takes the RAW first: take the battery out for a minute\n");
    s("  looks put right meanwhile: "); dec(fixes); nl();
    int f = 0;
    if (a == 1) { f = settle(seq, cur, n ? was : 0); if (f < 0) { s("= FAIL  the camera's memory cannot be read: take the battery out for a minute\n"); return 1; } }
    else if (n) f = !own(was);
    s(f ? "= FAIL  the camera's own colours are not fully put back: pick another style, or take the battery out for a minute\n" : p ? "= OK    the camera is as before\n" : "");
    if (!ok) s("= FAIL  the look could not be put on for the RAW\n");
    return f || !ok || !p;
}

/* The looks on the live picture. The app keeps a line "look count look" in the file: the count goes up every second, so the app is there;
 * look 98 is none yet, 99 the end. Nothing is changed before the first look is asked for and the camera has been steady for a second.
 * If the camera goes off, only ordinary memory is written: the look that was on is given back to the watcher, which puts it on again
 * once the camera is up, or the colour writers are freed, so that the camera loads its own colours. */
#define PV_NONE 98
#define PV_END 99
#define PV_ROUND 50          /* ms */
static int num(const u8 **p) { int v = 0, n = 0; while (**p >= '0' && **p <= '9' && n < 5) { v = v * 10 + *(*p)++ - '0'; n++; } return n ? v : -1; }
static int ask(const char *file, int *count)
{
    u8 b[33]; int fd = open_ro(file); if (fd < 0) return -1;
    long n = rdfd(fd, b, 32); closefd(fd); if (n <= 0) return -1; b[n] = 0;
    const u8 *p = b; int x = num(&p); if (*p++ != ' ') return -1; int c = num(&p); if (c < 0 || *p++ != ' ') return -1;
    int y = num(&p); if (*p != '\n' || x != y || !(x < NALL || x == PV_NONE || x == PV_END)) return -1;
    *count = c; return x;
}
static int preview(const char *file)
{
    static struct look std; u32 cur = 0, seq = 0, v = 0, was[105], last = ~0u; int a = slot(), taken = 0, steady = 0, tries = 0, count = -1, c = 0, still = 0, ask_ = PV_NONE, on_ = -1, fixes = 0, f = 0;
    if (ask(file, &c) < 0) { s("= FAIL  too late, nothing changed\n"); return 1; }
    if (!only(file)) return 1;
    if (a < 0 || (a == 1 && !intact())) return foreign();
    if (!cam_open() || !same(IM_OFF, IMCODE, sizeof IMCODE)) { s("= FAIL  this is not as expected; nothing changed\n"); return 1; }
    s("= PREVIEW READY\n"); flush();
    for (;; nap(PV_ROUND)) {
        int n = ask(file, &c); if (n >= 0) { ask_ = n; if (c != count) { count = c; still = 0; } }
        if (ask_ == PV_END) break;
        if (++still > 5000 / PV_ROUND) { s("  the app does not answer\n"); break; }
        u32 m = off();
        if (!taken) {
            if (a == 1 && (!rd(dataa, &live, sizeof live) || live.cur >= NLOOK)) { s("= FAIL  the looks' memory cannot be read; nothing changed\n"); f = 1; break; }
            steady = m == last && m != ~0u && !(a == 1 && live.cur && m > live.x.base) ? steady + 1 : 0; last = m;
            if (ask_ == PV_NONE || steady < 1000 / PV_ROUND) continue;
            cur = a == 1 ? live.cur : 0; seq = a == 1 ? live.x.seq : 0;
            for (int i = 0; i < 105; i++) was[i] = isp[i < 96 ? 0xc0 + i : 0x143 + i - 96];
            int blank = (was[96] & 0xffff) == 1024 && (was[100] & 0xffff) == 1024 && (was[104] & 0xffff) == 1024 && !(was[97] & 0xffff);      /* as after coming on: the camera has not set its colours yet */
            int w = writer(0), z = writer(1);
            if (w != z || w != !!cur || (!cur && blank)) {
                if (++tries < 5000 / PV_ROUND) continue;
                s("= FAIL  the camera's colours are not settled; nothing changed. If it stays so, take the battery out for a minute.\n"); f = 1; break; }
            std = LOOKS[0]; for (int i = 0; i < 96; i++) std.g[i] = cur ? live.l[0].g[i] : was[i];
            if (!cur) for (int i = 0; i < 9; i++) std.m[i] = was[96 + i];
            calm = m; taken = 1;
            if (cur && !quiet()) { s("= FAIL  the watcher does not answer\n"); f = 1; break; }
            m = off();
        }
        if (m > calm) break;
        if (m < calm) calm = m;
        if (a == 1 && (!rd(EXT(seq), &v, 4) || v != seq)) { s("  a style was picked in the menu\n"); break; }
        const struct look *l = ask_ && ask_ != PV_NONE ? &LOOKS[ask_] : &std;
        if (ask_ != on_) {
            int ok = hold(l); if (!tone_pick(l->tone)) ok = 0;
            if (gone()) break;
            on_ = ask_; s(ok ? "= SHOWS " : "= NOT "); dec(on_); s(l->tone && toned() != 1 ? " without toning\n" : "\n"); flush();
        } else if (writer(0) != 1 || writer(1) != 1 || !shown(l)) { setters(D.frozen); tables(l); fixes++; }
    }
    s("  looks put right meanwhile: "); dec(fixes); nl();
    if (!taken) { s(f ? "" : "= OK    the camera is as before\n"); return f; }
    if (gone()) {
        s("  the camera is going off\n");
        if (a == 1 && (!rd(EXT(seq), &v, 4) || v != seq)) cur = rd(dataa, &v, 4) && v < NLOOK ? v : 0; else if (cur && !wrv(dataa, &cur, 4)) f = 1;
        if (!cur && !setters(D.sony)) f = 1;
        if (!tone_pick(cur ? live.l[cur].tone : 0)) f = 1;
    } else { int k = a == 1 ? settle(seq, cur, was) : !own(was); if (a != 1 && !tone_pick(0)) k = 1; if (k) f = 1; }
    s(f ? "= FAIL  the camera's own colours are not fully put back: pick another style, or take the battery out for a minute\n" : "= OK    the camera is as before\n");
    return f;
}

/* The report reads the picture processor, so nothing is read while modules are still coming on: the list has to stand still for a second, and with
 * a look on no more may be off than when it was picked, as for the watcher. */
static int recheck(void)
{
    u32 last = ~0u, m; int a = slot(), k = 0; if (!same(IM_OFF, IMCODE, sizeof IMCODE)) { s("= FAIL  the menu program's module list is not as expected\n"); return 0; }
    for (int i = 0; i < 200 && k < 20; i++, nap(50)) {
        m = off(); if (m == ~0u || (a == 1 && !rd(dataa, &live, __builtin_offsetof(struct data, x.names)))) { k = 0; continue; }
        k = m == last && !(a == 1 && live.cur && m > live.x.base) ? k + 1 : 0; last = m;
    }
    if (k < 20) s("= FAIL  the camera is still coming on. Choose Check in a moment.\n");
    return k == 20;
}
static int run(int argc, char **argv)
{
    u32 rawlook = 0;
    const char *cmd = argc > 1 ? argv[1] : ""; int rootarg = 2;
    int c = eq(cmd, "status") ? 0 : eq(cmd, "install") ? 1 : eq(cmd, "remove") ? 2 : eq(cmd, "raw") ? 3 : eq(cmd, "pair") ? 4 : eq(cmd, "preview") ? 5 : eq(cmd, "recheck") ? 6 : -1;
    s("a7boxes 7 "); s(cmd); s(", for ILCE-7 firmware 3.20\n"); if (c < 0) { s("= FAIL  usage: a7boxes status|recheck|install a,b,c,d,e,f|remove|raw N file|pair N file|preview file\n"); return 1; }
    if (c == 1) {
        const char *q = argc > 2 ? argv[2] : ""; int n = 0; rootarg = 3;
        while (n < NBOX && *q >= '0' && *q <= '9') { u32 v = 0; while (*q >= '0' && *q <= '9' && v < 100) v = v * 10 + (*q++ - '0'); if (v >= NALL) break; want[n++] = v; if (*q != ',' || n == NBOX) break; q++; }
        if (n != NBOX || *q) { s("= FAIL  the six looks are not given correctly; nothing written\n"); return 1; }
    }
    if (c == 5) rootarg = 3;
    if (c == 3 || c == 4) {
        const char *q = argc > 3 ? argv[2] : ""; rootarg = 4; int d = 0; while (*q >= '0' && *q <= '9' && d < 3) { rawlook = rawlook * 10 + (*q++ - '0'); d++; }
        if (!d || *q || rawlook >= NALL) { s("= FAIL  the look for the RAW is not given correctly; nothing changed\n"); return 1; }
    }
    if (argc > rootarg) ROOT = argv[rootarg];
    if (!find(0)) return 1;
    setup();
    char fn[64]; path(fn, pid, "mem"); mem = c && c != 6 ? sc(5, (long)fn, 2 | O_LARGEFILE, 0, 0, 0) : open_ro(fn);
    if (mem < 0) { s("= FAIL  cannot open memory, error "); dec(-mem); nl(); return 1; }
    if (c == 0 || c == 6) { s("  menu language "); s(*lang ? lang : "?"); nl(); }      /* the app follows it (Lang.java) */
    if (c == 6) return recheck() ? status() : 1;
    int r = c == 0 ? status() : c == 1 ? install() : c == 2 ? remove_() : c == 5 ? preview(argc > 2 ? argv[2] : "") : raw(rawlook, argv[3], c == 4);
    if (c && c != 5) status();
    return r;
}
__attribute__((used)) static void entry(long *sp) { int r = run(sp[0], (char **)(sp + 1)); flush(); sc(248, r, 0, 0, 0, 0); for (;;) ; }
__attribute__((naked, used)) void _start(void) { __asm__("mov r0, sp\n bic sp, sp, #7\n bl entry\n"); }
