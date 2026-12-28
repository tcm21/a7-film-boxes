#!/usr/bin/env python3
"""Install, use, refresh, remove and break the look hook on copies of the camera's memory.
test_boxes.py <build dir> <memory copy dir> <work dir> <av-cam.bin> <share/app> <libosal_uipc.so> <im.elf> <libmpr.so>"""
import glob, sys, os, subprocess, shutil, re, struct, time, threading, concurrent.futures as cf
B, SRC, W, CAM, APP, LIB, IM, MPR = sys.argv[1:9]
OBJ, TXT = 0x41000000, 0x50000000; IDS = [0x204e96b, 0x204e96d, 0x204f22c, 0x204f63a, 0x204f66e, 0x204f686]; ROWAT = OBJ + 0x8698a0; DATA, CODE, SLOT = OBJ + 0x14a9520, OBJ + 0x132aec0, OBJ + 0x1384fe4; UI = 0x42000000; X = DATA + 88 + 7 * 228
AV, G, M, S1, S2 = 0x83541000, 0xF3215300, 0xF321550C, 0x83b319a0, 0x83b31b6c
lh = open(B + '/native/looks.h').read()
LK = [(n, [int(x) for x in g.split(',')], [int(x) for x in m.split(',')]) for n, g, m in re.findall(r'\{ "([^"]+)", \{([\d,]+)\}, \{([-\d,]+)\}, \d \}', lh)]; assert len(LK) == 26
TONE = [int(x) for x in re.findall(r'\{[-\d,]+\}, (\d) \}', lh)]; tb = [int(x) for x in re.search(r'TONEBYTES (.*)', lh).group(1).split(',')]; assert [i for i in range(26) if TONE[i]] == [5, 6, 8] and len(tb) == 30
PACK, LOG, SEL, LUT = AV + 0x365ba4, AV + 0x365be8, AV + 0x365cb0, 0x84141000; ORDER = struct.unpack_from('<405H', open(CAM, 'rb').read(), 0x6a8f34)
CC = 0x43000000; DIAL = CC + 0x136668; STD = 0x204e126      # the rear dial's records of boxes 1 to 6
PICKS = (1, 2, 3, 17, 19, 0)      # what the app starts with
cam, UXC = open(CAM, 'rb').read(), {os.path.basename(f)[7:-4]: open(f, 'rb').read() for f in glob.glob(APP + '/string_*.uxc') if 'guide' not in f}; uipc = open(LIB, 'rb').read()[:0x6000]; im = open(IM, 'rb').read(); HEAP = 0x18000
PL = 0x48000000; FN = PL + 0x3216f6; mpr = open(MPR, 'rb').read()[0x321000:0x322000]      # Sony's player
class Cam:
    def __init__(s, n, std=True, lang='english'):
        s.uxc = uxc = UXC[lang]; s.want = PICKS; s.lang = lang
        s.r = os.path.join(W, n); shutil.rmtree(s.r, ignore_errors=True); os.makedirs(s.r + '/dev'); os.makedirs(s.r + '/proc/self')
        subprocess.check_call(['cp', '-r', '--sparse=always', SRC + '/good/proc', s.r + '/p']); s.mem = s.r + '/p/412/mem'; s.dev = s.r + '/dev/mem'
        os.symlink(s.mem, s.r + '/proc/self/mem')
        s.put(s.mem, TXT, uxc + b'\0' * (-len(uxc) % 4096)); s.put(s.mem, UI, uipc); s.put(s.mem, PL + 0x321000, mpr); open(s.r + '/p/412/maps', 'a').write('4f000000-4f002000 r--p 00000000 fc:8f 122709     /usr/share/app/string_%s_guide.uxc\n50000000-%08x r--p 00000000 fc:8f 122708     /usr/share/app/string_%s.uxc\n42000000-42006000 r-xp 00000000 fc:8f 122334     /usr/lib/libosal_uipc.so\n48000000-487af000 r-xp 00000000 fc:8f 122397     /usr/lib/libmpr.so\n' % (lang, TXT + (len(uxc) + 4095 & ~4095), lang))
        s.put(s.mem, 0x8000, im[:0x4b40]); s.put(s.mem, 0x15000, im[0x5000:0x54b4]); s.states(2, 2, 2, 4, 2, 1)   # one module is always off
        with open(s.dev, 'wb') as f: f.truncate(0xF3217000); f.seek(AV + 0x5f0000); f.write(cam[0x5f0000:0x5f2000]); f.seek(AV + 0x365000); f.write(cam[0x365000:0x367000])
        s.own = [min(1023, 11 * i) for i in range(96)]; s.regs(s.own, LK[0][2] if std else [1, 2, 3, 4, 5, 6, 7, 8, 9]); s.s0 = s.snap()
    def put(s, f, a, b):
        with open(f, 'r+b') as h: h.seek(a); h.write(b)
    def get(s, f, a, n):
        with open(f, 'rb') as h: h.seek(a); return h.read(n)
    def regs(s, g, m): s.put(s.dev, G, struct.pack('<96I', *g)); s.put(s.dev, M, struct.pack('<9I', *[x & 0xffff for x in m]))
    def shows(s, i):          # box i's look, or Standard
        i = s.want[i - 1] if i else 0
        g = list(struct.unpack('<96I', s.get(s.dev, G, 384))); m = [x & 0xffff for x in struct.unpack('<9I', s.get(s.dev, M, 36))]
        return g == (s.own if i == 0 else LK[i][1]) and m == [x & 0xffff for x in LK[i][2]]
    def states(s, *st):
        s.put(s.mem, 0x154e0, struct.pack('<I', HEAP))
        for i, v in enumerate(st): s.put(s.mem, HEAP + 32 * i, struct.pack('<6I', HEAP + 32 * i + 32 if i + 1 < len(st) else 0, 0, HEAP + 0x800 + 48 * i, 0, 0, v)); s.put(s.mem, HEAP + 0x800 + 48 * i, struct.pack('<4I', 0x20000003, 0, 0, 0x100 + i))
    def held(s): return [s.get(s.dev, a, 2) == b'\x70\x47' for a in (S1, S2)]
    def names(s): return [s.label(i) for i in IDS]
    def at(s, k): return TXT + s.uxc.find(struct.pack('<I', IDS[k] & 0xffffff | 0x1e000000)) + 4
    def ext(s): return struct.unpack('<11I', s.get(s.mem, X, 44))
    def snap(s): return [s.get(s.mem, a, n) for a, n in ((OBJ + 0x132a000, 0x1000), (OBJ + 0x14a9000, 0x1000), (OBJ + 0x1384000, 0x1000), (OBJ + 0x841000, 0x1000), (OBJ + 0x869000, 0x1000), (TXT, len(s.uxc)), (UI, 0x6000))] + [s.get(s.dev, AV + 0x5f0000, 0x2000), s.get(s.mem, PL + 0x321000, 0x1000), s.get(s.dev, AV + 0x365000, 0x2000), s.get(s.mem, CC + 0x136000, 0x1000)]
    def dial(s):              # the text numbers the rear dial shows for boxes 1 to 6, found as Sony's getResidProperty does: the entry with number 0
        return [next(v for i, _, v in struct.iter_unpack('<3I', s.get(s.mem, DIAL + 0x78 * k, 0x78)) if i == 0) for k in range(6)]
    def label(s, i):          # what the menu's text lookup finds for a number
        p = s.get(s.mem, TXT, len(s.uxc)); q = p.find(struct.pack('<I', i & 0xffffff | 0x1e000000)); return p[q + 4:q + 200].split(b'\0')[0].decode('utf-8', 'replace')
    def install(s, *want, exe='assets/a7boxes'):
        s.want = want or s.want; return s.tool('install', ','.join(map(str, s.want)), exe=exe)
    def tool(s, *c, exe='assets/a7boxes'):
        r = subprocess.run(['timeout', '50', 'qemu-arm', '-cpu', 'cortex-a9', '-L', s.r, os.path.join(B, exe), *c, s.r + '/p'], capture_output=True, text=True); assert not r.stderr, r.stderr; return r.returncode, r.stdout
    def pick(s, *sb, setting=0x19):
        r = subprocess.run(['timeout', '40', 'qemu-arm', '-cpu', 'cortex-a9', '-L', s.r, B + '/test/harness', s.mem, hex(OBJ), s.dev, str(setting), *map(str, sb)], capture_output=True, text=True)
        s.put(s.mem, X + 8, b'\0\0\0\0'); assert r.returncode == 0 and 'harness ok' in r.stdout, r.stdout + r.stderr; s.rows = [[int(x, 16) for x in l.split()] for l in re.findall(r'rows ([\w ]+)', r.stdout)]; return re.findall(r'seen (\w+) (\w+) (\w+)', r.stdout)
