/* grainjpg in.jpg tile.bin out.jpg level [seed] [mcu limit]: the grain core as a program, for the PC and for the ARM emulator. */
#ifdef __arm__
#include "sys_arm.h"
#define EXIT(c) sc(1, c, 0, 0)
#else
#include <fcntl.h>
#include <unistd.h>
#include <stdlib.h>
#include <time.h>
#define sys_open_in(p) open(p, O_RDONLY)
#define sys_open_out(p) open(p, O_WRONLY | O_CREAT | O_TRUNC, 0644)
#define sys_read read
#define sys_write write
#define sys_seek(f, o) lseek(f, o, SEEK_SET)
static int sys_sync(int f) { (void)f; return 0; }
#define sys_close close
#define EXIT exit
static unsigned now_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (unsigned)(t.tv_sec * 1000 + t.tv_nsec / 1000000); }
#endif
#include "graincore.h"
static union { u8 b[TILE_MAX]; struct tile t; } tx;
static u32 num(const char *p) { u32 v = 0; while (*p) v = v * 10 + (u32)(*p++ - '0'); return v; }
static int run(int c, char **v) { u32 n = 0; long r; int f; if (c < 5) return E_ARG;
    f = (int)sys_open_in(v[2]); if (f < 0) return E_ARG; while (n < sizeof tx && (r = sys_read(f, tx.b + n, sizeof tx - n)) > 0) n += (u32)r; if (n < 70000) return E_ARG;
    return grain_run(v[1], v[3], &tx.t, num(v[4]), c > 5 ? num(v[5]) : 1, c > 6 ? num(v[6]) : ~0u); }
#ifdef __arm__
__attribute__((used)) void go_(int *s) { EXIT(run(s[0], (char **)(s + 1))); }
__attribute__((naked, used)) void _start(void) { __asm__("mov r0,sp\n bl go_\n"); }
void *memcpy(void *d, const void *s, u32 n) { u8 *a = d; const u8 *b = s; while (n--) { *a++ = *b++; __asm__ volatile("" : : : "memory"); } return d; }
#else
int main(int c, char **v) { return run(c, v); }
#endif
