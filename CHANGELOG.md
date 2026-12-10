# Changelog

## v1.0.0 (pack version 12), 2026-12-10

First public release.

- A sampler for the OP-1 Field (open-field base 63 or later, OS 1.7.3): a drum engine with its own recorder, pages and projects.
- Records the live input directly, up to 60 seconds in stereo, by hand or by threshold with pre-roll, with input monitoring.
- Takes a lift from the tape with the unit's own Drop, up to 20 seconds.
- Trims without changing the sound, with keys that play both ends; truncates and normalizes.
- Cuts up to 24 chops by hand, in equal parts, at hits or by ear; pitch, level, pan, envelope, filter, direction, choke and play mode for each; mono, poly and chromatic playing.
- Five colors, SP1200, MPC60, S950, DIRTY and CLEAN, heard before they are written.
- Resamples a performance from its own voices.
- Keeps its work over a restart, and 24 projects on the disk.
- An interface in which keys are rectangles and knobs are round, with a guide on every page.
- `butcher.pack`: 177,676 bytes, SHA-256 `cb2f071f3fda502e4a576d250d8efc6a70304b9552c85adb8ccee848c00d02b2`.

### Display rendering optimization

The last development build before this one, pack 11, brought the new interface and painted its whole page 60 times a second. On the unit keys then sounded about a second late and chops did not play, although the code that plays them was the same as before: painting shares the processor with the keys and the sound.

Pack 12 shows the same pages, pixel for pixel, and paints only what changed. The pages note what they want on the screen; each of 14 areas is painted only when its content is not what stands there already; and the base keeps the picture from frame to frame. Estimated instructions a frame, the base's own painting included:

| | Pack 10 | Pack 11 | Pack 12 (v1.0.0) |
| --- | --- | --- | --- |
| TRIM, nothing sounds | 1,285,000 | 1,499,000 | 224,000 |
| TRIM, a key sounds | 1,207,000 | 1,475,000 | 402,000 |
| PLAY, a chop sounds | 1,414,000 | 1,650,000 | 440,000 |

Keys and chops are immediate again on the unit.

Pack versions 1 to 11 were development builds and were never released.
