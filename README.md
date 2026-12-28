# A7 Film Boxes

Film looks in the **Style Boxes** of Sony's Creative Style menu, for the **ILCE-7 on firmware 3.20**. Choose in the app which of 25 looks
goes in which of the six boxes, install, then pick looks from MENU, Fn or a custom button. The names show in every menu language.

The app can also **develop a RAW** already on the card with any of these looks, and save it as a new JPEG.

![The 25 looks on the same drawn scene, each with its name](images/looks.png)

*The 25 looks on a drawn scene, worked out on a PC from the real look tables, without grain and split toning. These are not photos from the camera.*

> **Unofficial, and at your own risk.** Not made or supported by Sony. It does not change the firmware. Taking the battery out for a minute
> clears the looks and the app's code from the camera's memory. **The Style Box settings that Install changes stay changed;** the old values are in the report on the
> card. It has been tried on one camera only: an ILCE-7 with firmware 3.20. It is not for any other model or version.

**There is no app to download here.** The built app contains pieces of Sony's firmware, so it must not be shared. [Build it](#build-and-test) with your own
copy of Sony's updater, then install `out/a7boxes.apk` with [Sony-PMCA-RE](https://github.com/ma1co/Sony-PMCA-RE).

**Try the looks and see how it works:** [how-it-works.html](how-it-works.html) is an interactive page. GitHub shows only its source, so download it and open it in a browser.

