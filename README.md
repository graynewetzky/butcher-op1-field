<p align="center"><img src="thumbs/butcher.png" alt="BUTCHER: a sampler with a waveform on its screen and a cleaver through it" width="300"></p>

# BUTCHER

BUTCHER is an advanced sampling workstation for the OP-1 Field, designed for underground hip-hop, boom bap and creative sample manipulation.

Record directly, import audio using native lift/drop, trim and chop samples across 24 keys, customize individual chops, apply vintage sampler coloration and resample performances without leaving the instrument.

Featuring persistent projects, live input monitoring, waveform editing, normalization, automatic slicing and an intuitive vintage-inspired interface.

> **Important: Use at Your Own Risk**
>
> BUTCHER is an unofficial, independently developed community project for the Teenage Engineering OP-1 Field. It is not affiliated with, endorsed by, or supported by Teenage Engineering.
>
> It is a pack for the open-field firmware extension, which modifies the firmware of your own unit. Modifying firmware is inherently risky and can void your warranty. BUTCHER has been run on one unit ([Testing](TESTING.md)). Unexpected behaviour, instability or data loss are possible.
>
> **Back up your tapes, sounds and packs before installing or using BUTCHER.** It is provided free of charge, "as is", without warranty of any kind; see [LICENSE](LICENSE) and [NOTICE.md](NOTICE.md).

<!-- download -->
## Download

**[Download BUTCHER v1.0.0 (butcher-v1.0.0.zip) from the latest release](https://github.com/graynewetzky/butcher-op1-field/releases/latest)**, or the pack alone (`butcher.pack`), with checksums. Follow [INSTALLATION.md](INSTALLATION.md). The "Source code" links GitHub adds to every release are for programmers.
<!-- /download -->

## The short way

| | |
| --- | --- |
| ![RECORD](docs/pictures/record.png) | **1. Get a sound.** On a spare drum sound choose `butcher`, press **T1**. A dark blue click records the input, another stops. Or lift from the tape and press **Drop**. |
| ![TRIM](docs/pictures/trim.png) | **2. Trim it.** **T1** again. Tan turns the start, white the end. The keys play its start, the last four its end. |
| ![CHOP](docs/pictures/chop.png) | **3. Chop it.** **T2**. A tan click slices it, a dark blue click keeps the slices. Each chop has a key, from the left. |
| ![COLOR](docs/pictures/color.png) | **4. Color it.** **T2** again. Dark blue turns through the samplers, the keys let you hear it, a dark blue click writes it in. |
| ![PLAY](docs/pictures/play.png) | **5. Play it.** **T4**. Record to the tape as usual, or click white to resample your playing. |

**On the screen a key is a rectangle and a knob is round.** An arrow around the knob is a turn, an arrow down on it a click. Two arrows between two pages: the same T key again. What cannot be used now is dark. Hold **shift** to see the second set of controls, hold **HELP** for the page's guide.

Every page, key and knob: [docs/CONTROL_REFERENCE.md](docs/CONTROL_REFERENCE.md).

## What it does

- **Records** microphone, line, radio, USB or the unit itself, up to 60 seconds in stereo, by hand or when the sound starts, with pre-roll. No tape needed.
- **Monitors** the input while you record, apart from what is recorded.
- **Takes a lift** from the tape with the unit's own Drop, up to 20 seconds.
- **Chops** by hand, into equal parts, at the strongest hits, or by ear while it plays: 24 chops on 24 keys.
- **Edits each chop**: pitch, volume, pan, attack, release, start, end, filter, direction, choke group, one shot or gated.
- **Colors** with SP1200, MPC60, S950 and DIRTY, heard before you commit, at any amount.
- **Resamples** your playing into a new sample. **Normalizes** and **truncates**.
- **Keeps everything**: your work comes back after a restart, and 24 projects wait on the unit's disk.
- **Takes nothing away unasked.** What you record, color, normalize or truncate over stays as your last take, one click away.

## Good to know

- **Use a spare drum sound** with a plain stereo kit. The kit stays as it is.
- **There is one last take.** Two steps in a row lose the take before the first; the question says so. Save a project to keep it.
- **The colors are approximations for music**, not emulations, and have nothing to do with the machines' makers.

All limits: [KNOWN_LIMITATIONS.md](KNOWN_LIMITATIONS.md).

## Install in brief

Install `butcher.pack` with open-field's install page, or copy it into the unit's `packs` folder in disk mode, and restart. It needs OS 1.7.3 and `base.pack` of **base 63 or later**. Full steps: [INSTALLATION.md](INSTALLATION.md).

## More documentation

[Installation](INSTALLATION.md) · [Control reference](docs/CONTROL_REFERENCE.md) · [Known limitations](KNOWN_LIMITATIONS.md) · [Testing](TESTING.md) · [Changelog](CHANGELOG.md) · [Building and how it works](BUILDING.md) · [Third-party components](THIRD-PARTY.md) · [Notice](NOTICE.md)

## License and credits

BUTCHER is MIT ([LICENSE](LICENSE)). It runs on [open-field](https://github.com/LaP0573/open-field); thanks to its contributors and to the open-xy toolchain. Some of the addresses it reads are read by [loopback](https://github.com/seajaysec/loopback-op1f) (MIT) too; none of its code is here.
