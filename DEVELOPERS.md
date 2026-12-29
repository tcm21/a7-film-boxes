# A7 Film Boxes for developers

How it works inside, and what is not known. To build and use it, see the [README](README.md); rules for changing the code are in [AGENTS.md](AGENTS.md).

**On this page:** [How it works](#how-it-works) · [Film grain](#film-grain) · [Develop a RAW](#develop-a-raw) · [Menus over the picture](#menus-over-the-picture) · [Power save](#power-save) ·
[Languages of the app](#languages-of-the-app) · [Tests and look tables](#tests-and-look-tables) · [Why only one camera?](#why-only-one-camera)

## How it works

For a picture of it, open the [interactive page](https://tcm21.github.io/a7-film-boxes/how-it-works.html) (`how-it-works.html` here).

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
- If one of the boxes is in use while installing, the style the camera is running is set too.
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

## Film grain

How it works: `grain/`. The tool `a7grain` puts a hook at the menu program's function that hands a photo to the card (spare bytes in `libptp.so` and `libmprdummy.so`, one pointer
in `libObj.so`; the looks use other places). The hook finds the look in the photo's own data, loads the grain code and its texture from the app, adds the grain on four threads in memory of
its own, and gives Sony a copy of the photo's record that points there.

After every update of the app, **Install** is needed once more: the camera reads the grain (0.6 MB) straight from the app, and has to be told its new place. **Install** puts in the looks, then the grain; **Remove looks** takes the grain out first.

## Develop a RAW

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

**RAW & JPEG photos** work too. By itself the camera would give the app the JPEG, without the look. While such a photo is developed, the app makes
Sony's player take the RAW, by one byte in its memory, and puts it back before anything is saved: [RAW-JPEG.md](RAW-JPEG.md). Photos with only a RAW never use this.

**Upright photos:** the camera saves the new JPEG as the sensor saw it, marked "level", so it would lie on its side. The app then gives it the
RAW's mark, with the function behind Sony's own Rotate.

If the app stops half way, the camera's own look and player come back by themselves after a minute.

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

## Power save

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

## Tests and look tables

`bash check.sh` builds and runs all tests, `bash build.sh` only builds. `setup.sh` takes the 50 MB of firmware files the build needs into `firmware/`.

The tests cover the installer, the menus' keys and the RAW page. `bash test/ui.sh <folder>` also puts pictures of the menus there, drawn with the PC's letters. The build stops
if the app uses an Android function the camera may not have (`tools/apicheck.py`). The look tables (`native/looks.h`) and the
app's list (`Looks.java`) are in this repository. The scripts that made them need other projects and are not.

The looks come from [oly-film](https://github.com/tcm21/oly-film), my project for Olympus cameras, which has them from fovea ([credits](README.md#licence-and-thanks)).

## Why only one camera?

- **Recipe Lab's ordinary recipes use the camera's normal settings,** such as Creative Style and white balance. Apps can change these in much the same way on every camera that
  runs PlayMemories apps, without knowing where anything sits in a camera's memory.
- **Film Boxes changes Sony's own code in memory,** at exact addresses. These differ between models and can move between firmware versions, and a wrong one could freeze the
  camera. So it compares the memory with firmware 3.20 first, and writes nothing if it does not match.
- **Recipe Lab's picture profiles** also write to memory, and they too work only on the models and firmware versions added one by one.

Another camera would need its own firmware unpacked, every address found again, the free memory checked, and tests on a real one. That is the price of having the looks in
Sony's own menu.