**Already using Recipe Lab?** See [which of the two suits you](#film-boxes-or-recipe-lab).

**What it does**, all tried on the camera:

- The looks and their names show in all six boxes, in the menu and on the rear dial, and the look comes back after off/on.
- [Film grain](#film-grain) to match each look, and split toning for Kodachrome 64, Ektachrome and Velvia 50.
- See-through menus over live view and over the photo, in English, Japanese or Vietnamese, after the camera's menu.

**Not checked:** only Portra 400, Reggie Portra, Gold 200, Nineties and Teal Orange have been measured in photos, each closest to its own look, and the toning of the
three looks above. The other looks have not been compared with how they should come out,
and no look has been checked in video.

**Power save:** once any app, or Sony's Application List, has been opened, the camera stays awake until the battery has been out. Film Boxes is not the cause ([what is known](#power-save)). Switch the camera off by hand.

The app starts with this choice:

| Box | Look | Sharpness the app sets |
|---|---|---|
| 1 | Portra 400 | -1 |
| 2 | Reggie Portra | -2 |
| 3 | Gold 200 | 0 |
| 4 | Nineties | 0 |
| 5 | Teal Orange | 0 |
| 6 | Sony's own | left alone |

If the camera freezes or acts oddly: take the battery out for a minute. That clears the looks and the app's code from the memory. Do not install again; look at the reports in `A7BOXES` on the card.

## Film Boxes or Recipe Lab?

[Recipe Lab](https://github.com/voxivoid/recipe-lab-sony-pmca) is the well-known app for looks on these cameras, and this project learned from it. **For most people it is the better
start:** it is ready to download, runs on many models, and has far more looks.

**Film Boxes is worth the extra work if you have an ILCE-7 on firmware 3.20 and want to:**

- **Change looks without opening an app.** Six looks sit in Sony's own Creative Style menu under their names, so MENU, Fn, a custom button or the rear dial switches them.
  In Recipe Lab you open the app to change the look.
- **Have film grain in the JPEG,** added by the camera while it saves the photo. Recipe Lab offers grain in its phone app.
- **Get a tone curve and colours made for each look.** Most Recipe Lab recipes are built from the camera's own settings, such as Creative Style, saturation and white balance, and its author
  calls them approximations. Film Boxes writes each look's curve and colour matrix to the picture processor, the way Recipe Lab does for its picture profiles, and adds
  split toning to three looks.
- **Develop a RAW in the camera** with another look, after the photo was taken. Recipe Lab does that on the phone.

| | Film Boxes | Recipe Lab 1.17.3 |
|---|---|---|
| Cameras | ILCE-7, firmware 3.20 only | many models with PlayMemories apps |
| Getting it | build it yourself | download |
| Looks | 25, six at a time in the menu | 76, all in the app |
| Changing the look | Sony's menu, Fn, custom button, rear dial | in the app |
| Your own looks | no | yes, and you can share them |
| Film grain in the camera | yes | no, in the phone app |
| Develop a RAW | in the camera | in the phone app |
| Video | not checked | yes, also S-Log2, S-Log3 and HLG |
| Photos to the phone | no | yes, over Wi-Fi |
| After the battery was out | choose Install again | ordinary recipes stay; for a picture profile, open the app |
| Languages | English, Japanese, Vietnamese | these, Chinese and Korean |
| Tried by | one person, on one camera | many users |

**Why does Recipe Lab work on many cameras, and Film Boxes on one?**

- **Recipe Lab's ordinary recipes use the camera's normal settings,** such as Creative Style and white balance. Apps can change these in much the same way on every camera that
  runs PlayMemories apps, without knowing where anything sits in a camera's memory.
- **Film Boxes changes Sony's own code in memory,** at exact addresses. These differ between models and can move between firmware versions, and a wrong one could freeze the
  camera. So it compares the memory with firmware 3.20 first, and writes nothing if it does not match.
- **Recipe Lab's picture profiles** also write to memory, and they too work only on the models and firmware versions added one by one.

Another camera would need its own firmware unpacked, every address found again, the free memory checked, and tests on a real one. That is the price of having the looks in
Sony's own menu.

Neither Film Boxes nor Recipe Lab changes the RAW file or the camera's firmware. **Use one at a time:** [why](#good-to-know).

## Film grain

Each look brings its own grain. **Set Quality to RAW & JPEG, Extra Fine or Fine:** the grain is added to the JPEG while the camera saves it, so with RAW alone there is none. RAW files, live view and photos made with **Develop a RAW** have none.

- Row **Grain** on the start page: "With the looks" (from the start) or "Off". Centre changes it, at once if looks are installed.
- **Install** puts in the looks, then the grain. If only the grain fails, the looks stay and the app says why. **Remove looks** takes the grain out first.
- **After every update of the app, choose Install once more:** the camera reads the grain (0.6 MB) straight from the app, and has to be told its new place. The app says so.
- A photo with grain takes about 3 to 4 s to save. If anything is not as expected, the camera's own photo is saved; **Check** gives the reason for each of the last 14 photos.

| Grain | Looks |
|---|---|
| strong | Reggie Superia, CineStill 800T, Vision3 250D, Coral Haze, Tri-X 400 |
| medium | Ultramax 400, Superia 400, Nineties, Bleach Bypass, Aerochrome, HP5 Plus, Ortho |
| light | Portra 400, Reggie Portra, Gold 200, Kodachrome 64, Ektachrome, Ektar 100, Pro 400H, Classic Neg, Teal Orange, Acros Red |
| none | Velvia 50, Rose Matte, Cold Static |

How it works: `grain/`. The tool `a7grain` puts a hook at the menu program's function that hands a photo to the card (spare bytes in `libptp.so` and `libmprdummy.so`, one pointer
in `libObj.so`; the looks use other places). The hook finds the look in the photo's own data, loads the grain code and its texture from the app, adds the grain on four threads in memory of
its own, and gives Sony a copy of the photo's record that points there.

## Prepare the camera (once)

1. If you use Recipe Lab: store **FACTORY (ST)**. This turns off its look and its white balance shift.
2. Turn **DRO off** by hand, because FACTORY sets it to Auto. Picture Effect off. Mode dial on P, A, S or M.
3. Choose the normal **Standard** style, leave the menu, and half-press the shutter once.

**Install resets the boxes for you:** every box with a look becomes Standard, contrast 0, saturation 0, with the look's sharpness,
each time you install. The old values are in the report on the card. If one of these boxes is in use, the style the camera is running is set too.

## Develop a RAW

Makes a new JPEG from a RAW on the card, with any of the 25 looks. The RAW is not changed, and no looks need to be installed.

The menus lie over the photo:

| Choose a look | Centre develops it | Save it as a new JPEG |
|---|---|---|
| ![A photo with the list of looks over it, Gold 200 marked](images/raw-looks.png) | ![The same photo developed with Gold 200, not saved yet](images/raw-developed.png) | ![Save as JPEG says Saved, as photo 100-00008](images/raw-saved.png) |

1. **Photo** (the row with the file name): right or centre opens the list of every shot with a RAW, newest first. The photo itself is only loaded once centre takes it; left keeps the photo you had.
2. **Look:** right or centre opens the looks. Centre develops the photo with that look and shows it; nothing is saved yet. The list stays open to try another.
3. **Left** goes to **Save as JPEG**. Centre saves exactly the picture shown, and tells its photo number.
4. **Hold the shutter half-pressed** to see the photo without the menus.

Up/down and all dials move. Another look or photo, or MENU, drops a picture that is not saved. MENU then leaves the page. "Sony's own" is Sony's normal Standard.

**Split toning** (Kodachrome 64, Ektachrome, Velvia 50) is only in the developed photo if a look with toning is installed in one of the boxes. Otherwise the photo gets the look without it,
and the report on the card says so, as does the page.

**Where the new JPEGs are:** in the same folder as your photos (`DCIM\100MSDCF`), with the next free number, and in the camera's playback. They keep
the RAW's date, so in date view they stand next to the RAW, not at the end.

**RAW & JPEG photos** work too. By itself the camera would give the app the JPEG, without the look. While such a photo is developed, the app makes
Sony's player take the RAW, by one byte in its memory, and puts it back before anything is saved: [RAW-JPEG.md](RAW-JPEG.md). Photos with only a RAW never use this.

**Upright photos:** the camera saves the new JPEG as the sensor saw it, marked "level", so it would lie on its side. The app then gives it the
RAW's mark, with the function behind Sony's own Rotate.

If the app says "It lies on its side", or a photo is turned wrongly, the report is `A7BOXES\RAW.TXT`.

Do not switch the camera off while it says "Developing" or "Saving". If "Developing" lasts more than 2 minutes, take the battery out for a minute, then
choose **Install** again; do the same at once if the app says "Take the battery out". If the app stops half way, the camera's own look and
player come back by themselves after a minute. The look's sharpness is not applied when developing.

## Install and choose looks

| Six boxes | Pick a look: the picture shows it | Install, then pick your box in Creative Style |
|---|---|---|
| ![Choose looks: six boxes with their looks, and Install](images/choose-boxes.png) | ![The list of looks for box 2, with Kodachrome 64 chosen and shown on the picture](images/choose-list.png) | ![The Install row says Installed](images/choose-installed.png) |

*The app's own menus, drawn on a PC over the same scene. On the camera, live view is behind them.*

1. Install `out/a7boxes.apk` and open the app. Live view stays behind the menus; up/down and all dials move.
2. **Choose looks**, go to a box; right or centre opens the list of looks and shows the box's look on the picture. **Centre** on a look puts it in the box and shows it.
   Velvia 50, Kodachrome 64 and Ektachrome show their toning only if one of them is installed.
3. Hold the shutter half-pressed to see the picture without the menus. Left goes back to the boxes. A star marks a box that is not installed yet. **Install** is the last row.
4. MENU goes back and quits. Then pick your box once in Creative Style: after installing, no look is on until you do.
5. Scroll through all boxes: each should show its own name at once, and Standard should still say "Standard".
6. With the rear dial set to Creative Style, turn it through the boxes: the same names, and the picture follows.

After a language change the report may say "first failed read": the old names' place is gone, which is harmless.

After a battery change, open the app and choose **Choose looks**, then **Install**. The app remembers your choice.

## Good to know

- **Develop a RAW, how it works:** Sony's player develops with the curve and matrix that are in the picture processor. The tool (`a7boxes raw N file`)
  tells the watcher that no look is on, writes look N, and puts everything back when the app creates the file, or after 60 seconds.
- **The preview** comes from Sony's JPEG maker as a stream (`MemoryInputStream`). Its `mark(n)` makes n the end of the data (`libStillPlayHAL.so`,
  `0xd2d4`), and Android calls `mark(1024)` before decoding, so a buffer stands in between. Never give this stream to Android directly.
- **RAW & JPEG:** `decodeImage` hands the camera's daemon only the photo, the size and the colour space (`libScalarDaemon.so`, `0x11e7e8`). So by itself such a photo is developed
  from its JPEG, without the look. Lower down, `libmpr.so` picks
  the JPEG before the RAW; `a7boxes pair` changes that for a moment: [RAW-JPEG.md](RAW-JPEG.md).
- **Marking upright photos:** `AvindexStore.Images.Media.rotateImage(resolver, uri, id, n)` adds a turn to the EXIF mark, main picture and thumbnail;
  n = 0, 1, 2 is 90, 180, 270 to the right (Sony's table: `libmpr.so`, `0x69e8a4`).
- If a style is picked in the menu meanwhile, that one stays: the tool waits until the menu has noted the pick, up to 2 seconds, and looks
  again afterwards.
- **Do not store looks in Recipe Lab while this is installed.** Both hold the same two colour functions. Store FACTORY there first.
- The look stays on if you turn the mode dial to a scene or auto mode while a box is chosen. Choose a normal style first.
- Names show only on boxes set to Standard. They keep their film names in every language.
- After changing the menu language, choose **Install** once more. Until then the boxes show Sony's names, and a wrong text may
  show for a moment when the page first opens. The same goes for the first click of the rear dial.
- The Quick Navi screen keeps its own list of texts, so it probably still says "Standard" for every box. Not checked on the camera.
- After installing a new choice, pick your box again: the look that was on is taken off first.
- The same look may be in two boxes, for example with different sharpness.

## How it works

The details, for developers. For a picture of it, open [how-it-works.html](how-it-works.html) in a browser.

`native/hook.S` (316 of 320 bytes) replaces one address in the menu's function table, the one the Style Log used. When a box with a look
is picked it holds the camera core's two colour writers, writes the look's curve and matrix, lets Sony's function run, and writes
the look again, in case a camera write was already under way. That is what Recipe Lab does, but from inside the menu. Leaving
writes Standard, frees the writers, and lets the camera set its own colours.

- The matrix is worked out on Standard's own matrix, as read from this camera three times in two lights. The look's exact
  warmth is part of it, so no white balance step is needed.
- **Names:** the menu gives its label a text number, and a label given the same number again is not redrawn. Boxes set to Standard all
  have Standard's number, so changing
  the text behind that number is not enough: the name would stay until the menu is opened again. Instead, one instruction at the end of `CmnMenuTableUtil::getStringResId` (libObj `+0x8698a0`) is changed: rows of boxes set to
  Standard, known by their icons (`0x205c869` to `0x205c86e`), get numbers of their own, whose texts are the looks' names. Sony's
  "Standard" and "Style Box" stay as they are.
- <a id="how-the-rear-dial-gets-its-names"></a>**Rear dial:** its display (`ViewTriDial`, `viewUnified7.so` `+0x1d1b0`) does not use `getStringResId`. It asks the setting's own
  record for its text: `cmnViewSettingPropertyListCreativeStyleCstandardBox_1` to `_6` in `CautionConfig.so` (`+0x136668`, 0x78 bytes each; the text's
  number at `+8`). The installer puts the look's number there for each box with a look. After a language change the watcher's code
  puts Standard's number back at the next pick. The dial sets the style through the same function as the menu (`+0x1d25c`), so the look follows.
- **Languages:** the camera loads one text file, for the menu language. All 33 have the same 4178 numbers, at different places. Old
  style names have room for only 3 letters in some languages, so the app uses six help texts that no program file mentions and
  that have room for 27 letters or more everywhere (`0x204e96b, e96d, f22c, f63a, f66e, f686`). The installer
  finds them by number, notes what stood there, and puts it back on removal.
- **Box settings:** the app writes the four one-byte settings the menu itself keeps for each box: style `0x0107075b + box`, contrast
  `0x01070a0e + box`, saturation `0x01070a14 + box`, sharpness `0x01070a1a + box`, by message to the camera's settings service,
  as Recipe Lab's helper does. It writes nothing if any value is out of range or protected. The copies used by mode dial 1 and 2 are not touched.
- **Choice of looks:** the installer holds all 25 and copies the six chosen ones into the camera's memory. A box without a look is left to Sony.
- **Off/on:** the picture processor forgets the look, and the held writers keep the camera from loading its own colours, so without help the
  picture would stay dark (identity matrix, start-up curve) until another style is picked. The menu's style function is not called at power-on, and the
  camera's start-up event only comes when an app opens. `native/watch.c` (1556 of 1568 free bytes in `libosal_uipc.so`, which the menu
  program always has loaded) is a thread in the menu program that puts the look back.
  - Twice a second, while a look is on, it checks the picture processor and writes the look if it is gone.
    It leaves the picture processor alone while the camera is going off or coming on: the menu program (`im.elf`) keeps a list of its
    modules at `0x154e0` with a state each (2 on, 3 to 6 not on), and the watcher waits while more are off than when the look was picked.
    The look is back about 1.3 s after the modules are on, in the PC test.
  - Looking for a jump between Linux's two clocks instead does not work on the camera. Probable cause, not proven: Linux's clock does not move over Sony's kind of sleep.
- **Split toning** (`native/tone.S`): Sony's camera core has a table of colour changes by brightness and colour, and builds it for live view and for
  each photo. Our code adds the look's blue and red steps while Sony's code builds it, so Sony's own table stays in it.
  - It stands in the place of a logging function next to that code (`+0x365be8`, 172 bytes; only called when a debug setting is on), and the function that
    packs one point (`+0x365ba4`) leads to it. Both are put in only if a chosen look has toning.
  - One instruction (`+0x365cb0`) says which toning. Sony's code takes a new value there for a changed setting and builds live view's table once more, so
    nothing is built all the time. The menu hook writes it before the look; without a look, Sony's instruction is back.
  - Full strength on greys, half at each colour step away from them. The table's effect is stronger on strong colours, and the same step
    everywhere would have moved those further off than no toning.
  - The code goes in and out only while installing or removing, with a pause for the camera to forget old copies of the program. If it is ever gone, the looks
    go on without toning, the report says "Toning: gone", and **Install** puts it back.
  - **In a developed RAW** the toning is asked for if a box has a look with it. Whether Sony's player uses it is not known.
- **Not known:** whether checking all the time is harmless in long use. Reasons to
  think it is: Recipe Lab does the same every 2 s for 2 minutes, and our app has read and written there with no live picture on.
  The report lists the module states ("states now"), the watcher's rounds and its repairs.
- Rejected: placing the looks in the camera core's free space. That belongs to a block that is probably copied again at start-up.

## Menus over the picture

**A look on the live picture** (`a7boxes preview <file>`, `Preview.java`). Installing takes several seconds, and the camera's shell may drop a command while another runs.
So one command runs as long as Choose looks is open:

- The app writes the wanted look's number to a file, and the tool reads it about every 50 ms. On the camera a new look took 0.20 to 0.30 s, the first one after opening 0.5 to 1.7 s.
- The app also changes a counter in the file every second. If it stands still for 5 seconds, the app is gone and the tool puts everything back.
- **Order at the end:** the tool puts back what was on and reports its end, and only then does the app put the camera's running style back. While the colour
  writers are held, the camera cannot load its own colours. Install, Check, Remove and Develop a RAW also wait for that end.
- **Camera going off or coming on:** the tool checks the module list before each write and then leaves the picture processor alone. After coming back, the app runs `recheck`: the status,
  but only once the list has stood still for a second.
- The app sets the running style to Standard only if no box's look is on. One that is on runs on Standard anyway.
- **If the tool itself is killed** with a look on the picture, nobody puts it back, and photos may be dark after off/on. Pick a box, or take the battery out for a minute.

**The camera belongs to one at a time.** The app lets it go whenever the tool runs, except for `preview`, and for Develop a RAW; live view is black meanwhile. Each new opening needs
a new screen surface: a used one is refused, however long you wait (`LiveView.java`).

**Keys of the ILCE-7:** the dial around the direction buttons sends 635 (clockwise) and 634, the front and rear dials 525/526 and 528/529. The shutter pressed fully does nothing,
on purpose: over a live picture, "OK" on it would be a trap.

**Android 2.3.7 only.** The build uses a newer Android library, so a newer function such as `View.setAlpha` would build and then crash on the camera. See-through is done with
colours, and `tools/apicheck.py` checks the rest.

**Thumbnails** come from the RAW files themselves (`Thumbs.java`). Reading the 1616 x 1080 picture for each one, about 400 KB, would be slow.

### Power save

**Not caused by Film Boxes, and not solved.** Seen on the camera:

- It goes to sleep only if the battery was out and no app has been opened since. Otherwise it stays awake, also with the app closed.
- Another app (Memory Tweaks) does the same, and so does just opening Sony's Application List.

**Not known:** why, and whether the camera never sleeps or only much later (30 minutes was not tried).
A guess: Sony's `ScalarALauncher` sends `APO/SPECIAL` when the Application List opens, and that or something else stays on afterwards.

An app tells the camera whether auto power-off may come with the message `com.android.server.DAConnectionManagerService.apo`: `APO/NORMAL`, `APO/SPECIAL` (Sony's menus and
playback) or `APO/NO`. Film Boxes sends `NORMAL`, and `NO` while it works. That makes no difference.

In the firmware, `libandroid_servers.so` (`0xe60c`) sends the timer a "stop" for `NO` and a "start" for anything else, then the word itself to the menu program's screen behind
apps (`SCALARBASE` in `libObj.so`, `0x505580`), as event 9 `NO`, 10 `NORMAL`, 11 `SPECIAL` or 12 `OPERATION`. What that screen does with it was not found.

## Languages of the app

English, Japanese and Vietnamese (`Lang.java`, `TextEn.java`, `TextJa.java`, `TextVi.java`); any other menu language gives English.

- **Two ways to know the language, and both are needed.** Android names the menu's language rightly for Japanese, German and English, but says English for a Vietnamese
  menu (seen on the camera). So the tool also reports which text file the menu has loaded, and its answer wins. The app remembers it for the next start.
- **No font in the app.** The camera's own have every letter needed: Univers the Vietnamese ones, Heisei Kaku Gothic the Japanese ones. Seen on the camera.
- **Reports on the card stay English.** Their character set has no Japanese and lacks most Vietnamese letters, which would become "?".
- **New texts:** whole sentences with places for values, in all three tables. Vietnamese with ready-made letters (Unicode NFC), as Android 2.3.7 does not put accents together.
- **The Japanese texts** (`TextJa.java`) have been reviewed by the author.

Words to keep to. They are Sony's own from this camera, except the Vietnamese for half-press (the owner's) and the last six rows (made for this app):

