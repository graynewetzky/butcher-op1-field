# Installing BUTCHER v1.0.0

> **Important: Use at Your Own Risk.** BUTCHER is an unofficial community project, not affiliated with Teenage Engineering. It is for the open-field firmware extension, provided "as is" without warranty. Back up your tapes, sounds and packs first. See [NOTICE.md](NOTICE.md).

Check the file before you copy it (from the unzipped folder, or `dist/` in the repository):

```bash
shasum -a 256 -c SHA256SUMS.txt
```

## What you need

- An OP-1 Field on OS 1.7.3 running open-field, with `base.pack` of base 63 or later. It was built against base 67. An older base leaves the pack out.
- 20.6 MiB of the packs' spare memory, and 8,000 of the 174,000 cycles that all packs share for sound stages. With many large packs installed there may be too little of either; the page then says so.
- Room on the unit's disk: about 10 MB for a minute of stereo.

## Install

1. Back up your tapes, sounds and packs.
2. Install `butcher.pack`: with open-field's install page (connect over USB, click **add** or **+**, pick the file, confirm with **T1**), or copy it into the unit's `packs` folder in disk mode. On macOS, use an MTP client such as OpenMTP: Finder does not show the unit's disk mode.
3. Restart the unit.
4. Choose a **spare** drum sound that plays the drum sampler with a plain stereo kit. Hold **shift**, press **T1** and choose `butcher`. Press **T1** for its page.

If a pack ever keeps the unit from starting, hold **HELP** while switching it on: it then starts without packs.

## Update

Replace `butcher.pack` the same way and restart. Samples, chops and projects stay.

## Remove

Delete `butcher.pack` and restart. The drum sound plays its kit again. BUTCHER's recordings and projects stay in its folder on the disk, and are there when you install it again. Recordings on the tape stay.
