# Building amps

amps is built the way any pack by anyone is built: with open-field's own tools, linker scripts, the base's card header and open-field's profile of OS 1.7.3, and nothing else of open-field. `open-field.json` names the commit of open-field they are taken from. amps changes no place of the firmware, so it has no profile of its own. The build needs no firmware file and reads none.

## What you need

- A checkout of [open-field](https://github.com/LaP0573/open-field) that has the commit `open-field.json` names (`6ecc7388480d451425886ed834e42a9bfa499e4d`, on open-field's `main`). It does not have to stand at that commit: the build takes the files out of the checkout's history with `git archive`.
- The toolchain in that checkout's folder `open-xy/`. open-field's [docs/build.md](https://github.com/LaP0573/open-field/blob/main/docs/build.md) says how to get it. Or name another folder with `--open-xy`.
- Python 3.10 or later. The build uses the standard library only.
- For the checks on a computer: clang++.

## Build

From this repository's folder, with open-field cloned beside it:

```bash
python -I build.py --open-field ../open-field
```

It builds into `out/` (the folder must be new or empty; name another with `--out`), and prints:

```
the same  amps.pack             26590 bytes  a4ee9fcee2e5d5340408feca454cabea9565a9a9e2856ed707d533e8d268beda
room: 21744 bytes of pack room (body 18856 + lists 2888)
```

`the same` means the file came out byte for byte as `built.json` keeps it, and as `amps.pack` at the top of this repository is. It answers 0 then, 1 when the file differs, and 2 when it could not build. The full log of each step is `out/build.log`.

What it does:

1. Makes `out/work`: open-field's `tools/`, `linker/`, `module/build_r6e_card.h` and `profiles/op1f-1.7.3.json` at the named commit, a link to the toolchain, and a copy of `amps/`.
2. Makes the directory of pictures and the card again from `amps/recipe.json` (`tools/pack_build.py pictures` and `card`) and holds each to `amps/amps_pictures.s` and `amps/amps_card.s`.
3. Builds the pack (`tools/pack_build.py build3`) and checks it (`tools/pack_build.py check`). A name the pack wants that no pack offers would leave it out on a unit, so that stops the build.
4. Holds the result to `built.json` and to `amps.pack`.

## Checks on a computer

```bash
amps/tests/check.sh
```

It builds porta's and amp's C (`amps/amps_dsp.h`) for the computer and runs `amps/tests/sim_amps.cpp`: porta at its corners and every amp voicing at a low and a high gain, with and without the cabinet, on a guitar-like input, nineteen runs. Each run's hash must be the kept one: the sound has not changed since version 3. Then `amps/tests/post_bounds_test.cpp` holds the shortcuts the assembly of `amps/amps_post.s` takes to the C over every input they can meet. It should print:

```
sound: the kept hashes, all 19 runs
shortcuts: post_bounds_test: 408126121 checks, 0 failed
```

The assembly itself (`amps_porta.s`, `amps_amp.s`, `amps_post.s`) runs only on the unit's processor. It was held to the same nineteen hashes in a Blackfin simulator, and in the emulated firmware block for block to the C (QA.md).

## The sources

| File | What |
| --- | --- |
| `amps/amps_dsp.h` | The sound in C: porta's channel and amp's voicings. The computer's checks run it; on the unit it is the reference the assembly follows |
| `amps/amps_porta.s`, `amps/amps_amp.s`, `amps/amps_post.s` | The same sound in hand-written Blackfin assembly: porta's block, amp's gain stages, and amp's tone stack, power stage and cabinet |
| `amps/amps.cpp` | The pack: the two effects' process, reset and page functions, and the frame function that makes and draws the pages |
| `amps/recipe.json` | The recipe: its card (level 10), the two effects, their values, their working memory, their pictures |
| `amps/porta.svg.make`, `amps/amp.svg.make` | The pages' picture instructions: the unit puts each page together from its own `delay.svg`, `tape_cassette.svg` and `inputsynth.svg` |
| `amps/amps_face.h` | Where the pages' parts and letters stand, for `amps.cpp` |
| `amps/amps_tables.h` | The curves and filter tables |
| `amps/amps_pictures.s`, `amps/amps_card.s` | Made by open-field's tools from the recipe. Never edit them by hand |
| `amps/tests/` | The checks on a computer |
| `tools/gen_amps_tables.py` | Makes `amps/amps_tables.h` |
| `tools/amps_face.py` | Makes the two `.svg.make` files and `amps/amps_face.h` from a copy of your unit's pictures. Uses `te_compose.py` and `tefont.py` beside it |

## Changing amps

1. Change the source in `amps/`.
2. Give the pack a higher `version` in `amps/recipe.json`.
3. After a change to the tables or the pages, make those files again:

   ```bash
   python3 -I tools/gen_amps_tables.py
   ```

   ```bash
   OPEN_FIELD=../open-field TEFONT_DIR=<your copy of content/display> python3 -I tools/amps_face.py make <your copy of content/display>
   ```

   `tools/amps_face.py made <a folder outside this repository> <your copy of content/display>` writes the two pictures the unit will make, to look at. They are the unit's own art: never put them into this repository.
4. Make the card and the directory of pictures again, in a scratch folder outside this repository, and copy them back:

   ```bash
   mkdir -p /tmp/amps-made && cd /tmp/amps-made
   git -C <your open-field> archive 6ecc7388480d451425886ed834e42a9bfa499e4d tools | tar -x
   cp -R <this repository>/amps amps
   python -I tools/pack_build.py pictures --recipe amps/recipe.json --out amps/amps_pictures.s
   python -I tools/pack_build.py card --recipe amps/recipe.json --out amps/amps_card.s
   cp amps/amps_pictures.s amps/amps_card.s <this repository>/amps/
   ```

5. Run the checks, then build and keep the result (this writes `built.json` and `amps.pack` anew):

   ```bash
   amps/tests/check.sh
   ```

   ```bash
   python -I build.py --open-field ../open-field --out out-new --update
   ```

A change to the sound changes the kept hashes in `check.sh`: say why in the change, and check the assembly against the C again. Never edit `built.json` by hand. Never put the unit's pictures, its font or anything made from them into this repository: the `.svg.make` files hold only places in the unit's own files and our own numbers.

A build on a computer is not a try on a unit. The README says what was tried where.
