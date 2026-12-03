# What was tested, and how

amps 10 is the sound of amps 3, bit for bit, in hand-written assembly since versions 6 to 8 and a little cheaper again in version 10, with TE's own pages since version 5 and those pages made only when first needed since version 9.

Everything marked "emulator" ran in an emulator of the OP-1 Field, [op1emu](https://github.com/atticusmas/op1emu), which runs the unit's own firmware (OS 1.7.3+0) with open-field's loader. Each run counted ran to its end (op1emu's verdict `RUN-OK`); a run that did not finish counts as a failure. A test in an emulator is not a test on a unit.

## On a unit

The author's own OP-1 Field, with a set of about 25 packs, a guitar through the stock amp engine. amps has been on it since November 2026: version 3 (the first with pages), then 4, 8 and 10. The unit's start log of 2026-11-30 lists version 10's file by its checksum. The author plays it and reports that it sounds great. That is everyday use, not a measured test.

## The sound: the assembly against the C

The sound is written once in C (`amps/amps_dsp.h`) and once in Blackfin assembly, which is what runs on the unit.

- **Nineteen runs, the same hashes.** `amps/tests/sim_amps.cpp` drives porta at its corners and every amp voicing at a low and a high gain, with and without the cabinet, on a guitar-like input (six decaying harmonics, a new strum every 0.2 s with a burst of noise). Built for a computer from the C and for the Blackfin from the assembly, and run in GDB's Blackfin simulator, every run prints the same hash, and the hashes are amps 5's (whose sound was amps 3's). `amps/tests/check.sh` holds the C to those hashes.
- **The shortcuts.** The assembly of amp's power stage uses 16 x 16 products and a folded curve read. `amps/tests/post_bounds_test.cpp` holds each to the C over every input it can meet: **408,126,121 checks, 0 failed**. A wrong version (the clamp one bit too wide) is caught.
- **In the firmware.** A capture build of the pack (a copy that records each call's values, block in and block out) ran in the emulator: **3,500 porta calls and 3,500 amp calls** replayed through the C on a computer gave every block out word for word.

## The cost

Cycles of one 64-frame block, in the Blackfin simulator, summed over the runs:

| Version | porta's five runs | amp's fourteen runs |
| --- | ---: | ---: |
| 5 (C) | 112,451 | 523,778 |
| 6 (porta in assembly) | 78,743 | 523,778 |
| 7 (amp's gain stages in assembly) | 78,743 | 441,460 |
| 8 (amp's whole chain in assembly) | 79,477 | 357,539 |
| 10 | **78,197** | **338,558** |

The card declares 36,000 cycles a block for porta and 64,000 for amp. The most measured in the emulator was 19,205 for porta and 25,627 for amp.

## Soaks (emulator)

| Run | Unit time | What | Result |
| --- | ---: | --- | --- |
| porta | 1,877 s | the author's disk with porta on a sound, the guitar soak's input | clean: no fault, refusal, switch-off or late block. porta 13,473 cycles a block on average, 19,205 at most |
| amp on a synth | 1,875 s | amp on synth slot 3, every model and knob | clean. amp 24,114 on average, 25,627 at most (version 8: 25,517 and 27,029) |
| the whole set, A | 3,644 s | the author's set of 25 packs, six 10-minute parts each booting the disk the part before left, a guitar on the line input, at the unit's timing; seeded gestures, effects picked from TE's lists among them | clean: 25 packs run, 0 left out, no fault or assert |
| the whole set, B | 3,696 s | as A, another seed, a full-scale burst on the line input every minute | clean |

## Gestures (emulator)

- Both effects picked from TE's effect list of a synth sound and from the master's effect list: every knob turned with notes held, the page shown, T3 to switch off and on again. Clean; the pages as in the README.
- porta's knobs on the amp engine's sound and on a synth sound: trim moves 3 a detent of the blue knob, low, high and tape 1 a detent; the trim's meter lights with a guitar on the line input.
- The sound of 15 of the author's packs, amps among them, checked sample for sample with and without each pack: amps changes nothing it is not asked to.

## The pages

- `tests/amps_page.cpp` (in the author's development tree): every part of the two pages found; the words and their alignment; the reels and knobs turn about their own middles; TE's VU lights follow the gain and the grille the cabinet; porta's meter lights all ten at full drive at the place shown and none at another. Two broken copies are caught.
- The pages carry no drawing of their own: every shape is TE's, from the unit's own `delay.svg`, `tape_cassette.svg` and `inputsynth.svg`.
- Since version 9 each page is made at its effect's first block or its page's first show. In the emulator's model of the unit, amps' share of the start fell from 58.7 ms to nothing.

## Firmware bytes

open-field's `tools/publish_check.py --strict`, run with the stock records of OS 1.7.3, flags two 25-byte runs in `amps.pack` that coincide with bytes of the firmware. Both are the saturated ends of the pack's own tanh table (`SOFT_Q15`, round(32767 tanh x) for x from -4 to 4), which `tools/gen_amps_tables.py` computes. The sources, the picture instructions and the tools pass the check.

## Not tested

- A measured test on a unit: the unit's use is everyday playing.
- The master's effect list with porta on a long session on a unit.
- Every model change under a held note: a model change can click.
