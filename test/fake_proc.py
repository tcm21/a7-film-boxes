#!/usr/bin/env python3
"""Lay the A7 firmware libraries out like the camera's loader in <out dir>/good/proc. fake_proc.py <lib dir> <out dir>"""
import sys, os, struct, shutil
from elftools.elf.elffile import ELFFile
D, W = sys.argv[1:3]
W = os.path.join(W, 'good'); shutil.rmtree(W, ignore_errors=True); P = W + '/proc/412'; os.makedirs(P); os.makedirs(W + '/proc/77'); os.makedirs(W + '/proc/self')
BASE = {'libObj.so': 0x41000000, 'libptp.so': 0x40800000, 'libmprdummy.so': 0x40700000, 'CautionConfig.so': 0x43000000, 'viewUnified2.so': 0x44000000}
mem = open(P + '/mem', 'w+b'); maps = ['00008000-0000c000 r-xp 00000000 1f:0f 11         /usr/kanji/bin/im.elf', '00014000-00054000 rw-p 00000000 00:00 0          [heap]']
mem.seek(0x8000); mem.write(b'\x7fELF'); mem.seek(0x14000); mem.write(bytes(0x40000))
up = lambda x: (x + 4095) & ~4095
def put(a, b): mem.seek(a); mem.write(b)
def body_at(a): mem.seek(a); return mem.read(4)
def w32(a, v): put(a, struct.pack('<I', v & 0xffffffff))
for f, base in BASE.items():
    d = open(os.path.join(D, f), 'rb').read(); e = ELFFile(open(os.path.join(D, f), 'rb'))
    for s in e.iter_segments():
        if s['p_type'] != 'PT_LOAD': continue
        v, o, fz, mz = s['p_vaddr'], s['p_offset'], s['p_filesz'], s['p_memsz']; lo, end = v & ~4095, up(v + mz); fo = o - (v - lo)
        body = bytearray(d[fo:fo + up(v + fz) - lo]); body += bytes(end - lo - len(body))
        for i in range(v + fz - lo, v + mz - lo): body[i] = 0           # .bss; later file bytes stay, as on the A6000
        put(base + lo, body); perm = 'rw-p' if s['p_flags'] & 2 else 'r-xp'
        maps.append('%08x-%08x %s %08x 1f:0f 22         /usr/lib/%s' % (base + lo, base + up(v + fz), perm, fo, f))
        if up(v + fz) < end: maps.append('%08x-%08x rw-p 00000000 00:00 0 ' % (base + up(v + fz), base + end))
        if not s['p_flags'] & 2: maps.append('%08x-%08x ---p %08x 1f:0f 22         /usr/lib/%s' % (base + end, base + end + 0x1000, end, f))
    if f == 'libObj.so':
        dyn = {t.entry.d_tag: t.entry.d_val for t in e.get_section_by_name('.dynamic').iter_tags()}
        n = 0; syms = e.get_section_by_name('.dynsym')
        for sec in e.iter_sections():
            if sec['sh_type'] != 'SHT_REL': continue
            for r in sec.iter_relocations():
                if r['r_info_type'] == 23 and (0x1384f00 <= r['r_offset'] < 0x1385100 or r['r_offset'] == 0x13e6eec):
                    mem.seek(base + r['r_offset']); v = struct.unpack('<I', mem.read(4))[0]; w32(base + r['r_offset'], v + base); n += 1
                elif r['r_info_type'] == 2 and 0x1384f00 <= r['r_offset'] < 0x1385100:      # filled in by symbol name
                    y = syms.get_symbol(r['r_info_sym'])
                    if y['st_shndx'] != 'SHN_UNDEF': w32(base + r['r_offset'], base + y['st_value'] + struct.unpack('<I', body_at(base + r['r_offset']))[0]); n += 1
        mem.seek(base + 0x13e6eec); ins = struct.unpack('<I', mem.read(4))[0]
        print('relocated', n, 'instance at %#x' % ins)
        if not base <= ins < base + 0x14aa000: sys.exit('instance slot has another relocation type')
        w32(ins, base + 0x1384fa8); w32(0x20010, base + 0x1384fa8)
mem.close()
open(P + '/maps', 'w').write('\n'.join(maps) + '\n'); open(P + '/cmdline', 'wb').write(b'/usr/bin/im.elf\0'); open(W + '/proc/77/cmdline', 'wb').write(b'im.elf\0helper\0'); open(W + '/proc/77/maps', 'w').write(maps[0] + '\n')
