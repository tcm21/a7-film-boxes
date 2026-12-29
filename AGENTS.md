# Rules for coding agents

A7 Film Boxes: film looks in the Style Boxes of a Sony ILCE-7 on firmware 3.20. Read `README.md` first (how it is used), then `DEVELOPERS.md` (how it works and what is not known).
Paths here are from the root of this repository.

## Build and test

On Ubuntu, or in WSL. From Windows: `wsl -- bash check.sh` in this folder.

```
bash setup.sh <Update_ILCE7V320.exe>   # once per clone: build tools, and firmware/ from Sony's updater
bash check.sh                          # build and run all tests; ends with ALL PASS
bash build.sh                          # build only
```

- **The build and tests must work from a fresh clone** plus `setup.sh`. Outside the repository they use only the
  tools `setup.sh` installs, `~/a7venv` and the signing key `~/.a7probe.keystore`.
- A new firmware file the build needs goes into the copy step of `setup.sh` and into `firmware.sha256`.
- `grain/texture.bin` is written by `grain/mktile.py`; which look has which grain stands in
  `grain/native/lookgrain.h` and in `Grain.java`; the build checks that they agree with `Looks.java`.
- `third_party/` is other people's code: do not edit it.
- `native/looks.h` and `Looks.java` were written by a script that needs other projects and is not here. Do not edit them by hand.
- Run `check.sh` before every commit that changes code. The PC tests do not show that something works on the camera: say which of the two was done.
- The build makes a signing key if there is none. An app signed with another key may not install over the one on the camera, so do not
  delete or replace `~/.a7probe.keystore`.

## Build output

- **Built apps go to `out/` only,** never next to the source. `build.sh` writes `out/a7boxes.apk`; intermediate files stay in `~/a7boxes-build`.
  A second checkout (git worktree) needs its own: `A7BOXES_BUILD=~/a7boxes-build-2 bash check.sh`. Two builds in one folder break each other's tests.
- **Never commit `out/`, `firmware/`, an APK, a signing key or Sony's updater.** The first three contain Sony's code.
- Do not delete or overwrite `out/a7boxes-<version>.apk`: these are the versions to go back to, and git does not have them.
  For a new version, copy `out/a7boxes.apk` to that name.

## Git

Do not push unless the user asks. Never publish a built app, also not as a GitHub release: it contains Sony's code.
