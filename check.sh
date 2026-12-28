#!/bin/bash
# Build the app and run all tests. Run on Linux or in WSL: bash check.sh   (needs setup.sh once)
cd "$(dirname "$0")"; L=$(mktemp -d); trap 'rm -rf "$L"' EXIT
bash build.sh > "$L/build" 2>&1; r=$?; grep -E "signature|2.3.7|error|a7boxes.apk|too big|HOOK_LEN|watcher|forbidden|grain" "$L/build"
[ $r = 0 ] || { tail -5 "$L/build"; echo "BUILD FAILED"; exit 1; }
for t in ui raw lang test; do { bash test/$t.sh > "$L/$t" 2>&1; echo $? > "$L/$t.exit"; } & done; wait
bash test/grain.sh > "$L/grain" 2>&1; echo $? > "$L/grain.exit"
for t in ui raw lang test grain; do cat "$L/$t"; [ "$(cat "$L/$t.exit")" = 0 ] || { echo "test/$t.sh FAILED"; r=1; }; done
echo "$(cat "$L"/{ui,raw,lang,test,grain} | grep -c ^PASS) checks passed"; [ $r = 0 ] && echo "ALL PASS"; exit $r
