# BUTCHER v1.0.0: known limitations

What was and was not checked on a unit: [TESTING.md](TESTING.md).

## Limits

- **60 seconds a recording.** Two are in memory, the sample you play and your last take.
- **A lift can be 20 seconds at most.** The unit drops only into a drum sound's own memory, which holds that much. A longer lift is refused and nothing changes. A kit that gives the sound less room (about 12 seconds for a mono kit) makes the unit stop there; the page then says `CUT OFF`.
- **One last take.** Recording, dropping, truncating, coloring, normalizing and resampling each keep the take they started from, and lose the one before it. The question says so. A project keeps its sound whatever you do.
- **24 chops, one sample at a time**, on every drum sound that plays BUTCHER. 8 voices.
- **Pitch moves the speed too.** There is no time-stretch, no tempo detection and no second bank.
- **OS 1.7.3 only.** BUTCHER reads seven words of that firmware. It writes none.

## Behaviour to know

- **Use a spare drum sound with a plain stereo kit.** The kit under BUTCHER still rules which keys the unit itself chokes, and with a mono kit a lift comes in mono. On the unit's input screen do not press the musical keys: they record over that kit.
- **During a drop the kit's own sample moves aside** and is put back. Give it a second before you choose another kit. If the power goes meanwhile, the unit may keep the lift in place of the kit's sound.
- **Colors are approximations.** A color is heard before the chop's own pitch, filter and envelope. Writing a full minute takes some seconds; the keys go on playing the original. Very quiet takes come out of DIRTY a few dB louder.
- **A resampled take holds BUTCHER alone**: no tape, no input, no effects of the unit. If it says `DISTORTED`, lower LEVEL and play again. To record effects and tape too, choose "what you hear" as the input and use RECORD.
- **The monitor stays silent** when the unit's own input key already plays the input, when the source is the unit itself, and for the built-in microphone while the speaker is on. With USB it is part of what the unit sends to the computer; a computer that plays its input back would loop.
- **`MONITOR: NO ROOM`** means that other packs have taken the shared budget for sound stages. Recording works, and the unit's own input key still lets you hear the input.
- **Saving waits** for your playing and for the tape. A recording that is not stored yet is lost with the power; the lamp at the end of the line above the knobs shows how it stands.
- **While a sequencer plays, the chosen chop follows it**, on EDIT too. Stop it to edit one chop.
- **Eight pitched and filtered voices** take about a seventh of the processor (estimated). With heavy effects and many packs, use fewer.
