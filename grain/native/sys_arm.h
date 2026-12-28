/* plain Linux system calls, for the camera's processor */
static long sc(long n, long a, long b, long c) { register long r0 __asm__("r0") = a, r1 __asm__("r1") = b, r2 __asm__("r2") = c, r7 __asm__("r7") = n;
    __asm__ volatile("svc #0" : "+r"(r0) : "r"(r1), "r"(r2), "r"(r7) : "memory"); return r0; }
#define sys_open_in(p) sc(5, (long)(p), 0400000, 0)
#define sys_open_out(p) sc(5, (long)(p), 0401101, 0666)      /* write only, create, empty */
#define sys_read(f, p, n) sc(3, f, (long)(p), (long)(n))
#define sys_write(f, p, n) sc(4, f, (long)(p), (long)(n))
#define sys_seek(f, o) sc(19, f, (long)(o), 0)
#define sys_sync(f) sc(118, f, 0, 0)
#define sys_close(f) sc(6, f, 0, 0)
static unsigned now_us(void) { long t[2] = { 0, 0 }; sc(263, 1, (long)t, 0); return (unsigned)t[0] * 1000000u + (unsigned)t[1] / 1000u; }
static unsigned now_ms(void) { long t[2] = { 0, 0 }; sc(263, 1, (long)t, 0); return (unsigned)t[0] * 1000u + (unsigned)t[1] / 1000000u; }
static long sc4(long n, long a, long b, long c, long d) { register long r0 __asm__("r0") = a, r1 __asm__("r1") = b, r2 __asm__("r2") = c, r3 __asm__("r3") = d, r7 __asm__("r7") = n;
    __asm__ volatile("svc #0" : "+r"(r0) : "r"(r1), "r"(r2), "r"(r3), "r"(r7) : "memory"); return r0; }
#define futex_wait(p, v) sc4(240, (long)(p), 128, (long)(v), 0)
#define futex_wake(p, n) sc4(240, (long)(p), 129, (long)(n), 0)
static long sc6(long n, long a, long b, long c, long d, long e, long f) { register long r0 __asm__("r0") = a, r1 __asm__("r1") = b, r2 __asm__("r2") = c, r3 __asm__("r3") = d, r4 __asm__("r4") = e, r5 __asm__("r5") = f, r7 __asm__("r7") = n;
    __asm__ volatile("svc #0" : "+r"(r0) : "r"(r1), "r"(r2), "r"(r3), "r"(r4), "r"(r5), "r"(r7) : "memory"); return r0; }
static void *sys_alloc(unsigned n) { long r = sc6(192, 0, (long)n, 3, 0x22, -1, 0); return (unsigned long)r > 0xfffff000ul ? (void *)0 : (void *)r; }
#define sys_free(p, n) sc(91, (long)(p), (long)(n), 0)
/* which cores the calling thread may use; and the one it is on */
static int sys_cores(unsigned mask) { unsigned long m = mask; return (int)sc(241, 0, sizeof m, (long)&m); }
static int sys_core(void) { unsigned c = 0; return sc(345, (long)&c, 0, 0) < 0 ? -1 : (int)c; }
