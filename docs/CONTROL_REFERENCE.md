# BUTCHER: control reference

For v1.0.0. The pictures are drawn on a computer by BUTCHER's own code.

## Controls

**A key is a rectangle, a knob is round**, on every page, in questions and in Help:

| Sign | Means |
| --- | --- |
| A rectangle with a name: `T1`, `SHIFT`, `DROP`, `HELP` | That key of the unit |
| A circle with an arrow around it | Turn that knob |
| A disc with an arrow down on it | Click (press) that knob |
| Two arrows, there and back | The same T key again turns to its other page |

![The RECORD page](pictures/record.png)

**The top bar** shows the four T keys, each with its pages. The page that is up stands on white, its key's other page beside it in smaller letters.

- **T1** RECORD, again TRIM. **T2** CHOP, again COLOR. **T3** EDIT, again for the next of its three rows (1/3 to 3/3). **T4** PLAY, again PROJECTS.
- Hold **shift** and the bar shows what the keys open then: the unit's own lists of engines (T1), effects (T3) and LFOs (T4).

**The strip at the bottom** is the four knobs, left to right: dark blue, tan, white, orange. Each has the same three rows: what a turn changes, its value, and as a round-ended button what a click does. What cannot be used now is dark. Hold **shift** and the same places show what the knobs do then.

**The line above the strip** says what just happened, or what can be done next, a new hint every five seconds. At its end stands how the disk is doing. Hold **HELP** for the page's guide, and turn a knob there for the overview.

- **Dark blue click** does the page's main thing, and says yes to a question.
- **Orange click** takes back: undo (again: redo), stop, cancel, and no to a question.
- What can be undone is done at once. Only what cannot is asked first: recording or dropping over a take, loading, replacing, deleting.
- **DROP**, on any page, brings in what you lifted from the tape. LIFT, and shift with DROP, stay the unit's.

| Page | Dark blue | Tan | White | Orange |
| --- | --- | --- | --- | --- |
| **RECORD** turn (shift) | **Monitor** off / auto / on (monitor level) | Start by hand / by sound | Threshold | Pre-roll |
| click | Record, arm, stop | - | Swap with the last take | Cancel |
| **TRIM** turn (shift) | Zoom (scroll) | Start (fine) | End (fine) | Level |
| click (shift) | See the other end | **Truncate** (**normalize**); both ask | Untrim: the whole take again | Undo |
| **CHOP** turn (shift) | Zoom (scroll) | Chop start (fine) | Choose chop | Chop end (fine) |
| click (shift) | Cut (snap on / off) | **Slice** | Join with the one before | Undo |
| **COLOR** turn | Which one | Amount | Compare | Level |
| click | **Apply** (asks) | - | Compare | Undo |
| **SLICE** turn | Zoom | Equal / at hits / by ear | Into how many | - |
| click | Keep, done | - | - | Cancel |
| **EDIT** 1/3 | Pitch | Fine | Volume | Pan |
| 2/3 (shift) | Attack | Start (fine) | End (fine) | Release |
| 3/3 | Filter | Cutoff | Resonance | Choke group |
| click | Copy to all chops | Reverse | One shot / gate | Undo |
| **PLAY** turn | Chops / notes | Mono / poly | Octave of the notes | Level |
| click | Projects | Velocity on / off | **Resample** (asks) | Stop all |
| resampling: click | Start now, stop | - | - | Cancel |
| **PROJECTS** turn | Choose | - | - | - |
| click | Load | Delete | Save here | Close |

![A question and its two answers](pictures/question.png)

**Drop:** lift on the tape, open BUTCHER, press DROP. With a take there it asks (dark blue: drop, orange: back). The lift opens on TRIM, stereo, uncut, and is kept as a recording is. The take that was there becomes your last take: SWAP on RECORD brings it back. A third, older one is lost; the question says so. Projects keep their sound. With nothing lifted, a lift that is too long, or a busy unit, the page says so and nothing changes.

![TRIM](pictures/trim.png)

**The keys on TRIM** let you hear both ends at once. They play once, at the sample's own pitch, one at a time, and always stop at the end marker. They change nothing and save nothing.

