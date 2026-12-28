"""Fails if the app uses a system class, method or field that is not in api-ok.txt. The build uses a newer Android library than the camera's
Android 2.3.7, so a newer function would build and then stop the app on the camera.   apicheck.py <apk> <api-ok.txt> | apicheck.py --list <apk>
api-ok.txt: what apps that ran on this camera use (Recipe Lab 1.17.3, Film Boxes 1.15, A7 Save Grain 1.3). Add a line only after looking up that it is in API level 10."""
import struct, sys, zipfile
def refs(apk):
    d = zipfile.ZipFile(apk).read('classes.dex'); u = lambda o, f: struct.unpack_from('<' + f, d, o)
    _, so, nt, to, _, po, nf, fo, nm, mo, nc, co = u(0x38, '12I')
    def s(i):
        o = u(so + 4 * i, 'I')[0]
        while d[o] & 128: o += 1
        return d[o + 1:d.index(b'\0', o + 1)].decode('utf-8', 'replace')
    t = [s(u(to + 4 * i, 'I')[0]) for i in range(nt)]
    def proto(i):
        _, r, p = u(po + 12 * i, '3I'); n = u(p, 'I')[0] if p else 0
        return '(' + ''.join(t[x] for x in u(p + 4, '%dH' % n)) + ')' + t[r]
    own = {t[u(co + 32 * i, 'I')[0]] for i in range(nc)}; ext = lambda c: c.lstrip('[') not in own and c.lstrip('[').startswith('L')
    out = {c for c in t if ext(c)}
    for i in range(nm):
        c, p, n = u(mo + 8 * i, 'HHI')
        if ext(t[c]): out.add(t[c] + '.' + s(n) + proto(p))
    for i in range(nf):
        c, p, n = u(fo + 8 * i, 'HHI')
        if ext(t[c]): out.add(t[c] + '.' + s(n) + ':' + t[p])
    return {x for x in out if 'a7boxes' not in x and 'voxivoid' not in x}
if sys.argv[1] == '--list': print('\n'.join(sorted(set().union(*map(refs, sys.argv[2:]))))); sys.exit()
ok = {l.split('#')[0].strip() for l in open(sys.argv[2], encoding='utf-8')}; new = sorted(refs(sys.argv[1]) - ok)
for x in new: print('error: not known to be in Android 2.3.7:', x)
if not new: print('Android 2.3.7 check ok')
sys.exit(bool(new))
