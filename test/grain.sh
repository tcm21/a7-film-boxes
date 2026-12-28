#!/bin/bash
# The grain part: tool, hook and grain code on copies of the camera's memory, alone and together with the looks. Run on Linux or in WSL after build.sh, not at the
# same time as test.sh. Names of tests: only those.
set -e
T=$(cd "$(dirname "$0")"; pwd); G=$T/../grain/test; B=${A7BOXES_BUILD:-$HOME/a7boxes-build}; W=$(mktemp -d /var/tmp/a7k.XXXX); trap 'rm -rf "$W"' EXIT; F=$(cd "$T/../firmware"; pwd); N=$B/grain/test
A="--target=armv7a-none-linux-gnueabi -march=armv7-a -mfloat-abi=soft -marm -ffreestanding -fno-builtin -w -static -nostdlib -fuse-ld=lld -fno-unwind-tables"
~/a7venv/bin/python -I "$T/fake_proc.py" "$F/lib" "$N/mem"
clang $A -O1 -I "$B/grain/native" -o "$N/harness" "$G/harness.c"
clang $A -O2 -fno-stack-protector -mno-unaligned-access -I "$B/grain/native" -o "$N/grainjpg" "$G/grainjpg.c"
clang $A -O1 -Wl,--image-base=0x200000 -o "$B/test/harness" "$T/harness.c"
mkdir -p "$W/p" "$W/j"; javac -nowarn -Xlint:none -d "$W/j" "$G/Pics.java"; java -Djava.awt.headless=true -cp "$W/j" Pics "$T/../grain/texture.bin" "$W/p"
go(){ mkdir -p "$W/$1"; timeout 110 python3 -B "$G/$2" "${@:3}" > "$W/$1.log" 2>&1; echo "exit $?" >> "$W/$1.log"; }
arg(){ echo "$B" "$N/mem" "$W/$1" "$F/lib/libmpr.so" "$F/lib/libObj.so" "$T/../grain/texture.bin" "$W/p"; }
if [ $# != 0 ]; then go x test_grain.py $(arg x) "$@"; else
 go 1 test_grain.py $(arg 1) main fails edge burst r1 r2 r3 refuse & go 2 test_grain.py $(arg 2) damaged unusual memory variants badfile & wait
 go 3 test_grain.py $(arg 3) looks nobox onoff moved moved2 & go 4 with_boxes.py "$T/test_boxes.py" "$B" "$N/mem" "$W/4" "$F/av-cam.bin" "$F/share/app" "$F/lib/libosal_uipc.so" "$F/bin/im.elf" "$F/lib/libmpr.so" -- $(arg 4) & wait
fi
bad=0; for l in "$W"/*.log; do grep -a ^PASS "$l" || true; grep -aq "^ALL PASS" "$l" && grep -aq "^exit 0" "$l" || { bad=1; grep -av ^PASS "$l" | cut -c1-1500 | tail -8; }; done; exit $bad
