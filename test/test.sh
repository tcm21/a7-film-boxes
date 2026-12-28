#!/bin/bash
# Run on Linux or in WSL after build.sh. Lays out the camera's memory from the firmware files, then tests the installer on copies of it.
set -e
T=$(cd "$(dirname "$0")"; pwd); B=${A7BOXES_BUILD:-$HOME/a7boxes-build}
# a short path: the tool has room for 64 letters of <work dir>/<copy>/p/<pid>/<file>, plenty for the camera's /proc
W=$(mktemp -d /var/tmp/a7b.XXXX); trap 'rm -rf "$W"' EXIT
F=$(cd "$T/../firmware"; pwd)
~/a7venv/bin/python -I "$T/fake_proc.py" "$F/lib" "$B/test/mem"
clang --target=armv7a-none-linux-gnueabi -march=armv7-a -mfloat-abi=soft -marm -O1 -Wl,--image-base=0x200000 -ffreestanding -fno-builtin -w -static -nostdlib -fuse-ld=lld -fno-unwind-tables -o "$B/test/harness" "$T/harness.c"
clang --target=armv7a-none-linux-gnueabi -march=armv7-a -mfloat-abi=soft -marm -Os -ffreestanding -fno-builtin -w -static -nostdlib -fuse-ld=lld -fno-unwind-tables -o "$B/test/settings" "$T/settings_test.c" "$T/../native/settings.c"
timeout 20 qemu-arm -cpu cortex-a9 "$B/test/settings"
clang --target=armv7a-none-linux-gnueabi -march=armv7-a -mfloat-abi=soft -marm -Os -I"$B/native" -ffreestanding -fno-builtin -w -static -nostdlib -fuse-ld=lld -fno-unwind-tables -o "$B/test/player" "$T/player.c"
timeout 20 qemu-arm -cpu cortex-a9 "$B/test/player"
clang --target=armv7a-none-linux-gnueabi -march=armv7-a -mfloat-abi=soft -marm -O1 -ffreestanding -fno-builtin -w -static -nostdlib -fuse-ld=lld -fno-unwind-tables -o "$B/test/table" "$T/table.c"
timeout 110 python3 -I "$T/test_boxes.py" "$B" "$B/test/mem" "$W" "$F/av-cam.bin" "$F/share/app" "$F/lib/libosal_uipc.so" "$F/bin/im.elf" "$F/lib/libmpr.so" "$@"      # "tones" or "preview": only these