| Keys | Start at |
| --- | --- |
| The left 20 (F2 to C4) | The start marker, then each a twentieth of the trimmed part later |
| The last four (C#4, D4, D#4, E4) | 4, 2, 1 and half a second before the end marker, never before the start marker |

The ruler under the waveform marks where each key starts, the last four longer. What sounds is orange, and the line below names it. The keys follow the markers as you turn them.

![CHOP](pictures/chop.png)

**Cut** falls where the sample plays at that moment, else in the middle of the chosen chop. **Slice** shows its cuts at once and lets the keys try them; keep or cancel. By ear: tap any key to start, then at each cut; done keeps them.

Chops take the keys from the left: F2, F#2, G2 and on. Striking a key chooses its chop. In the pictures the chosen chop stands on a lit ground, what plays is orange, the blue line is where it plays.

![PLAY](pictures/play.png)

**Chops play to their ends at a tap** (one shot); a sample with no cuts plays while its key is held. New work starts in **mono**, each chop cutting off the one before, until mono or poly is chosen; saved work keeps what it had.

**Monitor** lets you hear the input. AUTO: while armed or recording. ON: also all the time on the RECORD page. Its level changes only what you hear. It is added to the unit's output after the place the tape records, so neither the tape nor the sample ever holds it. It stays out when the unit's own input key already plays the input, when the source is the unit itself, and for the built-in microphone while the speaker is on; the page says which.

**Truncate** makes a new recording of what lies between the trim markers, sample for sample, starting at zero. The full take stays as your last take: undo on TRIM or SWAP on RECORD brings it back, also after a restart, until the next recording or truncate takes its place. A third, older take is dropped; the question says so. Chops outside are gone, a chop that is cut keeps the part inside, one with less than 10 ms left is gone, and the rest keep their settings and move up on the keys. The disk gets the full take's space back once nothing names it any more.

![COLOR](pictures/color.png)

**Color** (T2 again). Turn dark blue, play the keys: with chops each key plays its chop, without chops they work as on TRIM, always at the recorded pitch. Nothing is changed until you click dark blue and say yes. White compares with the original under your hands; both are about as loud. Applying writes the color into the whole take in a new recording: markers, chops and their settings stay, and the original becomes your last take. Undo brings it back, with the color still chosen, to try another amount.

| | What it does | Made after |
| --- | --- | --- |
| CLEAN | Nothing at all | - |
| SP1200 | 12 bits at 26 kHz, held steps, some drive: gritty, crunchy | E-mu SP-1200: 12-bit linear, 26.04 kHz, no interpolation |
| MPC60 | 12 bits that follow the level, 40 kHz, a lift below 140 Hz, soft drive: punchy, warm | Akai MPC60: 12-bit non-linear, 40 kHz |
| S950 | 12 bits at 20 kHz, filtered steeply before and after: dark | Akai S950: 12-bit, rate and low pass set by the user |
| DIRTY | 8 bits at 13 kHz, hard drive: ruined | No machine |

These are approximations for music, not emulations of the machines, and have nothing to do with their makers.

![Resampling](pictures/resample.png)

**Resample** (PLAY, white click). Say yes, then play: the first key starts the recording. Play as you like: chops, notes, mono or poly, the unit's sequencers. Dark blue stops, orange cancels. The result opens on TRIM as a new take, and the source, with its chops, becomes your last take. Only BUTCHER's own sound is recorded, with every chop setting: no tape, no input, no effects of the unit. LEVEL is not recorded; the new take plays as loud as you heard it. If chords are too loud for that it is turned down to fit, and the page says so. To record effects and tape too, choose "what you hear" on the unit's input screen and use RECORD.

![TRIM with shift held](pictures/shift.png)

**Normalize** (TRIM, shift and tan click). Hold shift to see the peak between the markers. Yes raises or lowers that part until its peak is at -1 dB: one gain for left and right, no limiter. The rest of the take stays as it was, markers and chops stay where they are, the original becomes your last take. Silence, and a part that is at -1 dB already, are left alone.

**Last take.** Recording, dropping, truncating, coloring, normalizing and resampling all keep the take they started from as your last take, for SWAP on RECORD. There is one last take, so two steps in a row lose the take before the first. The question says what is lost. To keep it, save a project first.

## Saving

![PROJECTS](pictures/projects.png)

- **By itself:** both samples in memory, with markers, chops and settings, come back after a restart.
  - A recording is written once, as soon as it is complete, and never again for a setting.
  - Markers, chops and settings are one small file (1.7 KB), written two seconds after the last change, however many there were. Looking, zooming, choosing a chop, playing and a change taken back write nothing.
- **Waiting:** nothing is written while BUTCHER records. Notes and the tape come first too; a setting that has waited half a minute is written anyway, and a recording then goes on slowly behind notes, but never while the tape runs. Nothing that waits is lost unless the power goes.
- **The word at the end of the line above the strip** (the lamp alone where there is no room): `UNSAVED` while something is not on the disk yet (orange: a recording), `SAVING` with a bar while a recording is being written, `SAVED` with a hollow lamp when everything is.
- **Projects:** 24 places, saved and replaced only when asked. The list marks the one you are in, and whether it changed since.
- Recordings are written once, read back and checked, and never written again. A failed save, a full disk or a power cut leaves what was kept before. A recording is taken off the disk only when no project and neither session names it.

## The guide on the unit

Hold **HELP** on any page for what its knobs do; turn a knob there for this overview:

![The overview](pictures/help.png)
