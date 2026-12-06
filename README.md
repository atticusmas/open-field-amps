# amps

[![Ko-fi: tips welcome](https://img.shields.io/badge/Ko--fi-tips%20welcome-FF5E5B?logo=ko-fi&logoColor=white)](https://ko-fi.com/antinomicus)

**Two guitar effects in the OP-1 Field's own effect lists.** **porta** is a Porta 424 channel used as a preamp: its trim pushed into op-amp clipping, its two-band EQ, a line amp that breaks up, and the cassette. **amp** is six amp voicings, each with its speaker cabinet.

amps is a pack for [open-field](https://github.com/LaP0573/open-field), on an OP-1 Field running **OS 1.7.3** (the original release, `1.7.3+0`). Version 10, a card of level 10. It changes no place of the firmware: the two effects are asked of open-field's base through the pack's card, and they stand in the unit's effect lists beside TE's own.

| | |
| --- | --- |
| ![porta's page: TE's cassette, the trim's meter](shots/porta.png) | ![amp's page: TE's combo amp](shots/amp.png) |

The screens are from the emulator. Each page is TE's own effect page, put together on the unit from its own pictures: TE's cassette on porta's, TE's combo amp on amp's, the knobs' names and values in the corners in TE's letters.

## Where they are

They are effects, not engines. On a synth or drum sound, shift + T3 opens the effect list: `amp` and `porta` are in it. They are in the master's effect list on the mixer too. T3 shows the effect's page.

**For a guitar:** put the stock `amp` engine on a synth slot with the guitar in the input, then pick `porta` or this pack's `amp` as that slot's effect. The stock engine and this effect share the name `amp`.

Knobs: blue, ochre, grey, orange, from the left.

## porta: a Porta 424 channel

| Knob | Corner | Does |
| --- | --- | --- |
| **trim** (blue) | top left | The mic preamp's gain, 0 to +60 dB, into op-amp clipping at its rails. The harder you push, the more uneven the clipping (more even harmonics), and its slew rounds the top. In the top half of the knob the channel's line amp after the EQ breaks up too. The level comes back down a little as you turn up, so the knob brings grit more than loudness |
| **low** (ochre) | bottom left | The channel's low shelf, 100 Hz, ±10 dB, flat at 50 |
| **high** (grey) | top right | The high shelf, 10 kHz, ±10 dB, flat at 50 |
| **tape** (orange) | bottom right | The cassette: pre-emphasis into tape saturation, the playback head's bump at 70 Hz, the top rolling off from 18 kHz to about 6.5 kHz, wow (0.6 Hz) and flutter (9 Hz). No hiss. 0 is clean |

It is mono, as a portastudio channel is: a stereo sound comes out in the middle.

**The page.** TE's cassette, its reels turning faster and with more wobble as tape goes up. Under TRIM's value is the channel's meter: ten lights for how hard the trim drives the preamp. The sixth (ochre) is the rail, where the clipping begins. The four red ones are 6, 12, 15 and 18 dB into the clip; the last is the most the preamp takes.

The stock Field also has a "porta 4-track" tape style. That is the tape's character on playback; this effect is the channel's preamp, EQ and cassette on the way in. They can stack.

## amp: six voicings with their cabinets

| Knob | Corner | Does |
| --- | --- | --- |
| **model** (blue) | top left | tweed (a pushed small American combo), black (a clean American combo), plexi (a British stack), boost (British chime), lead (a high-gain head), bass |
| **gain** (ochre) | bottom left | The preamp stages' gain |
| **tone** (grey) | top right | Dark to bright, about each voicing's own middle |
| **cab** (orange) | bottom right | 0: the amp's output straight, for a cabinet elsewhere. 100: through its speaker cabinet |

Each voicing has one to three gain stages, each clipping at twice the rate, with coupling and plate filtering between them. Then a tone stack with the voicing's middle, a power stage that sags under load, and the cabinet: a low cut, a low resonance, a middle peak and three poles of top.

**The page.** TE's combo amp: its four knobs turn with yours, its three VU lights light with the gain, and its grille shows while there is a cabinet (cab above 0). The model's name stands top left.

## Good to know

- `off` shows in red at the top of the page while the effect is switched off.
- Each page is made the first time its effect runs or its page is shown, never at the unit's start. A T3 pressed in the same moment the effect is picked can show one black frame.
- Changing amp's model while you play can click.

## Install

You need open-field on the unit, on OS 1.7.3, with a base that runs cards of level 10.

- **The install page:** open open-field's [install page](https://lap0573.github.io/open-field/) in Chrome or Edge, connect the OP-1 Field, and tick amps in the list. Or download `amps.pack` from this repository, press **+**, choose the file and apply.
- **By hand:** put the unit in disk mode, copy `amps.pack` into the folder `packs`, leave disk mode and restart.

To take it off, untick it on the install page, or delete `packs/amps.pack` in disk mode. A sound saved with porta or amp as its effect then plays without it.

## What was tested

- **On a unit:** the author's own OP-1 Field, playing guitar through the stock amp engine. amps has been on it since November 2026 (versions 3, 4, 8 and 10 in turn; version 10's file is the one in the unit's start log of 2026-11-30). The author uses it and reports that it sounds great. That is everyday use, not a measured test.
- **In an emulator** of the unit ([op1emu](https://github.com/atticusmas/op1emu), running the unit's own firmware), with `amps.pack` itself and the author's set of about 25 packs: two 31-minute soaks (porta on a guitar input, amp on a synth sound) and two one-hour soaks of the whole set with restarts, all clean; both effects picked from TE's lists on a sound and on the master, every knob turned; in-firmware captures of 3,500 porta and 3,500 amp calls equal the C on a computer, block for block.
- **On a computer and in a Blackfin simulator:** the hand-written assembly gives the C's sound bit for bit (the same hashes over nineteen runs); the assembly's shortcuts hold to the C over every input they can meet (408 million checks).

[QA.md](QA.md) has the details.

## Size

| | |
| --- | --- |
| `amps.pack` | 26,590 bytes, version 10 |
| SHA-256 | `a4ee9fcee2e5d5340408feca454cabea9565a9a9e2856ed707d533e8d268beda` |
| Pack room on the unit | 21,744 bytes (body 18,856 + lists 2,888) |
| Working memory | porta 5,632 bytes a place, amp 1,536 |
| Declared cost, a 64-frame block | porta 36,000 cycles, amp 64,000 |
| Places of the firmware changed | none |

## Building

[BUILDING.md](BUILDING.md) says how. In short, with open-field cloned beside this repository:

```bash
python -I build.py --open-field ../open-field
```

## Credit

- **open-field**, its base, its loader and its build tools are Faust's ([LaP0573/open-field](https://github.com/LaP0573/open-field), MIT). `build.py` is adapted from the build of Faust's [open-field-packs](https://github.com/LaP0573/open-field-packs) (MIT).

## License

MIT: see [LICENSE](LICENSE).

Not affiliated with Teenage Engineering. "OP-1" and "OP-1 Field" are Teenage Engineering's names, used here only to say which instrument amps runs on. "Porta 424" is TASCAM's name, used to say which channel porta models. No Teenage Engineering firmware, firmware bytes or unit files are in this repository or in `amps.pack`: the pages are instructions the unit follows with its own pictures and its own font. The screenshots show the unit's screen.
