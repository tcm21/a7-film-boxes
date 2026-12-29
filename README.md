# A7 Film Boxes

Film looks in Sony's own Creative Style menu, for the **Sony A7 (ILCE-7) on firmware 3.20**. Put up to six of 25 looks on the camera, then switch between them like any
other Creative Style. Your JPEGs come out with the look, and with film grain to match. The app speaks
English, Japanese and Vietnamese; the looks keep their names in every menu language.

The app can also **develop a RAW** already on the card with any of the looks, and save it as a new JPEG.

![The 25 looks on the same drawn scene, each with its name](images/looks.png)

*The 25 looks on a drawn scene, worked out on a PC from the real look tables, without grain and split toning. These are not photos from the camera.*

**Want to try the looks first?** Open the [interactive page](https://tcm21.github.io/a7-film-boxes/how-it-works.html) in your browser. Nothing to install.

**On this page:** [Before you start](#before-you-start) · [Set it up](#set-it-up) · [Take photos](#take-photos) · [Develop a RAW](#develop-a-raw) · [Film grain](#film-grain) ·
[Problems](#problems) · [Remove it](#remove-it) · [Film Boxes or Recipe Lab?](#film-boxes-or-recipe-lab)

## Before you start

> **Unofficial, and at your own risk.** Not made or supported by Sony, and tried on one camera only. It does not change the firmware: the looks sit in the camera's memory, and
> taking the battery out for a minute clears them. **The Style Box settings that Install changes stay changed;** the old values are in the report on the card.

You need:

- **A Sony A7, the first one (ILCE-7), on firmware 3.20.** It is not for any other model or version. To check: MENU > Setup > page 6 > **Version**.
  An older version can be updated with the same Sony updater the build needs; Sony says there is no way back to the old one.
- **Some patience with a command line.** There is no app to download: the built app contains pieces of Sony's firmware, so it must not be shared. You build it yourself, with a
  few commands to copy.
- **A PC with Linux or Windows,** about 2 GB of free space, a USB cable, and a memory card in the camera.

If that is too much, or you have another camera, look at [Recipe Lab](#film-boxes-or-recipe-lab): it is ready to download and runs on many models.

## Set it up

### 1. Build the app

**Get Sony's updater** for the ILCE-7, version 3.20, for Windows: `Update_ILCE7V320.exe`, from
[Sony's firmware page](https://support.d-imaging.sony.co.jp/www/cscs/firm/?mdl=ILCE-7) (in Japanese; choose Windows), or from the support page for the ILCE-7 on Sony's site for
your country. The build takes some files out of it. It is only read, not run, so Linux needs no Wine.

**Open a terminal.**

- **Linux:** a normal user is enough; `setup.sh` asks for your password through `sudo` if packages are missing.
- **Windows:** install Ubuntu once with `wsl --install -d Ubuntu` in PowerShell, then open it from the Start menu. Your `C:` drive is `/mnt/c` there.

**Get the source:**

```
sudo apt-get update && sudo apt-get install -y git python3
git clone https://github.com/tcm21/a7-film-boxes.git
cd a7-film-boxes
```

**Install uv,** which fetches the Python packages, **in this same terminal:** use the Linux command on [its page](https://docs.astral.sh/uv/getting-started/installation/), also on Windows.
Then close the terminal, open it again, and go back with `cd a7-film-boxes`.

**Set up, once.** Give it the place of Sony's updater; on Windows that looks like `/mnt/c/Users/<you>/Downloads/Update_ILCE7V320.exe`.

```
bash setup.sh ~/Downloads/Update_ILCE7V320.exe
```

**Build and test:**

```
bash check.sh
```

It ends with `ALL PASS`, and the app is `out/a7boxes.apk`. On Windows, `cd out && explorer.exe .` shows it in Explorer.

- **Keep the file `~/.a7probe.keystore`,** which the first build makes. An app signed with another key may not install over the one on the camera.
- **Do not share the built app:** it contains pieces of Sony's code.
- Tested on Ubuntu 26.04 (64-bit PC). Other systems with `apt-get` may work if they have the same packages; elsewhere, install the tools listed in `setup.sh` yourself.

### 2. Put it on the camera

Use [Sony-PMCA-RE](https://github.com/ma1co/Sony-PMCA-RE), a free tool that installs apps over USB. Its page has instructions for each system.

1. On the camera: MENU > Setup > USB Connection > **Mass Storage**. Connect it to the PC and switch it on.
2. Start `pmca-gui`. In the tab **Install app**, choose **Select an apk**, click **Open apk...**, pick `a7boxes.apk`, and click **Install selected app**.
3. Disconnect the camera.

### 3. Prepare the camera, once

1. If you use Recipe Lab: store its entry **FACTORY (ST)**. This turns off its look and its white balance shift.
2. Turn **DRO** (Sony's automatic shadow brightening) **off** by hand, because FACTORY sets it to Auto. Turn Picture Effect off. Set the mode dial to P, A, S or M.
3. In Creative Style, choose the normal **Standard**, leave the menu, and half-press the shutter once.

### 4. Choose your looks

Creative Style has six **Style Boxes**, numbered places for your own settings. Film Boxes puts one look in each.

| Six boxes | Pick a look: the picture shows it | Install, then pick your box in Creative Style |
|---|---|---|
| ![Choose looks: six boxes with their looks, and Install](images/choose-boxes.png) | ![The list of looks for box 2, with Kodachrome 64 chosen and shown on the picture](images/choose-list.png) | ![Back on the start page: Installed. Now pick your box once in Creative Style](images/choose-installed.png) |

*The app's own menus, drawn on a PC over the same scene. On the camera, live view is behind them.*

1. On the camera, open MENU > Application > Application List > **A7 Film Boxes**. Up/down and all dials move; **centre** is the button in the middle of the control wheel.
2. Open **Choose looks** and go to a box. Right or centre opens the list of looks. **Centre** on a look puts it in the box and shows it on the picture; left goes back to the boxes.
3. Choose **Install**, the last row. Do not switch the camera off while it works.
4. The app is back on its start page. **MENU** quits.

To see the picture without the menus, hold the shutter half-pressed. A star marks a box that is not installed yet. The same look may
be in two boxes, for example with different sharpness.

The app starts with this choice:

| Box | Look | Sharpness the app sets |
|---|---|---|
| 1 | Portra 400 | -1 |
| 2 | Reggie Portra | -2 |
| 3 | Gold 200 | 0 |
| 4 | Nineties | 0 |
| 5 | Teal Orange | 0 |
| 6 | Sony's own | left alone |

**Install changes the boxes' settings:** every box with a look becomes Standard, contrast 0, saturation 0, with the look's sharpness. The old values are in the report, a text
file in the folder `A7BOXES` on the card. **Keep the report of your first Install** if you may want them back.

## Take photos

1. **Set Quality to RAW & JPEG, Extra Fine or Fine.** The look and the grain are in the JPEG; the RAW stays as it is.
2. **Pick a box in Creative Style,** from MENU, Fn or a custom button. The boxes show the names of your looks. Do this once after every Install: until then no look is on.
   The first time, scroll through all boxes: each should show its own name, and the normal Standard should still say "Standard".
3. **Shoot.** Live view shows the look, but not the grain. A photo with grain takes about 3 to 4 s to save.

With the rear dial set to Creative Style, turning it goes through the looks.

- **Switching off and on** is fine: the look comes back by itself.
- **To go back to Sony's colours,** pick a normal style such as Standard. Do this before you turn the mode dial to a scene or auto mode, as the look stays on there.
- **After the battery was out,** the looks are gone. Open the app, then **Choose looks** and **Install**. It remembers your choice.
- **After an update of the app,** choose **Install** once more, or the grain will not work.
- **After a change of the menu language,** choose **Install** once more. Until then the boxes show Sony's names, and perhaps a wrong text for a moment.
- **Switch the camera off by hand.** Once any app has been opened, the camera no longer goes to sleep by itself until the battery has been out. Film Boxes is not the cause
  ([what is known](DEVELOPERS.md#power-save)).
- **Do not store looks in Recipe Lab while the looks are installed:** both change the same part of the camera. [Remove the looks](#remove-it) and store FACTORY there first.

**How far it has been tried:** Portra 400, Reggie Portra, Gold 200, Nineties and Teal Orange have been measured in photos, and each came closest to its own look. So has the
split toning (a slight tint in the shadows or highlights) of Kodachrome 64, Ektachrome and Velvia 50. The other looks have not been compared with how they should come out, and no look has been checked in
video.

## Develop a RAW

Makes a new JPEG from a RAW on the card, with any of the 25 looks. The RAW is not changed, and no looks need to be installed.

| Choose a look | Centre develops it | Save it as a new JPEG |
|---|---|---|
| ![A photo with the list of looks over it, Gold 200 marked](images/raw-looks.png) | ![The same photo developed with Gold 200, not saved yet](images/raw-developed.png) | ![Save as JPEG says Saved, as photo 100-00008](images/raw-saved.png) |

1. **Photo** (the row with the file name): right or centre opens the list of every shot with a RAW, newest first. Centre takes one; left keeps the photo you had.
2. **Look:** right or centre opens the looks. Centre develops the photo with that look and shows it; nothing is saved yet. The list stays open to try another.
   "Sony's own" is Sony's normal Standard.
3. **Left** goes to **Save as JPEG**. Centre saves exactly the picture shown, and tells its photo number.

Hold the shutter half-pressed to see the photo without the menus. Another look or photo, or MENU, drops a picture that is not saved. MENU then leaves the page.

- **Where the new JPEGs are:** in the same folder as your photos (`DCIM\100MSDCF`), with the next free number, and in the camera's playback. They keep the RAW's date, so in date
  view they stand next to the RAW, not at the end.
- **What is not in them:** grain, and the look's sharpness. **Split toning** (Kodachrome 64, Ektachrome, Velvia 50) is only there if a look with toning is installed in one of the
  boxes; the page says so if not.
- **Do not switch the camera off** while it says "Developing" or "Saving".

## Film grain

Each look brings its own grain. The row **Grain** on the app's start page switches it: "With the looks" (from the start) or "Off".

| Grain | Looks |
|---|---|
| strong | Reggie Superia, CineStill 800T, Vision3 250D, Coral Haze, Tri-X 400 |
| medium | Ultramax 400, Superia 400, Nineties, Bleach Bypass, Aerochrome, HP5 Plus, Ortho |
| light | Portra 400, Reggie Portra, Gold 200, Kodachrome 64, Ektachrome, Ektar 100, Pro 400H, Classic Neg, Teal Orange, Acros Red |
| none | Velvia 50, Rose Matte, Cold Static |

The grain is added to the JPEG while the camera saves it. RAW files, live view and photos made with **Develop a RAW** have none.

## Problems

| What you see | What to do |
|---|---|
| The camera freezes or acts oddly | Take the battery out for a minute. That clears the looks and the app's code from the memory. Do not install again; look at the reports in `A7BOXES` on the card first |
| "Developing" lasts more than 2 minutes | Take the battery out for a minute, then choose **Install** again |
| The app says "Take the battery out" | Do it at once, for a minute. Then choose **Install** again |
| Installed, but no look on the picture | Pick your box once in Creative Style |
| A photo has no grain | Choose **Check** in the app: it gives the reason for each of the last 14 photos. If anything is not as expected, the camera's own photo is saved |
| The app says the looks are installed, but not the grain | The looks work. The app says why the grain failed; **Install** tries again |
| A look's name is missing in the menu | Names show only on boxes set to Standard. Choose **Install** once more |
| Quick Navi says "Standard" for every box | Probably normal, as that screen keeps its own texts. Not checked on the camera |
| Kodachrome 64, Ektachrome or Velvia 50 shows no toning while choosing | It shows only if one of these three is installed |
| A developed photo lies on its side | Turn it with Sony's **Rotate** in playback. The reason is in `A7BOXES\RAW.TXT` on the card |
| The report says "first failed read" after a language change | Harmless |

## Remove it

1. In the app, choose **Remove looks**. It takes the grain and the looks out of the memory.
2. If you want your old Style Box settings back, set them by hand in Creative Style, from the report of your first Install.
3. To delete the app: MENU > Application > Application List > **Application Management**.

## Film Boxes or Recipe Lab?

[Recipe Lab](https://github.com/voxivoid/recipe-lab-sony-pmca) is the well-known app for looks on these cameras, and this project learned from it. **For most people it is the better
start:** it is ready to download, runs on many models, and has far more looks.

**Film Boxes is worth the extra work if you want to:**

- **Change looks without opening an app,** from Sony's own menu, Fn, a custom button or the rear dial.
- **Have film grain in the JPEG,** added by the camera while it saves the photo.
- **Get a tone curve and colours made for each look.** Most Recipe Lab recipes are built from the camera's own settings, and its author calls them approximations.
- **Develop a RAW in the camera,** after the photo was taken.

| | Film Boxes | Recipe Lab 1.17.3 |
|---|---|---|
| Cameras | ILCE-7, firmware 3.20 only ([why](DEVELOPERS.md#why-only-one-camera)) | many models with PlayMemories apps |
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

Neither changes the RAW file or the camera's firmware. **Use one at a time.**

## For developers

[DEVELOPERS.md](DEVELOPERS.md) explains how it works inside, what is not known, and the tests.

## Licence and thanks

[GPL-3.0](LICENSE). Parts by others, under MIT: [third_party](third_party/README.md).

- [ma1co](https://github.com/ma1co) for fwtool.py, OpenMemories and Sony-PMCA-RE, without which none of this would be possible.
- [fovea](https://github.com/leanderkuehnel0/fovea) for all 25 looks, converted here for the A7 by way of [oly-film](https://github.com/tcm21/oly-film). Fovea in turn follows
  popular film recipes: Reggie Portra and Reggie Superia are after Reggie Ballesteros, and CineStill 800T and Vision3 250D after [Fuji X Weekly](https://fujixweekly.com).
  Its [source](https://github.com/leanderkuehnel0/fovea/blob/main/sdk/projects/main/tools/film_looks.py) has notes on most looks.
- [Recipe Lab](https://github.com/voxivoid/recipe-lab-sony-pmca) by André Domingues, which showed how to set the A7's colours from an app.
- [a6000-Mods](https://github.com/Kagander/a6000-Mods) by Kagander.

Sony, Olympus, Kodak, Fujifilm, Ilford and the film names belong to their owners. The names only say what a look is modelled on.
