#!/usr/bin/env python3
"""A7 Film Boxes' two tools, for the looks and for the grain, in one memory: installed in both orders, a look picked by Film Boxes' own code, a photo saved with its grain,
both removed in both orders. Reads boxes/test/test_boxes.py for its copy of the camera; changes nothing there.
with_boxes.py <test_boxes.py> <its 8 arguments> -- <the arguments of test_grain.py>"""
import sys, os, struct, concurrent.futures as cf
cut = sys.argv.index('--'); mine, theirs = sys.argv[cut + 1:], sys.argv[1:cut]
sys.argv = ['x'] + mine; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); import test_grain as g
b = {'__name__': 'boxes'}; sys.argv = theirs; src = open(theirs[0]).read(); i = src.index('\ndef main():'); exec(src[:i], b)
def both(name):
    """Film Boxes' copy of the camera, with what the grain tool looks at added"""
    c = b['Cam'](name); s = g.Cam.__new__(g.Cam); s.r, s.mem, s.exe, s.limit = c.r, c.mem, 'assets', 60000; s.file = os.path.join(g.B, 'a7boxes.apk'); s.skip = str(g.start(s.file)); s.short = '/tmp/a7kb-' + name
    if os.path.lexists(s.short): os.remove(s.short)
    os.symlink(s.file, s.short); open(s.r + '/proc/meminfo', 'w').write(g.GOOD)
    s.libmpr()
    s.put(g.SLOT, struct.pack('<I', g.OBJ + 0x18f378)); c.s0 = c.snap(); s.s0 = s.snap(); return c, s
N = {n: k for k, (n, _, _) in enumerate(b['LK'])}
SETS = ((('Portra 400', '2', ', level 2,'), ('Velvia 50', '0', ''), ('Tri-X 400', '8', ', level 8,')), (('Kodachrome 64', '2', ', level 2,'), ('CineStill 800T', '8', ', level 8,'), ('Nineties', '4', ', level 4,')))
def go(order, which):
    c, s = both('wb%d%d' % (order, which)); S = SETS[which]; T = '%d/%d ' % (order, which); ok = lambda n, x, i='': g.ok(T + n, x, i)
    def boxes(): rc, t = c.install(*[N[n] for n, _, _ in S], 0, 0, 0); ok('Film Boxes installed', rc == 0 and 'looks installed' in t and 'DIFF' not in t, t)
    def grain(): rc, t = s.tool('looks'); ok('grain with the looks', rc == 0 and 'hook installed' in t and 'WITH THE LOOKS' in t, t)
    for f in ((boxes, grain), (grain, boxes))[order]: f()
    for box, (n, level, text) in list(enumerate(S, 1)) + [(0, ('', '0', ''))]:
        c.pick(0, box); ok('look %s shows' % (n or 'Standard'), c.shows(box) if box else c.held() == [False, False]); before = c.snap()
        heap = s.get(0x18000, 0x4000), s.get(0x32000, 0xc000); s.put(g.DATA + 20, bytes(4)); s.put(g.DATA + 52, bytes(4))       # each photo here is a new program: no notes, no grain code; its stack lies where the module list is
        ok('  photo', *s.run('n', out='o%d' % box)); rc, t = s.tool('status'); s.put(0x18000, heap[0]); s.put(0x32000, heap[1])
        ok('  its grain', 'level %s, seed' % level in t and (text in t) and (not n or ', %s,' % n in t) and 'DIFF' not in t, t[:1500]); ok('  exact', g.check(s, t, {1: 0}) == (level != '0')); ok('  Film Boxes as before', c.snap() == before)
        ok('  look found in the photo', 'look: box %d, from the photo' % box in t, t[:1500])
        was = (box + 1) % 4; n, level, text = (S + (('', '0', ''),))[was - 1]; s.put(g.DATA + 20, bytes(4)); s.put(g.DATA + 52, bytes(4))        # the box was changed before the photo is saved
        ok('  photo from box %d, saved with box %d on' % (was, box), *s.run('T%dn' % was, out='c%d' % box)); rc, t = s.tool('status'); s.put(0x18000, heap[0]); s.put(0x32000, heap[1])
        ok('  the photo\'s own grain', 'level %s, seed' % level in t and text in t and (not n or ', %s,' % n in t) and 'look: box %d, from the photo' % was in t and 'menu when saved: %d' % box in t, t[:1500]); ok('  exact', g.check(s, t, {1: 0}) == (level != '0')); ok('  Film Boxes as before', c.snap() == before)
    rc, t = c.tool('status'); ok('Film Boxes whole', rc == 0 and 'Looks: INSTALLED' in t and 'DIFF' not in t, t)
    def out1(): rc, t = c.tool('remove'); ok('Film Boxes removed', rc == 0 and 'looks removed' in t, t)
    def out2(): rc, t = s.tool('remove'); ok('grain removed', rc == 0 and 'hook removed' in t, t)
    for f in ((out1, out2), (out2, out1))[order ^ which]: f()
    ok('every byte back', c.snap() == c.s0 and s.snap() == s.s0)
with cf.ThreadPoolExecutor(4) as ex: bad = [str(f.exception())[:2500] for f in [ex.submit(go, o, w) for o in (0, 1) for w in (0, 1)] if f.exception()]
print('\n'.join(bad) if bad else 'ALL PASS'); sys.exit(bool(bad))