| English | 日本語 | Tiếng Việt |
|---|---|---|
| Creative Style | クリエイティブスタイル | Kiểu sáng tạo |
| Style Box | スタイルボックス | Hộp chọn Kiểu |
| Standard | スタンダード | Tiêu chuẩn |
| Sharpness | シャープネス | Độ sắc nét |
| Rotate | 回転 | Xoay |
| Playback | 再生 | Phát lại |
| memory card | メモリーカード | thẻ nhớ |
| take the battery out | バッテリーを抜く | tháo pin |
| half-press | 半押し | nhấn nhẹ nút chụp |
| look | ルック | màu phim |
| Choose looks / Remove looks | ルックを選ぶ / ルックを外す | Chọn màu phim / Gỡ màu phim |
| Develop a RAW | RAWを現像 | Xử lý RAW |
| Box 1 | ボックス1 | Hộp 1 |
| Install / Not installed yet | インストール / 未インストール | Cài đặt / Chưa cài đặt |
| Sony's own | ソニー標準 | Màu gốc Sony |

## Build and test

The build runs on **Linux** and on **Windows** through WSL, with the same scripts. Tested on Ubuntu 26.04 (64-bit PC). Other systems with `apt-get` may work if they
have the same packages; elsewhere, install the tools listed in `setup.sh` yourself.

