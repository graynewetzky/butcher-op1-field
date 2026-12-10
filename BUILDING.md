# Building and testing

Nothing here is needed to use BUTCHER: install `dist/butcher.pack` (INSTALLATION.md). To rebuild it and check that it is byte-identical:

1. Clone open-field at the commit this pack was built with, and fetch its toolchain (open-field's `docs/build.md`):
   ```bash
   git clone https://github.com/LaP0573/open-field.git
   git -C open-field checkout 45233af4aa8f7db6c93562a569b36eb7f3932600
   git clone https://github.com/etcetc000/open-xy.git open-field/open-xy
   git -C open-field/open-xy checkout 9a6b1b8a7fb5d1b06f00ab2bf2955ffb48f3e765
   python3 open-field/open-xy/sdk.py toolchain fetch
   ```
2. From the root of this repository:
   ```bash
   OPEN_FIELD=/path/to/open-field sh scripts/build.sh     # builds with profiles/op1f-1.7.3.json and compares with dist/butcher.pack
   OPEN_FIELD=/path/to/open-field sh tests/run.sh         # host tests (c++, python3)
   ```
Expected: `butcher.pack` 177,676 bytes, SHA-256 `cb2f071f3fda502e4a576d250d8efc6a70304b9552c85adb8ccee848c00d02b2`; the tests end with `OK` and 0 failures.

Generated: `src/butcher_card.s` by open-field's `tools/pack_build.py card`; `src/butcher_tables.h`, `butcher_colors.h` and `butcher_type.h` by the scripts in `src/tools/`. `scripts/make_icon.py` draws the catalog picture; `scripts/package.py` builds the release zip; with `BUTCHER_PICTURES=<folder>` set, the tests also draw the pages.

## How it works: the input

At the start of every audio block the firmware writes the live input into one buffer: 64 frames at 44,100 Hz, 32-bit words, left and right in turn. A listening sound stage (the base's level 6) runs at the end of the same block and copies it. Nothing of the firmware is changed, called or patched. `butcher.cpp` reads these words and never writes them:

| Address | What it holds |
| --- | --- |
| `0x119025a0` | The input block, 128 words |
| `0x11902e44` | 0 while the unit's input key has the input in its mix |
| `0x11902e48` | The source: 0 microphone, 1 line, 2 radio, 3 USB, 4 what you hear |
| `0x11902e4c` | Line in is stereo |
| `0x84c9b16c` | The setting SYSTEM > INPUT: 1 instant, else delayed |
| `0x84c9b170` | Delayed: not 0 once the input was turned on in this session |
| `0x8400dec9` | 0 while a cable silences the speaker |

Found by looking for the block's one writer and its readers in an owner's own OS 1.7.3 image, with open-field's tools (its `docs/methods.md`). [`loopback`](https://github.com/seajaysec/loopback-op1f) (MIT) reads four of them too. No checksum protects a read: another OS needs them found again.

## Threads

| Thread | Does |
| --- | --- |
| Audio | `butcher_render` (voices), `butcher_tap` (recorder), `butcher_hear` (monitor). No waiting, no division, no allocation |
| Key | Recorder clicks at once; every other click is queued for the display; asks the unit for a drop |
| Display | Editing, painting, files, and everything that takes time: truncate, color, normalize, drop |

## Rules the code keeps

- **A finished recording is never written over.** There are two buffers. What is new goes into the one that is not playing, and `current` changes when it is complete. The source stays whole behind SWAP and undo, in memory and on the disk.
- **A resampled performance comes from the voices, not from the mix.** Each voice's 88,200 Hz output holds the sample's own 44,100 Hz frames at every second place; their sum is the recorder's input instead of the live one. Tape, input, monitor and master effects cannot get in, so there is nothing to feed back. The unit's own "what you hear" source also records a performance, but with all of those in it.
- **Voices render at half of full scale**, so that chords have room. After a performance its level, and LEVEL, are taken back once, as far as its peak allows.
- **A color is one function** (`bc_color`), run by one voice on the COLOR page and by the display thread when it is written. What is heard is what is written. On every other page no voice runs it.
- **Files** are described at the top of `butcher_store.h`. Formats have not changed since pack 3; sessions and projects of all packs since then load.

## How the pages are drawn

`butcher_pages.h` paints every page with the same few parts: `header` (the T keys), `line` and `hints` (the sentence, then the disk), `knobs` (the strip), `question`. In any text `[T1]` becomes a key, and `CLICK_BLUE`, `TURN_TAN` and the others in `butcher.cpp` a knob's sign, so a control looks the same wherever it is named. Letters and signs come from `tools/butcher_type.py`. The host test fails when a text does not fit its place.

`box` and `mask`, under all of them, only note what is to be painted (`butcher_draw.h`). `paint_changes` then paints the areas of the screen whose content is not what stands there already; the base keeps the picture from frame to frame (`op1f_page_hold`, base 33). So a page that rests costs no painting, and one that plays costs the strip its cursor is in. The host test paints every frame both ways and compares them pixel by pixel, with the base drawing whole at random.

## Cost

A block is about 580,000 cycles for everything. Sound stages of all packs may declare 174,000 of them together; drum voices have limits of their own.

Instructions a block, counted by running the compiled pack in an interpreter. On a unit, pack 1's recorder took 3,270 cycles for some 2,300 instructions, so about 1.4 cycles each. Packs 10 to 12 have not been timed on a unit; packs 11 and 12 change nothing on the audio thread.

A frame of the display thread, the base's painters included, estimated the same way:

| | Pack 10 | Pack 11 | Pack 12 |
| --- | --- | --- | --- |
| TRIM, nothing sounds | 1,285,000 | 1,499,000 | 224,000 |
| TRIM, a key sounds | 1,207,000 | 1,475,000 | 402,000 |
| CHOP, a chop sounds | 1,318,000 | 1,599,000 | 424,000 |
| PLAY, a chop sounds | 1,414,000 | 1,650,000 | 440,000 |

| | Pack 9 | Pack 10 |
| --- | --- | --- |
| Recorder, nobody on RECORD | 1,472 | 87 |
| Recorder, RECORD page up | 1,472 | 1,572 |
| Recorder, recording | 1,807 | 1,775 |
| Monitor, live | 994 | 997 |
| A voice, plain | 2,116 | 1,851 |
| A voice, pitched | 3,770 | 3,058 |
| A voice, pitched and filtered | 7,405 | 7,077 |
| A voice, everything on | 8,954 | 8,562 |
| A plain voice while resampling | - | 2,497 |
| The COLOR page's one voice, SP1200 | - | 11,708 |
| The COLOR page's one voice, MPC60 | - | 14,630 |
| The COLOR page's one voice, S950 | - | 11,514 |
| The COLOR page's one voice, DIRTY | - | 10,758 |

The recorder declares 5,000 cycles (8,000 before) and the monitor 3,000 (4,000 before).
