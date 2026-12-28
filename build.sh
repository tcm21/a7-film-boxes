#!/bin/bash
# Builds a7boxes.apk. Run on Linux or in WSL: bash build.sh   (needs setup.sh once)
set -euo pipefail
cd "$(dirname "$0")"; SRC=$PWD
LIB=$SRC/firmware/lib; [ -f "$LIB/libObj.so" ] || { echo "error: no firmware files; run setup.sh first"; exit 1; }
B=${A7BOXES_BUILD:-$HOME/a7boxes-build}; rm -rf "$B"; mkdir -p "$B"/{gen,classes,apk/lib/armeabi,assets,native}; cd "$B"
cp "$SRC"/native/* native/
~/a7venv/bin/python -I "$SRC/tools/gen_expect.py" "$LIB" native/expect.h
T="--target=armv7a-none-linux-gnueabi -march=armv7-a -mfloat-abi=soft"
CF="$T -mfpu=none -mno-unaligned-access -Os -ffreestanding -fno-builtin -fno-stack-protector -fno-unwind-tables -fno-asynchronous-unwind-tables -Wall -Wextra -Werror"
clang $T -c -o native/hook.o native/hook.S
if llvm-readelf -r native/hook.o | grep -q R_ARM; then echo "hook code is not position independent"; exit 1; fi
llvm-objcopy -O binary -j .text native/hook.o native/hook.bin
[ $(stat -c %s native/hook.bin) -le 320 ] || { echo "hook code too big for its space"; exit 1; }
sym(){ llvm-nm native/hook.o | awk -v n=$1 '$3==n{print "0x"$1}'; }
{ echo "#define HOOK_LEN $(stat -c %s native/hook.bin)u"; echo "#define OFF_H3C $(sym h3c)u"; echo "#define IM_OFF 0xbb30u"
  echo "static const unsigned char IMCODE[] = {$(od -An -v -tu1 -j $((0x3b30)) -N 96 "$LIB/../bin/im.elf" | tr -s ' \n' ',' | sed 's/^,//;s/,$//')};"; echo "#define OFF_ROWNAME $(sym rowname)u"
  echo "static const unsigned char ROWFN[] = {$(od -An -v -tu1 -j $((0x869832)) -N 120 "$LIB/libObj.so" | tr -s ' \n' ',' | sed 's/^,//;s/,$//')};"
  echo "static const unsigned char DIALREC[] = {$(od -An -v -tu1 -j $((0x136668)) -N 720 "$LIB/CautionConfig.so" | tr -s ' \n' ',' | sed 's/^,//;s/,$//')};"
  echo "#define PICK_OFF 0x3216f6u"; echo "static const unsigned char PICKFN[] = {$(od -An -v -tu1 -j $((0x3216f6)) -N 28 "$LIB/libmpr.so" | tr -s ' \n' ',' | sed 's/^,//;s/,$//')};"
  echo "static const unsigned char HOOK[] = {$(od -An -v -tu1 native/hook.bin | tr -s ' \n' ',' | sed 's/^,//;s/,$//')};"; } > native/payload.h
# split toning: code for the camera core, in the place of its logging function
defs=$(sed -n 's/^#define \(NTONE\|TONEBYTES\) \(.*\)/#define \1 \2/p' native/looks.h); { echo "$defs"; cat "$SRC/native/tone.S"; } > native/tone.S
clang $T -c -o native/tone.o native/tone.S
if llvm-readelf -r native/tone.o | grep -q R_ARM; then echo "toning code is not position independent"; exit 1; fi
llvm-objcopy -O binary -j .text native/tone.o native/tone.bin
tsym(){ llvm-nm native/tone.o | awk -v n=$1 '$3==n{print "0x"$1}'; }
TS=$(($(tsym tone_end))); [ $TS -le 172 ] || { echo "toning code too big: $TS"; exit 1; }; echo "toning $TS of 172 bytes"
av(){ echo "static const unsigned char $1[] = {$(od -An -v -tu1 -j $(($2)) -N $3 "$LIB/../av-cam.bin" | tr -s ' \n' ',' | sed 's/^,//;s/,$//')};"; }
# how Sony's two colour writers begin
by(){ od -An -v -tu1 -j $(($1)) -N 32 "$LIB/../av-cam.bin" | tr -s ' \n' ',' | sed 's/^,//;s/,$//'; }
echo "static const unsigned char SIG[2][32] = { {$(by 0x5f09a0)}, {$(by 0x5f0b6c)} };" >> native/payload.h
{ av PACKFN 0x365ba4 64; av LOGFN 0x365be8 172; av CHECKFN 0x365c94 48; echo "#define OFF_PACK $(tsym pack)u"
  echo "static const unsigned char TONECODE[] = {$(od -An -v -tu1 -N 172 native/tone.bin | tr -s ' \n' ',' | sed 's/^,//;s/,$//')};"; } >> native/payload.h
# the watcher: libosal_uipc.so's last code page is empty from 0x59dc on
clang $CF -mthumb -fPIC -fvisibility=hidden -c -o native/watch.o native/watch.c
ld.lld --build-id=none --no-rosegment -T "$SRC/native/watch.ld" -o native/watch.elf native/watch.o
llvm-objcopy -O binary -j .text native/watch.elf native/watch.bin
if llvm-readelf -S native/watch.elf | grep -E ' \.(data|bss|rodata|got)'; then echo "watcher has data of its own"; exit 1; fi
WS=$(stat -c %s native/watch.bin); [ $WS -le 1568 ] || { echo "watcher too big: $WS"; exit 1; }; echo "watcher $WS bytes"
{ echo "#define WATCH_OFF 0x59e0u"; echo "#define WATCH_END 0x6000u"; echo "#define WATCH_LEN ${WS}u"; echo "#define OFF_W3C 8u"
  echo "static const unsigned char UIPC_TAIL[] = {$(od -An -v -tu1 -j $((0x59b0)) -N 48 "$LIB/libosal_uipc.so" | tr -s ' \n' ',' | sed 's/^,//;s/,$//')};"
  echo "static const unsigned char WATCH[] = {$(od -An -v -tu1 native/watch.bin | tr -s ' \n' ',' | sed 's/^,//;s/,$//')};"; } >> native/payload.h
bash "$SRC/grain/build.sh" "$B"
L="-marm -fno-pic -static -nostdlib -fuse-ld=lld -Wl,--build-id=none,-z,max-page-size=4096"
clang $CF $L -o assets/a7boxes native/a7boxes.c
mkdir -p test; for n in 1 2 3 4 8 9 10 14 15 50 51; do clang $CF $L -DFAIL_AT=$n -o test/a7boxes-fail$n native/a7boxes.c; done
clang $CF $L -DRAW_WAIT=20 -o test/a7boxes-short native/a7boxes.c
echo 'void*dlopen(const char*a,int b){return 0;}void*dlsym(void*a,const char*b){return 0;}' > native/stub.c
clang $T -w -shared -nostdlib -fuse-ld=lld -Wl,-soname,libdl.so -o libdl.so native/stub.c
clang $CF -marm -fPIC -fvisibility=hidden -DJNI_NAME=Java_com_a7boxes_BoxesActivity_nativeExec -shared -nostdlib -fuse-ld=lld -Wl,--build-id=none,--hash-style=sysv,-z,max-page-size=4096,-z,norelro,-z,lazy,--no-rosegment,-soname,liba7bridge.so -o apk/lib/armeabi/liba7bridge.so native/bridge.c native/settings.c libdl.so
llvm-nm -D apk/lib/armeabi/liba7bridge.so | grep -c -E ' T Java_com_a7boxes_(BoxesActivity_nativeExec|BoxSettings_nativeSetting)' | grep -qx 2
if llvm-objdump -d assets/a7boxes native/hook.o native/tone.o native/watch.elf apk/lib/armeabi/liba7bridge.so | grep -E '\b(udiv|sdiv|v(ld|st)[1-4]|vmov|vdup)\b|\bq[0-9]+\b'; then echo "forbidden instructions"; exit 1; fi
JAR=/usr/lib/android-sdk/platforms/android-23/android.jar
aapt package -f -m -M "$SRC/AndroidManifest.xml" -S "$SRC/res" -A assets -0 bin -I $JAR -J gen -F app.apk
javac -nowarn -Xlint:-options -encoding UTF-8 -source 8 -target 8 -bootclasspath $JAR -d classes $(find "$SRC/src" gen -name '*.java')
dalvik-exchange --dex --output=apk/classes.dex classes
(cd apk && aapt add ../app.apk classes.dex lib/armeabi/liba7bridge.so >/dev/null)
zipalign -f -p 4 app.apk al.apk
KS=$HOME/.a7probe.keystore
[ -f "$KS" ] || keytool -genkeypair -keystore "$KS" -storepass android -keypass android -alias a7 -keyalg RSA -keysize 2048 -validity 10000 -dname "CN=A7 Probe" 2>/dev/null
apksigner sign --ks "$KS" --ks-pass pass:android --key-pass pass:android --min-sdk-version 9 --max-sdk-version 30 --v1-signing-enabled true --v2-signing-enabled false --v3-signing-enabled false --out a7boxes.apk al.apk
apksigner verify --min-sdk-version 9 --max-sdk-version 23 a7boxes.apk && echo "signature ok"
python3 -I -c "import zipfile; assert zipfile.ZipFile('a7boxes.apk').getinfo('assets/grain.bin').compress_type == 0; print('grain stored as it is')"      # the camera reads it straight from the app
~/a7venv/bin/python -I "$SRC/tools/apicheck.py" a7boxes.apk "$SRC/tools/api-ok.txt"
mkdir -p "$SRC/out"; cp a7boxes.apk "$SRC/out/"; cat native/payload.h | head -3; ls -l a7boxes.apk assets/a7boxes; sha256sum a7boxes.apk
