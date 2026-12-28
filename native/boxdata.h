/* The data area, shared by the installer, hook.S (by offsets from l[0]) and watch.c. */
#include "looks.h"
#define NBOX 6
#define NLOOK (NBOX + 1)                      /* Sony's Standard, then one place per Style Box */
/* im.elf, the menu's main program (always at the same address), keeps a list of its modules: next +0, state +0x14.
 * States: 2 on, 3 to 6 on the way off, off, on the way on, asleep. */
#define MODULES 0x154e0u
struct text { u32 at, id; char own[16]; };    /* where a text's number stands, the number, and what stood after it (16 bytes) */
/* Split toning (tone.S): the instruction in the camera core that leads to our code, at `at`, and the one that says which toning.
 * at == 0: no look here has toning. If the first is not ours, nothing is written. */
#define TONE_LEN 172u
#define SEL(n) (0x0c00f04fu | (0x80u + (n)) << 16)                        /* mov.w ip, #0x80 + n */
struct tone { u32 at, pack, sel_at, sel; };                                /* pack: our word; sel: Sony's */
/* The rear dial's display does not use the menu's rows. It shows the settings' own records in CautionConfig.so, one per style and box
 * (cmnViewSettingPropertyListCreativeStyleCstandardBox_1 to 6): ten entries of number, kind, value, and entry 0 is the text. */
#define DIAL_OFF 0x136668u
#define DIAL_LEN 0x78u
#define STD_TEXT 0x204e126u                   /* Sony's "Standard" */
#define STACK 217
struct ext {
    u32 seq;                                  /* goes up each time Sony's style function is called */
    u32 writing, thread, stop;                /* the watcher is writing; it exists; it should end */
    u32 ticks, base, odd;                     /* rounds of the watcher; modules off when a look was last picked; rounds that met strange bytes */
    u32 wakes, fixes, last;                   /* times the camera was seen going off, repairs, and the first curve word found at the last repair */
    u32 names[NBOX];                          /* the text number each box shows, 0 or Standard's for Sony's: hook.S reads this at l[0] + 1636 */
    struct text t[NBOX];
    struct tone tone;
    u32 stack[STACK];
};
struct data { u32 cur, pageno, mask, dial, frozen[4], sony[4]; char devmem[12], selfmem[16]; u32 magic, version, spare2; struct look l[NLOOK]; struct ext x; };
/* dial: where the text number of box 1 stands in its record. mask: bit n is set if box n has a look; bit 0 never is */
_Static_assert(__builtin_offsetof(struct data, l) == 88 && sizeof(struct look) == 228 && __builtin_offsetof(struct data, mask) == 8, "layout");
_Static_assert(__builtin_offsetof(struct data, x.names) == 88 + 1636, "names");
_Static_assert((__builtin_offsetof(struct data, x.stack) + STACK * 4) % 8 == 0, "stack");
