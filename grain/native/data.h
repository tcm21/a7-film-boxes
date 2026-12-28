/* What the installer, the hook and the grain code share. struct sd sits in spare bytes of libmprdummy.so; the rest in memory the hook asks for. */
#define SD_MAGIC 0x47533741u          /* "A7SG" */
#define NNOTES 14
#include "lookgrain.h"
/* A7 Film Boxes' own data in the menu program, only read here (boxes/native/boxdata.h): which box is on, a magic number, the looks' names */
#define BOX_OFF 0x14a9520u            /* in libObj.so */
#define BOX_MAGIC 0x58423741u
#define BOX_MAGIC_AT 76
#define BOX_LOOKS 88
#define BOX_MASK 8                    /* bit n: box n has a look; the others' place is empty */
#define BOX_LOOK 228
#define BOX_MATRIX 208                 /* in a look: nine 16-bit numbers */
struct grainof { char name[16]; unsigned char level, spare[3]; };
enum { M_OFF, M_ALL, M_LOOKS };       /* no grain; every photo; as the look says */
#define ALL_LEVEL 4
#define INFO 0x6b0                    /* Sony's size of one photo record */
#define SPARE 0x10000u                /* Sony fills the file up to 32 KB from what lies behind the preview */
struct sd {
    u32 magic, version, orig;
    u32 mode, limit;                        /* M_...; most time for one photo in ms */
    u32 log, in, busy, stop;                /* address of struct log; a photo is being worked on; a helper is alive (cleared by the kernel when
                                               the thread is really gone); no more photos */
    u32 calls, missed, fails;               /* photos seen; passed on without a look; helpers that did not start */
    u32 was;                                /* what the menu program's pointer held before */
    u32 eng, bad;                           /* where the grain code is; why it is not used any more */
    u32 code, all, tile, sum[2];            /* the grain: code bytes, memory for the code, bytes of the texture, a checksum of both */
    u32 boxes;                              /* where A7 Film Boxes keeps its data */
    u32 cur;                                /* which of the two places below counts. A new place is written to the other one first, then this number: so
                                               a photo that is being saved meanwhile sees either the old place or the new one, never a mixture */
    struct place { u32 skip; char file[72]; } at[2];   /* the grain file: the app's own package, and where the grain starts in it */
    char selfmem[16], maps[16];
    struct grainof look[NLOOKS];
};
struct note {
    u32 no, t0[2], t1[2], t2[2];            /* hook entered, our part ready, Sony's save routine left */
    u32 tid, policy, prio, cores, sp, from, ret, count, param, info;
    u32 done, polls;                        /* 1 end of the save seen, 2 the next photo came first, 3 not seen within 60 s */
    u32 hdr, hsz, main, msz, sn, ssz;       /* header space, picture, preview: address and size */
    u32 why, err, level, seed;              /* what became of it; the grain code's error */
    u32 own, room, out, sum[2], hat;        /* our memory: address and size; the picture there: size, checksum; where Sony's header starts */
    char look[16]; u32 box, menu, how, at; /* the look the photo was taken with; the box that was on when it was saved; 1 found in the
                                               photo's own data, at that place, 2 not found: taken from the menu */
    u32 ms[6], seen, freekb, filekb, needkb;/* begin, reading, adding, joining, all, copying; cores used; memory before */
    unsigned char head[16], tail[16];
    char map[72];
    unsigned char p[128], i[INFO];
};
enum { W_OFF, W_GRAIN, W_COUNT, W_MAP, W_SHAPE, W_LOAD, W_SUM, W_MEM, W_NOMEM, W_KIND, W_TIME, W_STUCK, W_BAD, W_NOLOOK, W_LOOK0, W_NEWLOOK };
struct log { u32 magic, size, n, seq, buf, bufsz, lo, hi; u32 stack[1024]; char text[4096]; u32 rec[INFO / 4]; struct note e[NNOTES]; };
