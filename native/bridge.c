/* Runs one command through the camera's own privileged shell.
 * Adapted from OpenMemories-Platform api/shell.c, Copyright (c) 2017 ma1co, MIT, by way of a6000-Mods,
 * Copyright (c) 2026 Kagander, MIT. Licence texts: third_party/.
 * Built without the NDK: only dlopen/dlsym come from outside, and the JNI table is indexed by slot. */
#ifndef JNI_NAME
#define JNI_NAME Java_com_a7probe_ProbeActivity_nativeExec
#endif
extern void *dlopen(const char *, int);
extern void *dlsym(void *, const char *);
typedef void *const *const *Env;
/* JNI slots, fixed by the JNI specification */
enum { FindClass = 6, ThrowNew = 14, GetStringUTFChars = 169, ReleaseStringUTFChars = 170 };
#define FN(ret, slot, ...) ((ret (*)(__VA_ARGS__))(*env)[slot])

__attribute__((visibility("default")))
void JNI_NAME(Env env, void *cls, void *command)
{
    (void)cls;
    const char *cmd = FN(const char *, GetStringUTFChars, Env, void *, void *)(env, command, 0);
    if (!cmd) return;
    unsigned n = 0; while (cmd[n]) n++;
    const char *err = 0;
    if (n > 255) err = "command too long";
    void *lib = err ? 0 : dlopen("libosal_uipc.so", 0);
    if (!err && !lib) err = "cannot load libosal_uipc.so";
    int (*alloc)(int, void **, int, int) = lib ? (int (*)(int, void **, int, int))dlsym(lib, "osal_valloc_msg_wait") : 0;
    int (*send)(int, void *) = lib ? (int (*)(int, void *))dlsym(lib, "osal_snd_msg") : 0;
    if (!err && (!alloc || !send)) err = "camera shell not available";
    if (!err) {
        char *m = 0;
        if (alloc(0x94020a, (void **)&m, 4 + n + 1, 1) || !m) err = "no room for the shell message";
        else {
            *(unsigned *)(void *)m = 0x940005;
            for (unsigned i = 0; i <= n; i++) ((volatile char *)m)[4 + i] = cmd[i];
            if (send(0x94020a, m)) err = "shell message refused";
        }
    }
    FN(void, ReleaseStringUTFChars, Env, void *, const char *)(env, command, cmd);
    if (err) FN(int, ThrowNew, Env, void *, const char *)(env, FN(void *, FindClass, Env, const char *)(env, "java/io/IOException"), err);
}