def ok(name, c, info=''):
    print(('PASS ' if c else 'FAIL ') + name, info if not c else ''); assert c, (name, info)
def main():
    c = Cam('main'); rc, t = c.tool('status'); ok('status before', rc == 0 and 'not installed' in t and c.snap() == c.s0, t)
    rc, t = c.install(); ok('install; Standard and the menu text found', rc == 0 and 'looks installed' in t and "read from the camera" in t and 'texts found: 6' in t and 'DIFF' not in t, t)
    s1 = c.snap(); d = [[i for i in range(len(a)) if a[i] != b[i]] for a, b in zip(c.s0, s1)]
    ok('only code, looks and one address changed', all(0xec0 <= i < 0x1000 for i in d[0]) and all(0x520 <= i < 0x520 + 2776 for i in d[1]) and all(0xfe4 <= i < 0xfe8 for i in d[2]) and not d[3] and all(0x8a0 <= i < 0x8a4 for i in d[4]) and all(any(c.at(k) - TXT <= i < c.at(k) - TXT + 16 for k in range(5)) for i in d[5]) and all(0x59e0 <= i for i in d[6]) and not d[7] and not d[8] and not d[9] and {i // 4 * 4 for i in d[10]} == {0x670 + 0x78 * k for k in range(5)})
    ok('rear dial: its own name on every box with a look, Standard on box 6', c.dial() == IDS[:5] + [STD] and [c.label(x) for x in c.dial()] == [LK[i][0] for i in PICKS[:5]] + ['Standard'], c.dial())
    ok('names are there at once', c.names()[:5] == [LK[i][0] for i in PICKS[:5]] and '= Box 2: Reggie Portra\n' in t and "= Box 6: Sony's own\n" in t, (c.names(), t))
    rc, t = c.install(); ok('second install does nothing', rc == 0 and 'already' in t and c.snap() == s1, t)
    c.pick(3, 4, setting=0x18); ok('other setting: hook changes nothing', c.snap() == s1); c.pick(1, 0); ok('normal style: counted, nothing else', c.ext()[0] == 1); c.put(c.mem, X, b'\0\0\0\0'); ok('  no other byte', c.snap() == s1)
    c.pick(*[v for k in range(60) for v in (k % 13, (k + 1) % 7 if k < 59 else 3)]); ok('60 quick changes, no file left open', c.held() == [True, True] and c.shows(3), c.held())
    rc, t = c.tool('remove'); ok('remove with a look on: every byte back, Standard shown', rc == 0 and 'looks removed' in t and c.snap() == c.s0 and c.shows(0), t)
    rc, t = c.tool('remove'); ok('second remove does nothing', rc == 0 and 'nothing to remove' in t and c.snap() == c.s0, t)
def picks():
    c = Cam('picks'); c.install()
    for i in range(1, 6):
        x = c.pick(0, i)[0]; L = LK[PICKS[i - 1]]; ok('box %d is %s' % (i, L[0]), c.shows(i) and c.held() == [True, True], c.held())
        ok('  already on when Sony\'s function runs, writers held first', x == ('30a84770', '%08x' % L[1][40], '%08x' % (L[2][0] & 0xffff)), x)
        rc, t = c.tool('status'); ok('  report agrees', 'Look on now: ' + L[0] in t and 'OK    the picture processor has this look' in t and 'DIFF' not in t, t)
    x = c.pick(0, 0)[0]; ok('leaving: Standard first, writers free, then the camera\'s own colours win', x == ('30a8f500', '%08x' % c.own[40], '%08x' % LK[0][2][0]) and c.held() == [False, False] and c.get(c.dev, G, 8) == struct.pack('<2I', 0, 3), x)
    c.pick(0, 3); x = c.pick(5, 6)[0]; ok('box 6 without a look is Sony\'s', c.held() == [False, False] and x[0] == '30a8f500', x)
def scroll():
    c = Cam('scroll'); c.install(); want = [LK[i][0] for i in PICKS[:5]] + ['Standard', 'Standard', 'Standard', 'Vivid']
    for t, sb in (('before any pick', [0, 0]), ('down from Standard', [0, 1, 0, 2, 0, 3, 0, 4, 0, 5, 0, 6]), ('up from Standard', [0, 0, 0, 6, 0, 5, 0, 4, 0, 3, 0, 2, 0, 1]), ('two at a time, back to Sony\'s', [0, 1, 0, 3, 5, 0, 0, 2])):
        c.pick(*sb); ids = c.rows; seen = [[c.label(x) for x in r] for r in ids]
        ok('scrolling, %s: each row its own name' % t, all(r == want * 2 for r in seen), seen); ok('  and its own number, so the label is redrawn', all(r[:9] == IDS[:5] + [0x204e126] * 3 + [0x204e146] for r in ids), ids)
    ok('Sony\'s "Standard" and "Style Box" are never changed', c.label(0x204e126) == 'Standard' and c.label(0x204e9bf) == 'Style Box')
    rc, t = c.tool('status'); ok('  report', 'OK    name code intact' in t and '= Box 5: Teal Orange\n' in t and 'DIFF' not in t, t)
def looks(k):
    """every look, in turn in different boxes; box 6 has one too"""
    c = Cam('looks%d' % k); w = [(k * 6 + i) % 25 + 1 for i in range(6)]; rc, t = c.install(*w); ok('looks %s: installed' % w, rc == 0 and 'DIFF' not in t, t)
    for i in range(1, 7):
        c.pick(0, i); ok('  box %d shows %s, by name' % (i, LK[w[i - 1]][0]), c.shows(i) and c.held() == [True, True] and [c.label(x) for x in c.rows[0][:6]] == [LK[x][0] for x in w], c.rows)
    rc, t = c.tool('remove'); ok('  removed, every byte back', rc == 0 and c.snap() == c.s0, t)
def change():
    c = Cam('change'); c.install(5, 0, 5, 0, 0, 25); ok('rear dial: other boxes', [c.label(x) for x in c.dial()] == ['Kodachrome 64', 'Standard', 'Kodachrome 64', 'Standard', 'Standard', 'Ortho'], c.dial()); c.install(*PICKS); ok('  and after another choice', c.dial() == IDS[:5] + [STD], c.dial()); c.pick(0, 4); rc, t = c.install(5, 0, 5, 0, 0, 25); ok('new choice while a look is on', rc == 0 and 'taking the old choice out' in t and 'Look on now: none' in t and c.shows(0) and c.held() == [False, False] and 'DIFF' not in t, t)
    c.pick(0, 1); ok('  box 1 and 3 may have the same look', c.shows(1) and [c.label(x) for x in c.rows[0][:6]] == ['Kodachrome 64', 'Standard', 'Kodachrome 64', 'Standard', 'Standard', 'Ortho'], c.rows)
    c.pick(0, 6); ok('  box 6 has a look', c.shows(6)); c.own = [i * 3 for i in range(96)]; x = c.pick(0, 2)[0]; ok('  box 2 is Sony\'s now', c.held() == [False, False] and x[0] == '30a8f500', x); s = c.snap(); rc, t = c.install(); ok('  same choice again: nothing written', 'already' in t and s == c.snap(), t)
    ok('  old names are gone', c.names()[1] == UXC['english'][c.at(1) - TXT:].split(b'\0')[0].decode()); rc, t = c.tool('remove'); ok('  removed, every byte back', rc == 0 and c.snap() == c.s0, t)
    for bad in ('1,2,3', '1,2,3,4,5,26', '1,2,3,4,5,6,7', '1,2,3,4,5,', '', 'x', '1,,2,3,4,5', '0,0,0,0,0,0', '1,2,3,4,5,-1', '1,2,3,4,5,4294967297'): rc, t = c.tool('install', bad); ok('  refuses "%s"' % bad, rc == 1 and 'nothing written' in t and c.snap() == c.s0, t)
def language(l):
    c = Cam('lang-' + l, lang=l); std = c.label(0x204e126); rc, t = c.install(1, 2, 13, 14, 10, 20); ok('menu in %s: installs with names' % l, rc == 0 and 'menu language %s, texts found: 6' % l in t and 'DIFF' not in t and 'Note' not in t, t); c.pick(0, 1, 0, 6, 0, 0)
    ok('  every row its own name', all([c.label(x) for x in r[:7]] == [LK[i][0] for i in c.want] + [std] for r in c.rows), c.rows); ok('  the rear dial too', [c.label(x) for x in c.dial()] == [LK[i][0] for i in c.want], c.dial()); p = c.get(c.mem, TXT, len(c.uxc)); ok('  only our six texts differ', all(any(c.at(k) - TXT <= i < c.at(k) - TXT + 16 for k in range(6)) for i in range(len(p)) if p[i] != c.uxc[i])); rc, t = c.tool('status'); ok('  Check says the language, for the app', '\n  menu language %s\n' % l in t, t)
    rc, t = c.tool('remove'); ok('  removed, every byte back', rc == 0 and c.snap() == c.s0, t)
def names():
    c = Cam('langchange'); c.install(); c.pick(0, 2); g = UXC['german']; c.put(c.mem, TXT, g + b'\0' * (-len(g) % 4096)); c.pick(0, 3); ok('language changed later: look works, Sony\'s names, new texts untouched', c.shows(3) and c.rows[0][:6] == [0x204e126] * 6 and c.dial() == [STD] * 6 and c.get(c.mem, TXT, len(g)) == g, (c.rows, c.names()))
    c.pick(0, 0); ok('  also while on a normal style', c.rows[0][:6] == [0x204e126] * 6); rc, t = c.tool('status'); ok('  and reported', 'language changed' in t, t)
    f = c.r + '/p/412/maps'; m = open(f).read().replace('string_english', 'string_german').replace('50000000-50035000', '50000000-%08x' % (TXT + (len(g) + 4095 & ~4095))); open(f, 'w').write(m); c.uxc = g
    rc, t = c.install(); ok('  Install looks again: names are back', rc == 0 and 'texts found: 6' in t, t); c.pick(0, 1); ok('  on every box', [c.label(x) for x in c.rows[0][:5]] == [LK[i][0] for i in PICKS[:5]] and c.dial() == IDS[:5] + [STD], c.rows); rc, t = c.tool('remove'); ok('  removed, new texts as they were', rc == 0 and c.get(c.mem, TXT, len(g)) == g, t)
    c = Cam('odd'); c.put(c.mem, c.at(2) + 8, struct.pack('<I', 0x1e04f999)); s0 = c.snap(); rc, t = c.install(); ok('a text without room is left alone', rc == 0 and 'texts found: 5' in t and 'Box 3: Gold 200 (name not shown)' in t, t); c.pick(0, 3); ok('  that box works without a name', c.shows(3) and c.dial() == IDS[:2] + [STD, IDS[3], IDS[4], STD] and c.rows[0][2] == 0x204e126 and c.rows[0][3] == IDS[3]); c.tool('remove'); ok('  every byte back', c.snap() == s0)
    c = Cam('nofile'); f = c.r + '/p/412/maps'; m = open(f).read(); open(f, 'w').write(re.sub(r'.*string_english\.uxc\n', '', m)); rc, t = c.install(); ok('no text file: looks without names', rc == 0 and 'texts found: 0' in t, t); c.pick(0, 2); ok('  look works', c.shows(2) and c.rows[0][:6] == [0x204e126] * 6)
    c = Cam('nostd', std=False); rc, t = c.install(); ok('another style showing: uses the worked-out Standard', rc == 0 and 'worked-out' in t, t); c.pick(0, 1); c.own = LK[0][1]; x = c.pick(0, 0)[0]; ok('  and writes it on leaving', x[1] == '%08x' % LK[0][1][40], x)
    c = Cam('nodev'); c.install(); os.rename(c.dev, c.dev + 'x'); r = subprocess.run(['qemu-arm', '-cpu', 'cortex-a9', '-L', c.r, B + '/test/harness', c.mem, hex(OBJ), c.dev + 'x', '25', '0', '1'], capture_output=True, text=True); ok('core memory cannot be opened: Sony\'s function still runs', 'harness ok' in r.stdout, r.stdout + r.stderr)
def old():
    c = Cam('old'); c.install(); c.put(c.mem, DATA + 80, struct.pack('<I', 4)); c.put(c.mem, CODE + 20, b'\1'); s = c.snap()
    for k in ('install', 'remove'): rc, t = c.install() if k == 'install' else c.tool(k); ok('older version there: %s says what to do' % k, rc == 1 and 'older version' in t and c.snap() == s, t)
def live(name, *sb, pre=()):
    """the menu program keeps running while this checks things"""
    c = Cam(name); c.install(*pre); p = subprocess.Popen(['timeout', '50', 'qemu-arm', '-cpu', 'cortex-a9', '-L', c.r, B + '/test/harness', c.mem, hex(OBJ), c.dev, '25', *map(str, sb)], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    assert any('waiting' in l for l in iter(p.stdout.readline, '')); time.sleep(.7); return c, p
OFF, ON = (6, 6, 2, 4, 4, 1), (2, 2, 2, 4, 2, 1)
DARK = [min(1039, 5 + 11 * i) for i in range(96)]; ONE = [1024, 0, 0, 0, 1024, 0, 0, 0, 1024]
def until(f, sec=5):
    e = time.time() + sec
    while time.time() < e:
        if f(): return True
        time.sleep(.05)
    return False
def wake():
    c, p = live('wake', 0, 4, 99, 150, 0, 2, 99, 40, 0, 0, 99, 70, 0, 1)
    ok('watcher running after the first pick', c.ext()[2] == 1 and c.shows(4) and c.ext()[5] == 1, c.ext()); time.sleep(1.8); ok('look in place: nothing written', c.ext()[7:9] == (0, 0), c.ext())
    c.states(*OFF); time.sleep(.7); c.regs(DARK, ONE); time.sleep(2); ok('while the camera is off it touches nothing', not c.shows(4) and c.ext()[7:9] == (1, 0), c.ext())
    c.states(2, 5, 2, 4, 5, 1); time.sleep(1.5); ok('  nor while it is coming on', c.ext()[8] == 0, c.ext())
    c.states(*ON); a = time.time(); time.sleep(.4); ok('  waits a moment', c.ext()[8] == 0); ok('off and on: look back by itself', until(lambda: c.shows(4)), c.ext()); print('     after %.1f s' % (time.time() - a)); time.sleep(.6)
    ok('  one repair', c.ext()[7:9] == (1, 1), c.ext())
    c.regs(DARK, LK[PICKS[3]][2]); ok('camera sets its own curve at any later time: put right again', until(lambda: c.shows(4), 2) and until(lambda: c.ext()[8] == 2, 1), c.ext())
    c.put(c.dev, S1, bytes.fromhex('00f5a830')); c.regs(DARK, ONE); ok('writer freed at power-on: held again', until(lambda: c.shows(4) and c.held() == [True, True], 3), c.held())
    ok('  next box follows', until(lambda: c.shows(2), 12)); n = c.ext()[8]
    ok('  then a normal style: watcher leaves the camera alone', until(lambda: c.held() == [False, False], 9)); time.sleep(.5); c.states(*OFF); time.sleep(.7); c.regs(DARK, ONE); c.states(*ON); time.sleep(3); ok('  also after off and on', c.get(c.dev, G, 8) == struct.pack('<2I', 5, 16) and c.ext()[8] == n and c.ext()[6] == 0, (c.ext(), n))
    out = p.communicate()[0]; ok('  menu program ends well', 'harness ok' in out and p.returncode == 0, out)
def unload():
    c, p = live('unload', 0, 3, 99, 150); rc, t = c.tool('status'); ok('status while running', 'watcher running' in t and 'Look on now: Gold 200' in t and 'DIFF' not in t, t)
    rc, t = c.tool('remove'); ok('remove ends the watcher first, every byte back', rc == 0 and 'looks removed' in t and c.snap() == c.s0 and p.poll() is None, t); out = p.communicate()[0]; ok('  menu program still fine', 'harness ok' in out and p.returncode == 0, out)
def stuck():
    f = lambda c: c.get(c.mem, CODE, 316) + c.get(c.mem, UI + 0x59e0, 1350)
    c = Cam('stuck'); c.install(); c.put(c.mem, X + 8, struct.pack('<I', 1)); s = f(c); rc, t = c.tool('remove'); ok('watcher does not end: its code is left in place, and said', rc == 1 and 'not fully removed' in t and s == f(c) and c.get(c.mem, SLOT, 4) == struct.pack('<I', OBJ + 0x841711), t)
def refuse(k):
    if k < 0:
        k = -k - 1; c = Cam('fail%d' % k); rc, t = c.install(exe='test/a7boxes-fail%d' % (k + 1)); ok('write %d fails half way: put back' % (k + 1), rc == 1 and 'everything put back' in t and c.snap() == c.s0, t); return
    n, dev, a, b = [('table entry differs', 0, SLOT, b'\1\2\3\4'), ('Sony code differs', 0, OBJ + 0x841712, b'\0'), ('code space in use', 0, OBJ + 0x132aff0, b'\1'), ('look space in use', 0, OBJ + 0x14a9ff0, b'\1'),
        ('menu manager not there', 0, OBJ + 0x14791a8, b'\0\0\0\0'), ('watcher space in use', 0, UI + 0x5ff0, b'\1'), ('libosal_uipc differs', 0, UI + 0x59d0, b'\xee'), ('Recipe Lab look on', 1, S1, b'\x70\x47'), ('core code differs', 1, S2 + 9, b'\0'), ('text function differs', 0, ROWAT + 1, b'\0'), ('menu program differs', 0, 0xbb40, b'\xee'), ('rear dial text differs', 0, DIAL + 0x78 + 8, b'\x27'), ('rear dial record differs', 0, DIAL + 0x78 * 5 + 0x54, b'\1')][k]
    c = Cam('refuse%d' % k); c.put(c.dev if dev else c.mem, a, b); s = c.snap(); rc, t = c.install(); ok('refuses: ' + n, rc == 1 and 'nothing written' in t and c.snap() == s, t)
def foreign():
    c = Cam('foreign'); c.install(); c.put(c.mem, CODE + 40, b'\0\0\0\0'); s = c.snap(); rc, t = c.tool('remove'); ok('remove leaves foreign code alone', rc == 1 and c.snap() == s, t)
def toned(c):             # which toning the camera core's program is set to: None without our code, 0 for none
    w = c.get(c.dev, SEL, 4); assert w[:2] == b'\x4f\xf0' and w[3] == 12 or w == cam[0x365cb0:0x365cb4], w
    p = c.get(c.dev, PACK, 0x44 + 172); o = cam[0x365ba4:0x365c94]
    if p == o: assert w[0] == 0x93; return None
    assert p[4:0x44] == o[4:0x44] and p[:4] != o[:4] and p[0x44:0x48] == b'\x70\x47\x00\xbf'; return 0 if w[0] == 0x93 else w[2] - 0x80
def table(c, photo, n=1, way=0):
    """n rounds of Sony's own table code: how often it built one, and the last table in plain order (dY, dCb, dCr)"""
    r = subprocess.run(['timeout', '30', 'qemu-arm', '-cpu', 'cortex-a9', '-L', c.r, B + '/test/table', c.dev, str(photo), str(n), str(way)], capture_output=True, text=True); assert r.returncode == 0, (r.returncode, r.stdout, r.stderr)
    t = struct.unpack('<405I', c.get(c.dev, LUT + 0x8c4 + 0x654 * photo, 1620)); sg = lambda v: (v & 127) - ((v & 64) << 1); return sum(int(l.split()[1], 16) for l in r.stdout.splitlines()), [[sg(t[ORDER[i]] >> k) for i in range(405)] for k in (16, 8, 0)]
def tones(k):
    if k == 0:
        c = Cam('tone0'); c.put(c.dev, AV, cam); import random; random.seed(4); own = [random.randint(-63, 63) for _ in range(1215)]; c.put(c.dev, AV + 0x9d9172, struct.pack('1215b', *own)); own = [own[:405], own[405:810], own[810:]]
        table(c, 0, 6); ok("Sony's own table first, live view and photo", table(c, 1)[1] == own and table(c, 0, 5)[0] == 0)
        rc, t = c.install(5, 1, 8, 6, 0, 2); ok('looks with toning: installed, none chosen yet', rc == 0 and 'DIFF' not in t and 'Toning: ready, none chosen' in t and toned(c) == 0, t); ok('  tables as before, nothing built anew', table(c, 0, 5) == (0, own) and table(c, 1)[1] == own)
        def want(n, cb, i):
            y, b, r = i // 81, i // 9 % 9, i % 9; return max(-64, min(63, own[1 if cb else 2][i] + (tb[10 * (n - 1) + 2 * y + (not cb)] >> max(abs(b - 4), abs(r - 4)))))
        for box, look in ((1, 5), (4, 6), (3, 8), (2, 1), (3, 8), (5, 0), (1, 5), (0, 0)):
            c.pick(0, box); n = TONE[look]; ok('box %d, %s: toning %d chosen, look there' % (box, LK[look][0], n), toned(c) == n and (not look or c.shows(box)), toned(c))
            w = own if not n else [own[0], [want(n, 1, i) for i in range(405)], [want(n, 0, i) for i in range(405)]]; b, l = table(c, 0, 5); ok("  live view: Sony's code builds it once, all 405 points right", b == 1 and l == w, b); b, l = table(c, 1, 2); ok('  photos too, each time', b == 2 and l == w, b)
            rc, t = c.tool('status'); ok('  reported', ('Toning: ' + (LK[look][0] if n else 'ready, none')) in t and 'DIFF' not in t, t)
        c.pick(0, 3); table(c, 0, 5); low = [own[k // 405][k % 405] * 7 >> 3 for k in range(1215)]; c.put(c.dev, LUT + 0x89c, b'\0'); table(c, 0, 5, 1); a = table(c, 1, 1, 1)[1]
        w = [low[:405], [max(-64, min(63, low[405 + i] + want(3, 1, i) - own[1][i])) if abs(own[1][i]) < 40 else None for i in range(405)]]; ok("  the other way through Sony's code: right too", a[0] == w[0] and all(x is None or x == y for x, y in zip(w[1], a[1])))
        c.pick(0, 3); rc, t = c.tool('remove'); ok("remove with toning on: every byte of the core's program back", rc == 0 and toned(c) is None and c.get(c.dev, AV + 0x365000, 0x2000) == cam[0x365000:0x367000], t); ok("  and Sony's tables", table(c, 1)[1] == own and table(c, 0, 6)[1] == own)
    if k == 1:
        c = Cam('tone1'); c.install(8, 1, 0, 0, 0, 0); c.pick(0, 1); s = c.snap()
        for n, z in ((1, 0), (5, 1), (8, 3), (0, 0)): r, rc, t, x = rawrun(c, n, lambda f: toned(c)); ok('RAW with %s, Velvia box on: its own toning, then Velvia again' % LK[n][0], x == z and rc == 0 and toned(c) == 3 and c.shows(1) and c.snap() == s, (x, t))
        r, rc, t, x = rawrun(c, 5, lambda f: c.pick(0, 2)); ok('  a box without toning picked meanwhile: none', rc == 0 and toned(c) == 0 and c.shows(2), t); c.pick(0, 0); r, rc, t, x = rawrun(c, 6, lambda f: toned(c)); ok('  from a normal style: there, then none', x == 2 and toned(c) == 0 and rc == 0, t)
        c = Cam('tone1b'); r, rc, t, x = rawrun(c, 8, lambda f: toned(c)); ok('RAW with no looks installed: no toning, and said', x is None and 'not in, as no box' in t and rc == 0 and c.snap() == c.s0, t)
    if k == 2:
        for n, w in ((9, 'code'), (50, 'code'), (51, 'address')): c = Cam('tonefail%d' % n); rc, t = c.install(8, 0, 0, 0, 0, 0, exe='test/a7boxes-fail%d' % n); ok('toning in, write %d fails: everything put back' % n, rc == 1 and 'everything put back' in t and c.snap() == c.s0, t)
        for n, a in (('packer', PACK + 9), ('logging function', LOG + 60), ('check', SEL + 1)):
            c = Cam('toneodd'); c.put(c.dev, a, b'\xee'); s = c.snap(); rc, t = c.install(8, 0, 0, 0, 0, 0); ok('refuses: %s altered' % n, rc == 1 and 'nothing written' in t and c.snap() == s, t)
        c = Cam('tone2'); c.install(8, 1, 0, 0, 0, 0); c.pick(0, 1); c.put(c.dev, LOG + 20, b'\xee'); s = c.snap(); rc, t = c.tool('remove'); ok('altered after installing: left alone, and said', rc == 1 and c.snap() == s, t)
        c = Cam('tone2b'); c.install(8, 1, 0, 0, 0, 0); c.pick(0, 1); rc, t = c.install(1, 2, 0, 0, 0, 0); ok('new choice without toning: our code is gone', rc == 0 and toned(c) is None and 'toning code: none' in t, t)
    if k == 3:
        c, p = live('tone3', 0, 1, 99, 130, 0, 2, 99, 40, 0, 0, pre=(8, 1, 0, 0, 0, 0)); ok('running, with toning', toned(c) == 3); c.states(*OFF); time.sleep(.7)
        c.put(c.dev, AV + 0x365000, cam[0x365000:0x367000]); c.put(c.dev, S1, bytes.fromhex('00f5a830')); c.regs(DARK, ONE); time.sleep(1.5); ok("camera off, its program loaded anew: watcher waits", toned(c) is None); c.states(*ON)
        ok('  back on: look back, no toning, nothing written into the core\'s program', until(lambda: c.shows(1), 5) and toned(c) is None, c.ext()); rc, t = c.tool('status'); ok('  reported', 'Toning: gone' in t and 'DIFF' not in t and 'strange 0' in t, t)
        ok('  next box: no toning', until(lambda: c.shows(2), 12) and toned(c) is None); out = p.communicate()[0]; ok('  menu program ends well', 'harness ok' in out and p.returncode == 0, out)
        st = c.get(c.mem, X + 4 * 16 + 6 * 24 + 16, 868); free = next(i for i in range(868) if st[i]); ok('  the watcher had stack to spare', free >= 200, free); print('     %d of 868 bytes never used' % free)
        c.put(c.mem, X + 8, b'\0\0\0\0')          # the menu program has ended here, and its watcher with it
        rc, t = c.tool('install', '8,1,0,0,0,0'); ok('  Install looks again: toning is back', rc == 0 and 'already' not in t and toned(c) == 0 and 'DIFF' not in t, t); c.pick(0, 1); ok('  and works', toned(c) == 3 and c.shows(1)); rc, t = c.tool('install', '8,1,0,0,0,0'); ok('  once more: already installed', 'already' in t, t)
def rawrun(c, n, during=None, exe='assets/a7boxes', stop=True, k=[0], cmd='raw'):
    """develops with look n: returns what the picture processor held once ready, and the report"""
    k[0] += 1; f = os.path.join(c.r, 'go%d' % k[0]); p = subprocess.Popen(['timeout', '50', 'qemu-arm', '-cpu', 'cortex-a9', '-L', c.r, os.path.join(B, exe), cmd, str(n), f, c.r + '/p'], stdout=subprocess.PIPE, text=True)
    t = ''
    for l in iter(p.stdout.readline, ''):
        t += l
        if 'RAW READY' in l: break
    r = (struct.unpack('<96I', c.get(c.dev, G, 384)), struct.unpack('<9I', c.get(c.dev, M, 36)), c.held()); x = during(f) if during and 'RAW READY' in t else None
    if stop: open(f, 'w').close()
    t += p.communicate()[0]; return r, p.returncode, t, x
def isl(r, i): return list(r[0]) == LK[i][1] and [x & 0xffff for x in r[1]] == [x & 0xffff for x in LK[i][2]] and r[2] == [True, True]
def raws(k):
    if k == 0:
        c = Cam('raw0'); c.install(); c.pick(0, 5); s = c.snap(); d = c.get(c.dev, G, 0x300)
        for n in (17, 5, 25): r, rc, t, _ = rawrun(c, n); ok('RAW with box 5 on: %s is there, then box 5 again' % LK[n][0], isl(r, n) and rc == 0 and 'camera is as before' in t and c.shows(5) and c.snap() == s and c.get(c.dev, G, 0x300) == d, t)
        r, rc, t, _ = rawrun(c, 0); ok('RAW without a look: Standard, writers free, then box 5 again', list(r[0]) == c.own and r[2] == [False, False] and rc == 0 and c.shows(5) and c.snap() == s, t)
        def kill(f): c.regs(DARK, ONE); ok('  colours lost meanwhile: put right', until(lambda: list(struct.unpack('<96I', c.get(c.dev, G, 384))) == LK[8][1], 3))
        r, rc, t, _ = rawrun(c, 8, kill); ok('  and all as before', rc == 0 and c.shows(5) and c.snap() == s and 'meanwhile: 0' not in t, t)
        def twice(f): return subprocess.run(['qemu-arm', '-cpu', 'cortex-a9', '-L', c.r, B + '/assets/a7boxes', 'raw', '3', f, c.r + '/p'], capture_output=True, text=True).stdout
        r, rc, t, x = rawrun(c, 9, twice); ok('the same order sent twice: only one works', 'already started' in x and isl(r, 9) and rc == 0 and c.shows(5) and c.snap() == s, (x, t))
        r, rc, t, _ = rawrun(c, 9, exe='test/a7boxes-short', stop=False); ok('the app never answers: put back by itself', rc == 0 and 'did not say' in t and c.shows(5) and c.snap() == s, t)
        for bad in ('26', '', 'x', '-1', '1x', '9999'): rc, t = c.tool('raw', bad, c.r + '/no'); ok('  refuses look "%s"' % bad, rc == 1 and 'nothing changed' in t and c.snap() == s, t)
    if k == 1:
        c = Cam('raw1'); r, rc, t, _ = rawrun(c, 1); ok('RAW with no looks installed', isl(r, 1) and rc == 0 and c.snap() == c.s0 and c.shows(0), t)
        c = Cam('raw1b', std=False); c.install(); s = c.snap(); d = c.get(c.dev, G, 0x300); r, rc, t, _ = rawrun(c, 24); ok('RAW on a normal style: its own colours come back', isl(r, 24) and rc == 0 and c.snap() == s and c.get(c.dev, G, 0x300) == d, t)
        c.pick(0, 1); ok('  picking a box afterwards works', c.shows(1) and c.held() == [True, True]); c.pick(0, 0); ok('  and leaving it', c.held() == [False, False])
        c = Cam('raw1c'); c.put(c.dev, S1, b'\x70\x47'); c.put(c.dev, S2, b'\x70\x47'); s = c.snap(); r, rc, t, _ = rawrun(c, 2); ok('a Recipe Lab look is on: refused', rc == 1 and 'nothing changed' in t and c.snap() == s, t)
        c = Cam('raw1d'); c.install(); c.put(c.mem, CODE + 40, b'\0\0\0\0'); s = c.snap(); r, rc, t, _ = rawrun(c, 2); ok('strange code: refused', rc == 1 and 'READY' not in t and c.snap() == s, t)
    if k == 2:
        c, p = live('raw2', 0, 4, 99, 110); n0 = c.ext()[8]
        def calm(f): time.sleep(2.2); return isl((struct.unpack('<96I', c.get(c.dev, G, 384)), struct.unpack('<9I', c.get(c.dev, M, 36)), c.held()), 5)
        r, rc, t, x = rawrun(c, 5, calm); ok('with the watcher running: it keeps out', isl(r, 5) and x and rc == 0 and 'meanwhile: 0' in t and c.shows(4) and c.ext()[8] == n0, (t, c.ext()))
        c.regs(DARK, ONE); ok('  and works again afterwards', until(lambda: c.shows(4)), c.ext()); out = p.communicate()[0]; ok('  menu program ends well', 'harness ok' in out, out)
    if k == 3:
        for nm, sb, chk in (('another box', (0, 2), lambda c: c.shows(2) and c.held() == [True, True]), ('a normal style', (0, 0), lambda c: c.held() == [False, False])):
            c = Cam('raw3' + nm[0]+nm[2]); c.install(); c.pick(0, 5); r, rc, t, _ = rawrun(c, 9, lambda f: c.pick(*sb)); ok('%s picked in the menu meanwhile: that one stays' % nm, isl(r, 9) and rc == 0 and chk(c), (t, c.held()))
    if k == 4:                # the menu is slow: held still between counting the pick and noting which box it is
        def begun(c, i): c.put(c.dev, S1, b'\x70\x47'); c.put(c.dev, S2, b'\x70\x47'); c.regs(LK[c.want[i - 1]][1], LK[c.want[i - 1]][2]); c.put(c.mem, X, struct.pack('<I', c.ext()[0] + 1))
        def noted(c, i): c.put(c.mem, DATA, struct.pack('<I', i))
        for first in (5, 0):
            def slow(f): begun(c, 2); time.sleep(.5); noted(c, 2)
            c = Cam('raw4%d' % first); c.install(); c.pick(0, first); r, rc, t, _ = rawrun(c, 9, slow); ok('box picked meanwhile, menu slow, %s before: that box stays' % ('box 5' if first else 'a normal style'), isl(r, 9) and rc == 0 and c.shows(2) and c.held() == [True, True], (t, c.held()))
        def two(f): begun(c, 3); noted(c, 3); begun(c, 2); time.sleep(.15); noted(c, 2)
        c = Cam('raw4t'); c.install(); c.pick(0, 5); r, rc, t, _ = rawrun(c, 9, two); ok('two boxes picked meanwhile: the last one stays', rc == 0 and c.shows(2) and c.held() == [True, True], (t, c.held()))
class Pre:
    """the app's side of the preview: a line in a file, with a count that goes up"""
    def __init__(s, c, first=98, exe='assets/a7boxes', k=[0]):
        k[0] += 1; s.c, s.n, s.i, s.go, s.t = c, first, 0, True, ''; s.f = c.r + '/pv%d' % k[0]; s.write()
        s.p = subprocess.Popen(['timeout', '50', 'qemu-arm', '-cpu', 'cortex-a9', '-L', c.r, os.path.join(B, exe), 'preview', s.f, c.r + '/p'], stdout=subprocess.PIPE, text=True)
        threading.Thread(target=s.beat, daemon=True).start(); threading.Thread(target=s.read, daemon=True).start(); until(lambda: 'READY' in s.t or s.p.poll() is not None, 20)
    def write(s):
        with open(s.f, 'r+b' if os.path.exists(s.f) else 'wb') as h: h.write(b'%02d %04d %02d\n' % (s.n, s.i, s.n))
    def beat(s):
        while s.go and s.p.poll() is None: s.i += 1; s.write(); time.sleep(.5)
    def read(s):
        for l in iter(s.p.stdout.readline, ''): s.t += l
        s.done = True
    def want(s, n): k = s.t.count('= SHOWS'); s.n = n; s.write(); return until(lambda: s.t.count('= SHOWS') > k or s.p.poll() is not None, 15)
    def wait(s): r = s.p.wait(30); until(lambda: hasattr(s, 'done'), 5); return r
    def end(s): s.n = 99; s.write(); return s.wait()
def now(c): return struct.unpack('<96I', c.get(c.dev, G, 384)), struct.unpack('<9I', c.get(c.dev, M, 36)), c.held()
def previews(k):
    if k == 0:
        c = Cam('pv0'); c.install(); c.pick(0, 5); s = c.snap(); d = c.get(c.dev, G, 0x300); q = Pre(c); time.sleep(1.5); ok('preview, no look asked for yet: nothing changed', q.p.poll() is None and c.snap() == s and c.get(c.dev, G, 0x300) == d, q.t)
        for n in (5, 17, 25, 1): q.want(n); ok('preview, box 5 on: %s is there' % LK[n][0], isl(now(c), n) and '= SHOWS %d%s\n' % (n, ' without toning' if TONE[n] else '') in q.t, q.t)
        q.want(0); r = now(c); ok("  Sony's own: Standard, writers still held", list(r[0]) == c.own and [x & 0xffff for x in r[1]] == [x & 0xffff for x in LK[0][2]] and r[2] == [True, True], q.t)
        q.want(8); ok('  Velvia without toning in the camera: said', '= SHOWS 8 without toning\n' in q.t and isl(now(c), 8), q.t); c.regs(DARK, ONE); ok('  colours lost meanwhile: put right', until(lambda: isl(now(c), 8), 3))
        c.put(c.dev, S1, bytes.fromhex('00f5a830')); ok('  a writer freed meanwhile: held again', until(lambda: c.held() == [True, True], 3))
        ok('  the same order sent twice: only one works', 'already started' in c.tool('preview', q.f)[1]); rc = q.end(); ok('  the end: box 5 again, every byte as before', rc == 0 and 'camera is as before' in q.t and c.shows(5) and c.snap() == s, q.t)
        q = Pre(c); rc = q.end(); ok('ended before any look: nothing changed', rc == 0 and c.snap() == s and c.get(c.dev, G, 0x300) == d, q.t)
        q = Pre(c); q.want(3); q.go = False; a = time.time(); rc = q.wait(); ok('the app is gone: put back by itself', rc == 0 and 'does not answer' in q.t and c.shows(5) and c.snap() == s, q.t); print('     after %.1f s' % (time.time() - a))
        for t in (b'', b'27 0001 27\n', b'03 0001 04\n', b'3', b'x\n'):
            f = c.r + '/bad'; open(f, 'wb').write(t); rc, o = c.tool('preview', f); ok('  refuses the order %r' % t, rc == 1 and 'nothing changed' in o and c.snap() == s, o)
    if k == 1:
        c = Cam('pv1'); q = Pre(c); q.want(2); ok('preview with no looks installed', isl(now(c), 2), q.t); q.want(0); ok("  Sony's own", c.shows(0)); q.want(9); rc = q.end(); ok('  the end: every byte as before', rc == 0 and c.snap() == c.s0 and c.shows(0), q.t)
        c = Cam('pv1b', std=False); c.install(); s = c.snap(); d = c.get(c.dev, G, 0x300); q = Pre(c); q.want(24); x = isl(now(c), 24); rc = q.end(); ok('preview on another style: its own colours come back', x and rc == 0 and c.snap() == s and c.get(c.dev, G, 0x300) == d, q.t)
        c.pick(0, 1); ok('  picking a box afterwards works', c.shows(1) and c.held() == [True, True]); c.pick(0, 0); ok('  and leaving it', c.held() == [False, False])
        c = Cam('pv1c'); c.put(c.dev, S1, b'\x70\x47'); c.put(c.dev, S2, b'\x70\x47'); s = c.snap(); q = Pre(c); q.n = 2; q.write(); rc = q.wait(); ok('a Recipe Lab look is on: refused', rc == 1 and 'nothing changed' in q.t and c.snap() == s, q.t)
        c = Cam('pv1d'); c.install(); c.put(c.mem, CODE + 40, b'\0\0\0\0'); s = c.snap(); q = Pre(c, 2); rc = q.wait(); ok('strange code: refused', rc == 1 and 'READY' not in q.t and c.snap() == s, q.t)
        c = Cam('pv1e'); c.install(8, 1, 0, 0, 0, 0); c.pick(0, 1); s = c.snap(); q = Pre(c)
        for n, z in ((1, 0), (5, 1), (6, 2), (8, 3), (0, 0)): q.want(n); ok('  toning in the camera: %s has its own' % LK[n][0], toned(c) == z and 'without' not in q.t, q.t)
        rc = q.end(); ok('  the end: Velvia again, with toning', rc == 0 and toned(c) == 3 and c.shows(1) and c.snap() == s, q.t)
    if k == 2:
        for nm, sb, chk in (('another box', (0, 2), lambda c: c.shows(2) and c.held() == [True, True]), ('a normal style', (0, 0), lambda c: c.held() == [False, False])):
            c = Cam('pv2' + nm[0] + nm[2]); c.install(); c.pick(0, 5); q = Pre(c); q.want(9); c.pick(*sb); rc = q.wait(); ok('%s picked in the menu during the preview: that one stays' % nm, rc == 0 and 'picked in the menu' in q.t and chk(c), (q.t, c.held()))
        c = Cam('pv2w'); c.install(); s = c.snap(); c.states(*OFF); c.regs(DARK, ONE); q = Pre(c); q.n = 3; q.write(); time.sleep(1.5); ok('camera just coming on, colours not set yet: preview waits', 'SHOWS' not in q.t and c.get(c.dev, G, 8) == struct.pack('<2I', 5, 16), q.t)
        c.states(*ON); c.regs(c.own, LK[0][2]); ok('  then the look is there', until(lambda: isl(now(c), 3), 8), q.t); rc = q.end(); ok('  the end', rc == 0 and c.shows(0) and c.held() == [False, False], q.t)
def recheck():
    c = Cam('re'); rc, t = c.tool('recheck'); ok('recheck with no looks: the report', rc == 0 and 'not installed' in t and '\n  menu language english\n' in t and c.snap() == c.s0, t)
    c.install(); c.pick(0, 4); s = c.snap(); rc, t = c.tool('recheck'); ok('  with a look on', rc == 0 and 'Look on now: Nineties' in t and c.snap() == s, t)
    c.states(*OFF); p = subprocess.Popen(['timeout', '50', 'qemu-arm', '-cpu', 'cortex-a9', '-L', c.r, B + '/assets/a7boxes', 'recheck', c.r + '/p'], stdout=subprocess.PIPE, text=True); time.sleep(2.5); ok('camera coming on: it waits', p.poll() is None)
    c.states(2, 5, 2, 4, 5, 1); time.sleep(1.5); ok('  still', p.poll() is None); c.states(*ON); t = p.communicate(timeout=20)[0]; ok('  then the report', p.returncode == 0 and 'Look on now: Nineties' in t and 'FAIL' not in t, t)
    c.states(*OFF); rc, t = c.tool('recheck'); ok('  it never comes on: said, nothing read', rc == 1 and 'still coming on' in t and 'matrix now' not in t, t)
def preoff(k):
    """the camera is switched off during the preview, at different moments. From then on nothing may touch the picture processor until it is on again"""
    look, when = k < 6, k % 6; nm = '%s, %s' % ('box 4 on' if look else 'a normal style', ('look shown', 'look just asked for', '50 ms after asking', '150 ms after asking', 'preview just ended', '50 ms after the end')[when])
    if look: c, p = live('po%d' % k, 0, 4, 99, 200)
    else: c = Cam('po%d' % k); c.install()
    q = Pre(c); q.want(5)
    if 1 <= when <= 3: q.n = 9; q.write(); time.sleep((0, .05, .15)[when - 1])
    if when >= 4: q.n = 99; q.write(); time.sleep(.05 * (when - 4))
    c.states(*OFF); rc = q.wait(); ok('switched off (%s): the preview lets go' % nm, rc == 0 and 'camera is as before' in q.t, q.t)
    ok('  the look given back, or the writers free', struct.unpack('<I', c.get(c.mem, DATA, 4))[0] == (4 if look else 0) and c.held() == [look, look], (q.t, c.held())); c.regs(DARK, ONE); time.sleep(1.2); ok('  nothing written while off', c.get(c.dev, G, 8) == struct.pack('<2I', 5, 16))
    c.states(*ON)
    if look: ok('  on again: box 4 comes back by itself', until(lambda: c.shows(4) and c.held() == [True, True], 6), c.ext()); out = p.communicate()[0]; ok('  menu program ends well', 'harness ok' in out, out)
    else: time.sleep(2); ok('  on again: the camera is free to set its own colours', c.held() == [False, False] and c.get(c.dev, G, 8) == struct.pack('<2I', 5, 16))
def pairs(k):
    fn = lambda c: c.get(c.mem, FN, 28); P0 = mpr[0x6f6:0x712]; P1 = P0[:6] + b'\x76' + P0[7:]; assert P0[6] == 0x74
    pair = lambda c, n, *a, **kw: rawrun(c, n, *a, cmd='pair', **kw)
    if k == 0:
        c = Cam('pair0'); c.install(); c.pick(0, 5); s = c.snap()
        r, rc, t, x = pair(c, 8, lambda f: fn(c)); ok('RAW & JPEG: look there and RAW first, then all as before', isl(r, 8) and x == P1 and rc == 0 and 'camera is as before' in t and 'as Sony made it' in t and c.shows(5) and c.snap() == s, t)
        r, rc, t, x = rawrun(c, 8, lambda f: fn(c)); ok('a photo with only a RAW: the player is left alone', isl(r, 8) and x == P0 and rc == 0 and c.snap() == s, t)
        r, rc, t, x = pair(c, 0, lambda f: fn(c)); ok('RAW & JPEG without a look', x == P1 and rc == 0 and c.shows(5) and c.snap() == s, t)
        r, rc, t, x = pair(c, 8, lambda f: fn(c), exe='test/a7boxes-short', stop=False); ok('the app never answers: player put back by itself', x == P1 and rc == 0 and 'did not say' in t and c.shows(5) and c.snap() == s, t)
        r, rc, t, x = pair(c, 8, lambda f: c.pick(0, 2), stop=False); ok('a box picked in the menu meanwhile: player put back', rc == 0 and fn(c) == P0 and c.shows(2), t)
        def twice(f): return c.tool('pair', '3', f)[1]
        r, rc, t, x = pair(c, 9, twice); ok('the same order sent twice: only one works', 'already started' in x and isl(r, 9) and rc == 0 and fn(c) == P0, (x, t))
    if k == 1:
        c = Cam('pair1'); r, rc, t, x = pair(c, 1, lambda f: fn(c)); ok('RAW & JPEG with no looks installed', isl(r, 1) and x == P1 and rc == 0 and c.snap() == c.s0 and c.shows(0), t)
        r, rc, t, _ = pair(c, 1, exe='test/a7boxes-fail1'); ok('the player cannot be changed: said, all as before', rc == 1 and 'READY' not in t and 'could not be put on' in t and c.snap() == c.s0 and c.shows(0), t)
        r, rc, t, _ = pair(c, 1, exe='test/a7boxes-fail2'); ok('putting it back fails once: tried again', rc == 0 and 'camera is as before' in t and c.snap() == c.s0, t)
        r, rc, t, _ = pair(c, 1, lambda f: c.put(c.mem, FN + 9, b'\xee')); ok('it cannot be checked at the end: said, look taken off, the byte is Sony\'s', rc == 1 and 'still takes the RAW first: take the battery out' in t and 'camera is as before' not in t and fn(c)[6] == 0x74 and c.shows(0) and c.held() == [False, False], t)
        s = c.snap(); r, rc, t, _ = pair(c, 1); ok('player not as expected: refused', rc == 1 and 'nothing changed' in t and 'READY' not in t and c.snap() == s, t)
        r, rc, t, _ = rawrun(c, 1); ok('  photos with only a RAW still work', isl(r, 1) and rc == 0 and c.snap() == s, t)
        c = Cam('pair1b'); m = open(c.r + '/p/412/maps').read(); open(c.r + '/p/412/maps', 'w').write(m.replace('/libmpr.so', '/libother.so')); r, rc, t, _ = pair(c, 1); ok('player not found: refused', rc == 1 and 'nothing changed' in t and c.snap() == c.s0, t)
    if k == 2:                # the tool is killed with the player changed
        for i, cmd in enumerate(('raw', 'pair')):
            c = Cam('pair2%d' % i); c.put(c.mem, FN + 6, b'\x76'); rc, t = c.tool('status'); ok('left changed: the report says so', 'still takes the RAW first' in t and fn(c) == P1, t)
            r, rc, t, x = rawrun(c, 2, lambda f: fn(c), cmd=cmd); ok('  the next "%s" puts it back' % cmd, isl(r, 2) and x == (P0, P1)[i] and rc == 0 and c.snap() == c.s0, t)
langs = sorted(UXC); assert len(langs) == 33
if sys.argv[9:] in (['tones'], ['preview']):
    with cf.ThreadPoolExecutor(8) as p:
        for f in [p.submit(tones, k) for k in range(4)] if sys.argv[9] == 'tones' else [p.submit(preoff, k) for k in range(12)] + [p.submit(previews, k) for k in range(3)]: f.result()
    sys.exit()
with cf.ThreadPoolExecutor(min(20, max(12, os.cpu_count()))) as p:
    for f in [p.submit(x) for x in (wake, unload, main, picks, scroll, names, change, stuck, foreign, old, recheck)] + [p.submit(looks, k) for k in range(5)] + [p.submit(raws, k) for k in range(5)] + [p.submit(tones, k) for k in range(4)] + [p.submit(preoff, k) for k in range(12)] + [p.submit(previews, k) for k in range(3)] + [p.submit(pairs, k) for k in range(3)] + [p.submit(refuse, k) for k in [*range(13), *(-n for n in (1, 2, 3, 4, 8, 9, 10, 14, 15))]] + [p.submit(language, l) for l in langs]: f.result()
print('ALL PASS')
