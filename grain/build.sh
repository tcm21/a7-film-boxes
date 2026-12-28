#!/bin/bash
# The grain part: the tool a7grain and the grain file, put into <build folder>/assets. Called by build.sh: bash grain/build.sh <build folder>
set -euo pipefail
cd "$(dirname "$0")"; SRC=$PWD; LIB=$SRC/../firmware/lib; A=$1; B=$A/grain; rm -rf "$B"; mkdir -p "$B"/{native,test}; cd "$B"
cp "$SRC"/native/* "$SRC"/../native/common.h native/
sed -i 's/"cmnFnWrapper.so" };/"cmnFnWrapper.so", "libmpr.so" };/; s/FNW, NL };/FNW, MPR, NL };/' native/common.h; [ $(grep -cE 'libmpr.so" };|MPR, NL };' native/common.h) = 2 ]
~/a7venv/bin/python -I "$SRC/../tools/gen_expect.py" "$LIB" native/expect.h; ~/a7venv/bin/python -I "$SRC/gen_expect.py" "$LIB" native/expect_note.h
# every look has its grain here, and the app's list (Grain.java) says the same
python3 -I - "$SRC/native/lookgrain.h" "$SRC/../src/com/a7boxes" <<'P'
import re, sys
g = dict((n, int(l)) for n, l in re.findall(r'\{ "([^"]+)", (\d+), \{ 0 \} \}', open(sys.argv[1]).read()))
n = re.findall(r'"([^"]*)"', re.search(r'NAMES = \{(.*?)\};', open(sys.argv[2] + '/Looks.java').read()).group(1))
l = [int(x) for x in re.search(r'LEVEL = \{([\d, ]+)\}', open(sys.argv[2] + '/Grain.java').read()).group(1).split(',')]
if set(n[1:]) != set(g) or l != [0] + [g[x] for x in n[1:]]: sys.exit('error: the looks and their grain do not agree: lookgrain.h, Looks.java, Grain.java')
print('grain of', len(g), 'looks')
P
T="--target=armv7a-none-linux-gnueabi -march=armv7-a -mfloat-abi=soft"
CF="$T -mfpu=none -mno-unaligned-access -Os -ffreestanding -fno-builtin -fno-stack-protector -fno-unwind-tables -fno-asynchronous-unwind-tables -Wall -Wextra -Werror"
# the hook in the menu program: code only, it finds its data through its first word
clang $CF -mthumb -fPIC -fvisibility=hidden -Wno-unused-parameter -c -o native/save.o native/save.c
ld.lld -T native/save.ld --no-undefined -e 0 -o native/save.elf native/save.o; llvm-objcopy -O binary -j .text native/save.elf native/save.bin
if llvm-readelf -SW native/save.elf | grep -E '\.(data|bss|got|rodata)'; then echo "error: the hook must be code only"; exit 1; fi
hs(){ llvm-nm native/save.elf | awk -v n=$1 '$3==n{print "0x"$1}'; }; [ $(($(hs wdata))) = 0 ] && [ $(($(hs worig))) = 4 ]
{ echo "#define HOOK_LEN $(stat -c %s native/save.bin)u"; echo "#define OFF_IN ($(hs save_in)u & ~1u)"
  echo "static const unsigned char HOOK[] = {$(od -An -v -tu1 native/save.bin | tr -s ' \n' ',' | sed 's/^,//;s/,$//')};"; } > native/payload.h
# the grain code: one block, no addresses inside. The grain file is this code and the texture
engine(){ # engine <extra flags> <name>
 clang $T -mtune=cortex-a5 -mfpu=none -mno-unaligned-access -O2 -marm -ffreestanding -fno-builtin -fno-stack-protector -fno-unwind-tables -fno-asynchronous-unwind-tables -Wall -Wextra -Wno-misleading-indentation -Wno-unused-function -Wno-unused-parameter -Werror -fPIC -fvisibility=hidden $1 -Inative -c -o $2.o native/engine.c
 ld.lld -T native/engine.ld --no-undefined -o $2.elf $2.o; llvm-objcopy -O binary -j .text $2.elf $2.bin
 if llvm-readelf -SW $2.elf | grep -E ' \.(got|rel)'; then echo "error: the grain code must not need fixing up"; exit 1; fi
 [ $((0x$(llvm-nm $2.elf | awk '$3=="first"{print $1}'))) = 0 ]
 python3 -I - $2.bin "$SRC/texture.bin" $((0x$(llvm-nm $2.elf | awk '$3=="bss_end"{print $1}'))) $2.pack $2.h <<'P'
import sys, array
c, f = (open(x, 'rb').read() for x in sys.argv[1:3]); c += bytes(-len(c) % 4096); f += bytes(-len(f) % 4); a = b = 0
for w in array.array('I', c + f): a += w; b += a
open(sys.argv[4], 'wb').write(c + f); open(sys.argv[5], 'w').write('#define E_CODE %du\n#define E_ALL %du\n#define E_TILE %du\n#define E_SUM { %#xu, %#xu }\n' % (len(c), int(sys.argv[3]), len(f), a & 0xffffffff, b & 0xffffffff)); print('grain code', len(c), 'memory', sys.argv[3], 'texture', len(f))
P
}
engine "" native/engine; cp native/engine.pack "$A/assets/grain.bin"; cp native/engine.h native/engine_info.h
L="-marm -fno-pic -static -nostdlib -fuse-ld=lld -Wl,--build-id=none,-z,max-page-size=4096"
clang $CF $L -o "$A/assets/a7grain" native/a7grain.c; echo "grain hook $(stat -c %s native/save.bin) of 3328 bytes"
for n in 1 2 3; do clang $CF $L -DFAIL_AT=$n -o test/a7grain-fail$n native/a7grain.c; done
for v in NOMEM SLOW STUCK; do mkdir -p test/$v; cp native/{a7grain.c,common.h,data.h,lookgrain.h,expect.h,expect_note.h,payload.h} test/$v/; engine -DT_$v test/$v/engine > /dev/null; cp test/$v/engine.h test/$v/engine_info.h; mv test/$v/engine.pack test/$v/grain.bin; clang $CF $L -o test/$v/a7grain test/$v/a7grain.c; done
if llvm-objdump -d "$A/assets/a7grain" native/save.elf native/engine.elf | grep -E '\b(udiv|sdiv|v(ld|st)[1-4]|vmov|vdup)\b|\bq[0-9]+\b'; then echo "error: forbidden instructions"; exit 1; fi
