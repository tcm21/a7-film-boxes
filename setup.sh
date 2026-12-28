#!/bin/bash
# Once per clone, on Ubuntu (also in WSL), as a normal user or root: bash setup.sh [Sony's updater Update_ILCE7V320.exe]
# Installs the build tools if they are missing and takes the firmware files the build needs out of the updater. The updater is read, never run.
set -euo pipefail
cd "$(dirname "$0")"; SRC=$PWD; export PATH=$HOME/.local/bin:$PATH
miss=; for c in clang ld.lld llvm-objcopy qemu-arm javac aapt apksigner zipalign dalvik-exchange; do command -v $c >/dev/null || miss="$miss $c"; done
[ -f /usr/lib/android-sdk/platforms/android-23/android.jar ] || miss="$miss android.jar"
if [ -n "$miss" ]; then
  echo "installing the build tools, missing:$miss"
  command -v apt-get >/dev/null || { echo "error: this installs packages with apt-get only. Install the missing tools yourself, then run it again"; exit 1; }
  AS=; if [ "$(id -u)" != 0 ]; then command -v sudo >/dev/null || { echo "error: sudo is missing; run this once as root"; exit 1; }; AS=sudo; fi
  $AS env DEBIAN_FRONTEND=noninteractive apt-get install --no-install-recommends -y clang lld llvm qemu-user openjdk-17-jdk-headless aapt apksigner zipalign dalvik-exchange libandroid-23-java > /dev/null
fi
V=$HOME/a7venv
if ! "$V/bin/python" -I -c 'import elftools, yaml, Cryptodome' 2>/dev/null; then
  command -v uv >/dev/null || { echo "error: uv is missing, see https://docs.astral.sh/uv/"; exit 1; }
  [ -d "$V" ] || uv venv -q "$V"
  VIRTUAL_ENV=$V uv pip install -q pyelftools==0.33 pyyaml==6.0.5 pycryptodomex==3.24.2
fi
good(){ [ -d firmware ] && (cd firmware && sha256sum --quiet -c ../firmware.sha256) >/dev/null 2>&1; }
if good; then echo "firmware files: already there"; else
  U=${1:-firmware/Update_ILCE7V320.exe}
  [ -f "$U" ] || { echo "error: give the path of Sony's updater for ILCE-7 3.20: bash setup.sh <Update_ILCE7V320.exe>"; exit 1; }
  W=$(mktemp -d -p /var/tmp); trap 'rm -rf "$W"' EXIT          # needs about 2 GB for a short time
  "$V/bin/python" -I tools/cut_dat.py "$U" "$W/fw.dat"
  # fwtool may stop at a part it does not know; the checksums below decide
  PYTHONDONTWRITEBYTECODE=1 "$V/bin/python" third_party/fwtool.py/fwtool.py unpack -f "$W/fw.dat" -o "$W/u" > "$W/log" 2>&1 || true
  D=$W/u/firmware.tar_unpacked/0700_part_image/dev; N=$D/nflasha15_unpacked_unpacked
  [ -d "$N" ] || { tail -5 "$W/log"; echo "error: could not unpack"; exit 1; }
  mkdir -p firmware/{lib,bin,share/app,fonts}
  cp "$N"/lib/{libObj,libptp,libmprdummy,CautionConfig,viewUnified2,libosal_uipc,libmpr}.so firmware/lib/
  cp "$N/bin/im.elf" firmware/bin/; cp "$N"/share/app/string_*.uxc firmware/share/app/; cp "$D/nflasha3_unpacked_unpacked/av-cam.bin" firmware/
  cp "$D"/nflasha16_unpacked_unpacked/fonts/{UniversOTS-SJ,HeiseiKakuGothW5-SJ}.ttf firmware/fonts/     # the letters of the app's menus, for the tests
  good || { echo "error: the files are not those of ILCE-7 firmware 3.20"; exit 1; }
  echo "firmware files: ok"
fi
echo "ready: bash check.sh"
