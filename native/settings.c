/* One-byte camera settings, by message to the camera's settings service. This is what Sony's own libbackup.so does; that library
 * cannot be loaded by an Android app, so the messages are sent from here, as Recipe Lab's helper does.
 * op: 0 attribute (bit 0: may be refused), 1 read (0 to 255), 2 write, 3 store everything. Below 0 is an error. */
extern void *dlopen(const char *, int);
extern void *dlsym(void *, const char *);
#define QUEUE 0x003e014d
enum { SIZE = 0, ATTR = 2, READ = 3, WRITE = 8, SYNC = 15 };
static int ask(int req, int n, int a, int b, int c)
{
    void *lib = dlopen("libosal_uipc.so", 0); if (!lib) return -10001;
    int (*alloc)(int, void **, int, int) = (int (*)(int, void **, int, int))dlsym(lib, "osal_valloc_msg_wait");
    int (*send)(int, void *) = (int (*)(int, void *))dlsym(lib, "osal_snd_sync_msg"), (*release)(int, void *) = (int (*)(int, void *))dlsym(lib, "osal_free_msg");
    if (!alloc || !send || !release) return -10002;
    void *p = 0; if (alloc(QUEUE, &p, 0x40, 1) || !p) return -10007;
    volatile int *m = (volatile int *)p; for (int i = 0; i < 16; i++) m[i] = 0;
    m[0] = req; m[2] = n; m[3] = QUEUE; if (n > 0) m[6] = a; if (n > 1) m[7] = b; if (n > 2) m[8] = c;
    if (send(QUEUE, p)) return -10008;
    int r = m[1];
    return release(QUEUE, p) ? -10009 : r;
}
__attribute__((visibility("default")))
int Java_com_a7boxes_BoxSettings_nativeSetting(void *env, void *cls, int op, int id, int value)
{
    (void)env; (void)cls; int r;
    if (op == 3) return ask(SYNC, 0, 0, 0, 0);
    r = ask(SIZE, 1, id, 0, 0); if (r < 0) return r;
    if (r != 1) return -10003;                            /* never hand the service a buffer of another size */
    if (op == 0) return ask(ATTR, 1, id, 0, 0);
    volatile unsigned char v[4] __attribute__((aligned(4))); v[0] = (unsigned char)value; v[1] = v[2] = v[3] = 0;
    if (op == 1) { r = ask(READ, 2, id, (int)v, 0); __asm__ volatile("" : : : "memory"); return r == 1 ? v[0] : r < 0 ? r : -10004; }
    if (op == 2) { r = ask(WRITE, 3, id >> 16, id, (int)v); return r == 1 ? 0 : r < 0 ? r : -10005; }
    return -10006;
}
