"""Cut FirmwareData .dat out of a Sony updater .exe (read as data, never run). usage: cut_dat.py u.exe out.dat"""
import struct, sys
d = open(sys.argv[1], 'rb').read()
off = d.index(b'\x89UFU\r\n\x1a\n')
i = d.find('FirmwareData_'.encode('utf-16-le'))
size = struct.unpack('<I', d[i - 4:i])[0] if i > 4 else len(d) - off
open(sys.argv[2], 'wb').write(d[off:off + size]); print(hex(off), size)
