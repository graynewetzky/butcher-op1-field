# BUTCHER v1.0.0: what was tested

Version 1.0.0 is pack version 12.

## On one OP-1 Field (OS 1.7.3, base 67)

| | Result |
| --- | --- |
| **Pack 12, the released file** (2026-12-10) | **Passed:** TRIM plays from the right place at once; chops play on their keys; navigation, waveform and playhead respond. No further observations |
| **Pack 11** | **Failed:** keys sounded about a second late and chops did not play. Never released; see the changelog |
| **Pack 10** | **Approved:** coloration, resampling and normalizing. Same sound engine as pack 12 |
| **Pack 9** | **Approved:** lift and drop, the keys on TRIM |
| **Packs 6 and 8** | **Approved** in use: recording, chopping, editing, projects; saving in the background |
| **Pack 1** | **Passed:** direct recording and playback, repeated recording and cancel, the full length, other sources, recording to the tape |

The functions that record, play, chop, store and take the keys compile to the same instructions in packs 10, 11 and 12. Pack 12 differs from them in what it paints and how often.

**Not measured or not checked on hardware:**

- The processing cost of the released pack. Pack 1's recorder took 3,270 cycles a block; later figures are counted on a computer.
- Every source, color and edit in every combination, very long sessions, a full disk, and power cuts on a real unit.
- Other units, other sets of packs, and bases other than 67.

If the sound drops out or a page says something unexpected, please open an issue with the unit's log.

## On a computer

`tests/run.sh` runs the whole pack under AddressSanitizer and UndefinedBehaviorSanitizer against a model of the unit's keys, voices, drop and disk: 468,025 checks, 0 failures. They cover recording and its limits, every sample of drops, truncates, normalizes and resampled performances, the colors' loudness, chops, saving with the power failing at each of 114 file operations of a session of work, and every page. The screen after each partial repaint is compared pixel by pixel with the page painted whole. A second test holds the names the compiled pack needs against those the base offers.

The compiled pack itself was also run in an interpreter: recorded and dropped samples and their chops played sample for sample. All of this proves logic, never behaviour on a unit.