You need about 2 GB of free space, and Sony's updater for the ILCE-7, version 3.20: `Update_ILCE7V320.exe`. It is only read, not run, so Linux needs no Wine.

**1. Get a terminal**

- **Linux:** open one. A normal user is enough; `setup.sh` asks for your password through `sudo` if packages are missing.
- **Windows:** install Ubuntu once with `wsl --install -d Ubuntu` in PowerShell, then open it from the Start menu. Your `C:` drive is `/mnt/c` there.

**2. Get the tools and the source**

```
sudo apt-get update && sudo apt-get install -y git python3
git clone https://github.com/tcm21/a7-film-boxes.git
cd a7-film-boxes
```

Also install [uv](https://docs.astral.sh/uv/getting-started/installation/), which fetches the Python packages.

**3. Set up, once**

```
bash setup.sh ~/Downloads/Update_ILCE7V320.exe
```

On Windows the path looks like `/mnt/c/Users/<you>/Downloads/Update_ILCE7V320.exe`. This installs the missing build tools and takes the 50 MB of firmware files the build
needs into `firmware/`.

**4. Build and test**

```
bash check.sh
```

It ends with `ALL PASS`, and the app is `out/a7boxes.apk`. `bash build.sh` only builds. To install the app, see [Sony-PMCA-RE](https://github.com/ma1co/Sony-PMCA-RE), which has
instructions for each system.

The first build makes a signing key, `~/.a7probe.keystore`. Keep it: an app signed with another key may not install over the one on the camera.

The tests cover the installer, the menus' keys and the RAW page. `bash test/ui.sh <folder>` also puts pictures of the menus there, drawn with the PC's letters. The build stops
if the app uses an Android function the camera may not have (`tools/apicheck.py`). The look tables (`native/looks.h`) and the
app's list (`Looks.java`) are in this repository. The scripts that made them need other projects and are not. **Do not share the built app:** it contains pieces of
Sony's code.

The looks come from oly-film, a separate project for Olympus cameras. Its name in this file stands for "how the look should come out".

## Licence and thanks

[GPL-3.0](LICENSE). Parts by others, under MIT: [third_party](third_party/README.md).

- [ma1co](https://github.com/ma1co) for fwtool.py, OpenMemories and Sony-PMCA-RE, without which none of this would be possible.
- [Recipe Lab](https://github.com/voxivoid/recipe-lab-sony-pmca) by André Domingues, which showed how to set the A7's colours from an app.
- [a6000-Mods](https://github.com/Kagander/a6000-Mods) by Kagander.

Sony, Olympus, Kodak, Fujifilm, Ilford and the film names belong to their owners. The names only say what a look is modelled on.
