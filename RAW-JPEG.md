# Developing RAW & JPEG photos: what the firmware shows

Read on Dec 27, 2026 in the A7's own firmware (3.20). Built into 1.12 the same day. **It works on the camera:** 3362 (RAW & JPEG) with Tri-X came out black and
white. Numbers are places in `libmpr.so`, Sony's player.

**How:** by changing one byte in the camera's running memory while the photo is developed.

## How the camera picks the JPEG

1. The app can hand over only the photo, never "the RAW of it". RAW and JPEG are one entry for the camera.
2. The player turns the photo's address into a folder and file number (`2e85ce`), marked as a FOLDER entry. For those, `SetTargetContents`
   (`2e55e4`) goes to `SetTargetContentsSub` (`2eecd4`).
3. That asks a small function (`3216f6`) which file to use. Bits: 1 JPEG, 2 MPO (3D), 4 RAW. It returns the first one the photo has, from three
   bytes in the folder table (`+0x74`, `+0x75`, `+0x76`). Three stored settings fill them (`298d1c`); without those the order is MPO, JPEG, RAW.
4. File type (`321712`) and file path (`29d776`) both come from this function, so one change moves both. A photo with only a RAW gets the RAW,
   which is why "Develop a RAW" works for those.
5. The photo info step (`GetStillAttrInfo`) and the decode share one file reader, which asks this way too (`5f8304`).

## The change

| | At `3216fa` | The function looks first at |
|---|---|---|
| Sony | `90 f8 74 00` | the first choice |
| While developing | `90 f8 76 00` | the third choice |

JPEG wins on this camera, so RAW comes after it. In every such order a RAW & JPEG photo then gives the RAW, and a photo with only a RAW its RAW. With
Sony's usual order a photo with only a JPEG gives its JPEG, too; if the order is JPEG, MPO, RAW it would not. Only the chosen photo is opened meanwhile.

- One byte, at `3216fc`. The tool (`a7boxes pair`) checks all 28 bytes of the function first, changes it before the app calls `decodeImage` (the info step runs
  first), and puts it back on every way out, **before** the new JPEG is saved. If the tool itself is killed, the next developing puts it back,
  and the app's status says so.
- `test/player.c` runs Sony's own function with and without the change; `test/test_boxes.py` (`pairs`) the tool, with failures.
- It is only in memory: switching the camera off fully (battery out) also undoes it. Nothing on the card or in the camera's stored settings changes.
- Not the stored settings (`0x3c036f` to `0x3c0371`): those survive a restart and change normal playback too.
- Another file table function uses it too (`29ae9c`, purpose not identified), so it must never stay changed.

## Seen on the camera (Dec 27, 2026)

- `A7BOXES\RAW.TXT`: every RAW & JPEG photo developed at 6000 x 4000 in 2.2 to 2.4 seconds, and the player "as Sony made it" after each.
- So the entry stays a FOLDER entry, and neither the reader's cache nor the JPEG next to the RAW gets in the way.
