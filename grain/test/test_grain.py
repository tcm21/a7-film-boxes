#!/usr/bin/env python3
"""Install, use, remove and break the grain hook on copies of the camera's memory.
test_grain.py <build of A7 Film Boxes> <memory copy> <work> <libmpr.so> <libObj.so> <texture> <pictures 0 to 3> [only these tests]"""
import sys, os, re, struct, subprocess, shutil, zipfile, threading, concurrent.futures as cf
B, SRC, W, MPRF, OBJF, TILE, PICS = sys.argv[1:8]; ONLY = sys.argv[8:]; GRAIN = ['qemu-arm', '-cpu', 'cortex-a9', B + '/grain/test/grainjpg']      # the plain, slow way to add the same grain
OBJ, PTP, MPD, MPR = 0x41000000, 0x40800000, 0x40700000, 0x48000000
SLOT, DATA, CODE = OBJ + 0x13dec08, MPD + 0x9650, PTP + 0x1e300
mpr, obj = open(MPRF, 'rb').read(), open(OBJF, 'rb').read()
def ok(name, c, info=''):
    print(('PASS ' if c else 'FAIL ') + name, info if not c else '', flush=True); assert c, (name, info)
def fletcher(d):
    a = b = 0
    for w in struct.unpack('<%dI' % (len(d) // 4), d[:len(d) & ~3]): a = a + w & 0xffffffff; b = b + a & 0xffffffff
    return '%08x%08x' % (a, b)
GOOD = 'MemTotal: 204116 kB\nMemFree: 7000 kB\nCached: 90000 kB\nActive(file): 14680 kB\nInactive(file): 70976 kB\n'
turn_lock = threading.Semaphore(3)         # each harness runs four threads
def start(f):        # where the grain starts in the app's package
    if not f.endswith('.apk'): return 0
    z = zipfile.ZipFile(f).getinfo('assets/grain.bin'); assert z.compress_type == 0
    with open(f, 'rb') as h: h.seek(z.header_offset + 26); a, b = struct.unpack('<HH', h.read(4)); return z.header_offset + 30 + a + b
class Cam:
    def __init__(s, n, used=False, exe='assets', file=None, free=GOOD, limit=60000):
        s.r = os.path.join(W, n); shutil.rmtree(s.r, ignore_errors=True); os.makedirs(s.r + '/dev'); os.makedirs(s.r + '/proc/self')
        subprocess.check_call(['cp', '-r', '--sparse=always', SRC + '/good/proc', s.r + '/p']); s.mem = s.r + '/p/412/mem'; os.symlink(s.mem, s.r + '/proc/self/mem')
        s.put(OBJ + 0x196000, obj[0x196000:0x197000]); s.put(OBJ + 0xbf3000, obj[0xbf3000:0xbf4000]); s.put(SLOT, struct.pack('<I', MPR + 0x1f23df if used else OBJ + 0x18f378))
        s.libmpr(); s.put(0x18000, bytes(0x4000)); open(s.r + '/p/412/maps', 'a').write('48000000-487af000 r-xp 00000000 fc:8f 122397     /usr/lib/libmpr.so\n487b7000-487e7000 rw-p 007af000 fc:8f 122397     /usr/lib/libmpr.so\n')
        s.s0 = s.snap(); s.exe = exe; s.file = file or (os.path.join(B, 'a7boxes.apk') if exe == 'assets' else os.path.join(B, exe, 'grain.bin')); s.skip = str(start(s.file)); s.limit = limit; open(s.r + '/proc/meminfo', 'w').write(free); s.short = '/tmp/a7k-' + n
        if os.path.lexists(s.short): os.remove(s.short)
        os.symlink(s.file, s.short)
    def libmpr(s):
        for a in (0x1f2000, 0x1ae000, 0x1af000 - 0x200, 0x3be000, 0x30f000, 0x318000): s.put(MPR + a, mpr[a:a + 0x1000])
    def put(s, a, b):
        with open(s.mem, 'r+b') as h: h.seek(a); h.write(b)
    def get(s, a, n):
        with open(s.mem, 'rb') as h: h.seek(a); return h.read(n)
    def snap(s): return [s.get(a, n) for a, n in ((OBJ + 0x13de000, 0x1000), (PTP, 0x1f000), (MPD + 0x9000, 0x1000), (OBJ + 0x132a000, 0x1000), (OBJ + 0x14a9000, 0x1000), (OBJ + 0x1384000, 0x1000), (MPR + 0x1f2000, 0x1000), (MPR + 0x30f000, 0x1000))]
    def files(s): return {f: open(os.path.join(s.o, f), 'rb').read() for f in sorted(os.listdir(s.o))}
    def tool(s, c, name='a7grain', exe=None):
        r = subprocess.run(['timeout', '60', 'qemu-arm', '-cpu', 'cortex-a9', os.path.join(B, exe or s.exe, name), c, s.r + '/p', s.short, s.skip], capture_output=True, text=True); assert not r.stderr, r.stderr
        if c in ('grain', 'looks') and r.returncode == 0: s.put(DATA + 16, struct.pack('<I', s.limit))       # the emulator is slow
        return r.returncode, r.stdout
    def run(s, ph, seed=1, out='o'):
        s.o = os.path.join(s.r, out); shutil.rmtree(s.o, ignore_errors=True); os.makedirs(s.o)
        with turn_lock: r = subprocess.run(['timeout', '110', 'qemu-arm', '-cpu', 'cortex-a9', '-L', s.r, B + '/grain/test/harness', s.mem, *map(hex, (OBJ, MPR, PTP, MPD)), s.o, str(seed), ph, PICS], capture_output=True, text=True)
        return r.returncode == 0 and 'harness ok' in r.stdout, (r.returncode, r.stdout + r.stderr)
def notes(t): return [(int(a), b.split(',')[0], c) for a, b, c in re.findall(r'^= Photo (\d+): (.*?)\n(.*?)(?=^= Photo|\Z)', t, re.M | re.S)]
def check(c, t, order):
    """every noted photo with grain equals the PC program's result, bit for bit; order: which picture each photo number was"""
    n = 0; fs = c.files()
    for no, why, more in notes(t):
        f = fs['%02d' % no]; src = open(PICS + '/%d' % order[no], 'rb').read()
        if why != 'GRAIN': ok('    photo %d: Sony\'s own picture' % no, f[0xb800:0xb800 + len(src)] == src, why); continue
        seed = int(re.search(r'seed (0x[0-9a-f]+)', more).group(1), 16); base = os.path.join(c.r, 'w%d' % no); open(base, 'wb').write(b'\xff\xd8' + src)
        r = subprocess.run([*GRAIN, base, TILE, base + 'g', re.search(r'level (\d+), seed', more).group(1), str(seed)]); want = open(base + 'g', 'rb').read()[2:]
        ok('    photo %d equals the PC program\'s' % no, r.returncode == 0 and want != src and f[0xb800:0xb800 + len(want)] == want, (r.returncode, len(want), len(src)))
        ok('    checksum in the notes', re.search(r'checksum (\w+)', more).group(1) == fletcher(want) and ' to %d bytes' % len(want) in t, more[:900]); n += 1
    return n
def boxdata():
    """A7 Film Boxes' own data as its installer lays it out (native/boxdata.h). Box 6 gets a look this program does not know"""
    lk = {n: struct.pack('<16s96H9hH', n.encode(), *map(int, g.split(',')), *map(int, m.split(',')), int(t)) for n, g, m, t in re.findall(r'\{ "([^"]+)", \{([\d,]+)\}, \{([-\d,]+)\}, (\d) \}', open(B + '/native/looks.h').read())}; assert len(lk) == 26
    x = bytearray(lk['Portra 400']); x[:16] = b'Portra 401'.ljust(16, b'\0'); x[208] += 1; head = bytearray(88); struct.pack_into('<I', head, 8, 0x7e); struct.pack_into('<I', head, 76, 0x58423741)
    return bytes(head) + next(iter(lk.values())) + b''.join(lk[n] for n in ('Portra 400', 'Velvia 50', 'Tri-X 400', 'CineStill 800T', 'Nineties')) + bytes(x)
BOX = OBJ + 0x14a9520
def looks():
    c = Cam('looks'); c.put(BOX, boxdata()); rc, t = c.tool('looks'); ok('grain with the looks', rc == 0 and 'Grain: WITH THE LOOKS' in t and 'Look on now: none' in t, t)
    # boxes: 1 Portra 400, 2 Velvia 50, 3 Tri-X 400, 4 CineStill 800T, 5 Nineties, 6 a name the grain app does not know
    b0 = c.get(BOX + 4, 4000); ok('  photos in all boxes', *c.run('nB1nB2nB3nB4nB5nB6nB1nB0n')); ok('  Film Boxes\' data untouched', c.get(BOX + 4, 4000) == b0); rc, t = c.tool('status')
    w = [(x[1], re.search(r'level (\d+), seed', x[2]).group(1)) for x in notes(t)]
    ok('  each with its own grain', w == [('no grain (no look on)', '0'), ('GRAIN', '2'), ('no grain (this look has none)', '0'), ('GRAIN', '8'), ('GRAIN', '8'), ('GRAIN', '4'), ('no grain (look not known)', '0'), ('GRAIN', '2'), ('no grain (no look on)', '0')], w)
    ok('  names in the notes', all(x in t for x in (': GRAIN, Portra 400, level 2,', ': GRAIN, Tri-X 400, level 8,', ': GRAIN, CineStill 800T, level 8,', ': GRAIN, Nineties, level 4,', ', Velvia 50,')), t[:3000]); print('\n'.join(x for x in t.split('\n') if x.startswith('= ')), flush=True)
    ok('  exact', check(c, t, {i + 1: i & 3 for i in range(9)}) == 5)
    c.put(BOX, struct.pack('<I', 3)); rc, t = c.tool('status'); ok('  screen names the look', 'Look on now: Tri-X 400, grain level 8' in t, t[:700]); c.put(BOX, struct.pack('<I', 0))
    c.put(DATA + 20, struct.pack('<I', 0)); c.put(DATA + 52, struct.pack('<I', 0)); ok('  box changed before the photo is saved', *c.run('B4T3nB5T4nB0T1nB3T0nB3T2nB4XnB0Xn')); rc, t = c.tool('status')
    w = [(x[1], re.search(r'level (\d+), seed', x[2]).group(1), re.search(r'look: box (\d), (from the photo, at \d+|NOT in the photo)', x[2]).groups()) for x in notes(t)]
    ok('    the grain is that of the photo', w == [('GRAIN', '8', ('3', 'from the photo, at 9260')), ('GRAIN', '8', ('4', 'from the photo, at 9260')), ('GRAIN', '2', ('1', 'from the photo, at 9260')), ('no grain (no look on)', '0', ('0', w[3][2][1])), ('no grain (this look has none)', '0', ('2', 'from the photo, at 9260')), ('GRAIN', '8', ('4', 'NOT in the photo')), ('no grain (no look on)', '0', ('0', 'NOT in the photo'))] and 'from the photo' in w[3][2][1], w); ok('    exact', check(c, t, {i + 1: i & 3 for i in range(7)}) == 4)
    rc, t = c.tool('grain'); ok('  always', 'Grain: ALWAYS, fine, level 4' in t, t[:500]); c.put(DATA + 20, struct.pack('<I', 0)); c.put(DATA + 52, struct.pack('<I', 0))      # a new program: no notes, no grain code
    ok('  photos', *c.run('B0nB2nM0nM1nM2nB3n')); rc, t = c.tool('status'); ok('  level 4 for all', [x[1] for x in notes(t)] == ['GRAIN', 'GRAIN', 'no grain (off)', 'GRAIN', 'no grain (this look has none)', 'GRAIN'] and t.count('level 4, seed') == 3, t[:1900]); ok('  exact', check(c, t, {i + 1: i & 3 for i in range(6)}) == 4)
    rc, t = c.tool('remove'); ok('  remove', rc == 0 and 'hook removed' in t and c.snap()[:4] == c.s0[:4] and c.get(BOX + 4, 4000) == b0, t[-300:])
def another(c, n):      # the same grain file at another path, and at another place in it
    f = os.path.join(W, n); d = open(B + '/assets/grain.bin', 'rb').read(); open(f, 'wb').write(b'x' * 1234 + d); p = '/tmp/a7n-' + n
    if os.path.lexists(p): os.remove(p)
    os.symlink(f, p); return p, '1234'
def fresh(c): c.put(DATA + 20, bytes(4)); c.put(DATA + 52, bytes(4))      # a new program: no notes, no grain code
def moved():
    c = Cam('moved'); c.tool('looks'); old = c.short; c.tool('grain'); s1 = c.snap(); rc, t = c.tool('grain'); ok('installed again, file at the same place: nothing new', rc == 0 and 'new place' not in t and 'has moved' not in t and c.snap() == s1, t[:600])
    c.short, c.skip = another(c, 'mv1'); os.remove(old); rc, t = c.tool('status'); ok('app updated: said', rc == 0 and '= Note: the grain file has moved' in t and c.snap() == s1, t[:600])
    ok('  photo before Install', *c.run('N')); rc, t = c.tool('status'); ok('    Sony\'s own', [x[1] for x in notes(t)] == ['NO GRAIN: grain file missing'], t[:900]); check(c, t, {1: 0}); fresh(c)
    rc, t = c.tool('grain'); ok('  Install: the new place is noted', rc == 0 and 'new place of the grain file noted' in t and 'has moved' not in t and c.short + ' from 1234' in t, t[:600]); ok('  photos with grain', *c.run('nn')); rc, t = c.tool('status'); ok('    exact', check(c, t, {1: 0, 2: 1}) == 2, t[:900])
    k = c.short; c.short, c.skip = another(c, 'mv2'); os.remove(k); rc, t = c.tool('looks'); ok('  and a second time', rc == 0 and c.short in t and 'has moved' not in t, t[:600]); c.short = '/tmp/a7n-none'; s2 = c.snap(); rc, t = c.tool('looks'); ok('  a file that is not there: the good place stays', rc == 1 and 'nothing changed' in t and c.snap() == s2, t[:600]); rc, t = c.tool('remove'); ok('  remove', rc == 0 and c.snap() == c.s0, t[-300:])
def moved2():
    c = Cam('moved2'); c.tool('grain'); a = (c.short, c.skip), another(c, 'mv3'); stop = []; seen = [0]
    def flip():
        d = Cam.__new__(Cam); d.__dict__.update(c.__dict__)
        while not stop: d.short, d.skip = a[seen[0] + 1 & 1]; rc, t = d.tool('grain'); assert rc == 0 and 'new place' in t, t; seen[0] += 1
    h = threading.Thread(target=flip); h.start()
    try:
        for i in range(6): fresh(c); n0 = seen[0]; ok('place changed again and again, photo %d' % i, *c.run('n', out='m%d' % i)); rc, t = c.tool('status'); ok('  with grain, exact', check(c, t, {1: 0}) == 1, t[:900])
    finally: stop.append(1); h.join()
    ok('  it was changed meanwhile', seen[0] > 6, seen)
def nobox():
    c = Cam('nobox'); rc, t = c.tool('looks'); ok('with the looks, but Film Boxes not installed', rc == 0 and 'Film Boxes looks: not installed' in t, t); ok('  photos', *c.run('nn')); rc, t = c.tool('status'); ok('  no grain', [x[1] for x in notes(t)] == ['no grain (no look on)'] * 2, t[:900]); check(c, t, {1: 0, 2: 1})
def main():
    c = Cam('main'); rc, t = c.tool('status'); ok('status before', rc == 0 and 'not installed' in t and c.snap() == c.s0, t)
    rc, t = c.tool('plain'); ok('grain off without the hook: nothing written', rc == 0 and c.snap() == c.s0, t)
    rc, t = c.tool('install'); ok('install: grain is off', rc == 0 and 'hook installed' in t and 'Grain: off' in t and 'DIFF' not in t, t); s1 = c.snap()
    d = [[i for i in range(len(a)) if a[i] != b[i]] for a, b in zip(c.s0, s1)]
    ok('only the code, the data and one pointer changed', all(0xc08 <= i < 0xc0c for i in d[0]) and all(0x1e300 <= i < 0x1f000 for i in d[1]) and all(0x650 <= i < 0x9a0 for i in d[2]) and not any(d[3:]), [len(x) for x in d])
    ok('off: photos pass unchanged', *c.run('nR')); rc, t = c.tool('status'); ok('  noted', [w for _, w, _ in notes(t)] == ['no grain (off)'] * 2, t); check(c, t, {1: 0, 2: 1})
    c.put(DATA + 20, struct.pack('<I', 0)); rc, t = c.tool('grain'); ok('grain on', rc == 0 and 'Grain: ALWAYS, fine, level 4' in t, t)
    ok('photos with grain, header, preview, registers, Sony\'s memory right', *c.run('nRnn')); rc, t = c.tool('status'); print(t[:2600]); ok('  all four with grain, exact', check(c, t, {1: 0, 2: 1, 3: 2, 4: 3}) == 4 and 'helper problems: 0' in t, t[:900])
    ok('  four threads', re.search(r'cores used 0x', t) is not None)
    rc, t = c.tool('plain'); ok('grain off again', rc == 0 and 'Grain: off' in t, t); rc, t = c.tool('remove'); ok('remove puts every byte back', rc == 0 and c.snap() == c.s0, t)
def onoff():
    c = Cam('direct'); rc, t = c.tool('grain'); ok('"grain" installs and switches on in one go', rc == 0 and 'hook installed' in t and 'Grain: ALWAYS' in t, t); rc, t = c.tool('remove'); ok('  remove', rc == 0 and c.snap() == c.s0, t)
def rand(k):
    c = Cam('r%d' % k, True); c.tool('grain'); ok('odd preview places and sizes %d' % k, *c.run('rrrr', k)); rc, t = c.tool('status'); ok('  exact', check(c, t, {1: 0, 2: 1, 3: 2, 4: 3}) == 4, t[:900])
def edge(): c = Cam('edge'); c.tool('grain'); ok('preview ends with its mapping', *c.run('eWe')); rc, t = c.tool('status'); ok('  exact', check(c, t, {1: 0, 2: 1}) == 2, t[:900])
def burst():
    c = Cam('burst', True); c.tool('grain'); ok('burst of 8', *c.run('q' * 8)); rc, t = c.tool('status'); ok('  all with grain, exact', check(c, t, {i + 1: i & 3 for i in range(8)}) == 8 and 'Photos seen: 8, passed on without a look: 0, helper problems: 0' in t, t[:900]); rc, t = c.tool('remove'); ok('  remove', rc == 0 and c.snap() == c.s0, t[-300:])
def refused(name, photos, why, order=None, **kw):
    c = Cam(re.sub(r'\W', '', name), **kw); rc, t = c.tool('grain'); assert rc == 0, t
    ok(name, *c.run(photos)); rc, t = c.tool('status'); w = [x[1] for x in notes(t)]; ok('  saved without grain, reason noted', w == why, (w, t[:900]))
    if order: check(c, t, order)
    return c
def unusual():
    refused('odd records', 'zcuhbgsktn', ['NO GRAIN: not a single JPEG'] * 2 + ['NO GRAIN: photo not readable as one piece'] * 3 + ['NO GRAIN: unexpected layout'] + ['NO GRAIN: photo not readable as one piece'] * 2 + ['NO GRAIN: unexpected layout', 'GRAIN'])
def damaged(): refused('damaged, cut short, other kind, then a good one', 'dvxn', ['NO GRAIN: photo of another kind'] * 3 + ['GRAIN'])
def memory():
    refused('too little memory free', 'NN', ['NO GRAIN: too little memory free'] * 2, {1: 0, 2: 1}, free=GOOD.replace('14680', '4680').replace('70976', '9976'))
    refused('memory list without the needed lines', 'N', ['NO GRAIN: too little memory free'], {1: 0}, free='MemTotal: 5 kB\n')
def variants():
    refused('no memory to be had', 'NN', ['NO GRAIN: no memory'] * 2, {1: 0, 2: 1}, exe='grain/test/NOMEM')
    refused('takes too long', 'NN', ['NO GRAIN: took too long'] * 2, {1: 0, 2: 1}, exe='grain/test/SLOW', limit=300)
    c = refused('threads that never end', 'NN', ['NO GRAIN: grain got stuck', 'NO GRAIN: grain got stuck earlier'], {1: 0, 2: 1}, exe='grain/test/STUCK', limit=300); rc, t = c.tool('status'); ok('  said', 'no longer used' in t, t[:400])
def badfile():
    p = os.path.join(W, 'bad.bin'); d = bytearray(open(B + '/assets/grain.bin', 'rb').read()); d[50000] ^= 1; open(p, 'wb').write(d); open(p + '2', 'wb').write(d[:300000])
    for n, f in (('damaged', p), ('short', p + '2'), ('missing', p + '3')):
        c = Cam('file' + n, file=f); rc, t = c.tool('grain'); ok('grain file %s: not switched on, nothing written' % n, rc == 1 and 'nothing changed' in t and c.snap() == c.s0, t)
        c = Cam('late' + n, file=B + '/assets/grain.bin'); c.tool('grain'); os.remove(c.short); os.symlink(f, c.short); ok('grain file %s later' % n, *c.run('NN')); rc, t = c.tool('status'); ok('  saved without grain', [x[1] for x in notes(t)] == ['NO GRAIN: grain file ' + ('damaged' if n == 'damaged' else 'missing')] * 2, t[:900]); check(c, t, {1: 0, 2: 1})
def refuse():
    for name, a, b in (('pointer', SLOT, b'\1\2\3\4'), ('WriteStill', MPR + 0x1f23e0, b'\0\1'), ('inner WriteStill', MPR + 0x1aeed0, b'\0\1'), ('record copy', MPR + 0x3bed20, b'\0\1'), ('file assembly', MPR + 0x30f540, b'\0\1'), ('file assembly 2', MPR + 0x318e1e, b'\0\1'), ('caller', OBJ + 0xbf3cb0, b'\0\1'), ('caller\'s end', OBJ + 0xbf3d64, b'\0\1'), ('code space', PTP + 0x1eff0, b'\1'), ('data space', MPD + 0x9ff0, b'\1')):
        c = Cam('ref'); c.put(a, b); s = c.snap(); rc, t = c.tool('grain'); ok('refuses, nothing written: ' + name, rc == 1 and 'nothing written' in t and c.snap() == s, t)
def fails():
    for n in (1, 2, 3): c = Cam('fail%d' % n); rc, t = c.tool('install', 'a7grain-fail%d' % n, 'grain/test'); ok('write %d fails half way: put back' % n, rc == 1 and 'everything put back' in t and c.snap() == c.s0, t)
    c = Cam('foreign'); c.tool('install'); c.put(CODE + 100, b'\0\0\0\0'); s = c.snap(); rc, t = c.tool('looks'); ok('another version in the camera: battery out, nothing written', rc == 1 and 'another version' in t and 'battery out' in t and 'ANOTHER VERSION' in t and c.snap() == s, t); rc, t = c.tool('remove'); ok('remove leaves foreign code alone', rc == 1 and c.snap() == s, t)
    c = Cam('gone'); c.tool('install'); c.put(DATA + 28, struct.pack('<I', 1)); s = c.snap(); rc, t = c.tool('remove'); ok('a helper that never ends: code stays, says pull the battery', rc == 1 and 'pull the battery' in t and c.get(CODE, 0x100) == s[1][0x1e300:0x1e400], t[-300:])
    c = Cam('inuse'); c.tool('install'); c.put(DATA + 24, struct.pack('<I', 1)); rc, t = c.tool('remove'); ok('a photo in work that never ends: the same', rc == 1 and 'pull the battery' in t, t[-300:])
if __name__ == '__main__':
    J = {'fails': (fails,), 'main': (main,), 'onoff': (onoff,), 'burst': (burst,), 'unusual': (unusual,), 'damaged': (damaged,), 'edge': (edge,), 'memory': (memory,), 'variants': (variants,), 'badfile': (badfile,), 'refuse': (refuse,), 'looks': (looks,), 'nobox': (nobox,), 'moved': (moved,), 'moved2': (moved2,), 'r1': (rand, 1), 'r2': (rand, 2), 'r3': (rand, 3)}
    with cf.ThreadPoolExecutor(len(J)) as ex: fs = [ex.submit(*v) for k, v in J.items() if not ONLY or k in ONLY]; bad = [str(f.exception())[:3500] for f in fs if f.exception()]
    print('\n'.join(bad) if bad else 'ALL PASS'); sys.exit(bool(bad))
