#!/usr/bin/env python3
"""amps' two pages (amps/porta.svg.make, amps/amp.svg.make, amps/amps_face.h), v5: put together on the unit from its
own pictures, as TE draws its own effect pages.

  OPEN_FIELD=<checkout> python3 -I tools/amps_face.py make [display]       writes the three files
  OPEN_FIELD=<checkout> python3 -I tools/amps_face.py made DIR [display]   the pictures the unit makes, into DIR (never a repository)

`display` is a copy of the unit's own content/display (default: UNIT_DISPLAY). OPEN_FIELD names a checkout of open-field: its
tools/picture_map.py and picture_make.py are read. The instructions are of the second kind (open-field's docs/base.md): the pack carries numbers and bytes of ours,
and the unit puts each page together from its own delay.svg, inputsynth.svg and tape_cassette.svg every time it makes
it. Without the display folder `make` keeps the files as they are.

Both pages are TE's effect page (delay.svg, lofi.svg, mllp.svg lay theirs out so): a drawing in the middle and the
four knobs in the corners, each knob's name in TE's 10 px letters in the colour TE gives that corner (blue top left,
grey top right, ochre bottom left, red bottom right: delay's RANGE, FEEDBACK, SPEED, INPUT) and its value under it in
TE's 35 px figures (the corner's value as delay draws its FEEDBACK and SPEED). Every letter is the unit's own
(op1f_text on a placeholder); every drawing is TE's, moved and recoloured, never redrawn.

amp: TE's own combo amp (inputsynth.svg `speaker`: the cabinet, its strip, handle, feet and input jack; the grille as a
group `gr`, shown while cab is up; TE's three VU lights `vu` as `j0`..`j2`, lit with the gain), without its "fame"
script and its VOL COMP TONE DRIVE words. TE's four knobs on the strip (`knobs`, as `k0`..`k3`) turn with the four
values. MODEL's value is the voicing's name in TE's 15 px letters (tweed, black, plexi, boost, lead, bass).

porta: TE's own cassette (tape_cassette.svg: the tape on the hubs, the reels `reelleft`/`reelright` as `rl`/`rr`, which
turn faster and with more wobble the more tape there is, the window, the shell with its screws and the 4 of a
four-track), without TE's play mark and speed figure. Under TRIM's value, TE's level ladder (delay.svg `meter_bg`,
`meter`, made 0.8, as `m0`..`m9` from the bottom): how hard the trim drives the preamp, the sixth (ochre) at the rail
where the clipping begins, the last four red, +6, +12, +15 and +18 dB into the clip.

On both, `off` (red, 10 px, top middle) while the effect is switched off.
Every id of the unit's pictures is left out: the parts the code finds are ours alone.
"""
import math, os, sys
from pathlib import Path
OPEN_FIELD = os.environ.get('OPEN_FIELD')                  # a checkout of open-field: its tools/picture_map.py, picture_make.py
if not OPEN_FIELD:
    sys.exit('amps_face: name a checkout of open-field in OPEN_FIELD (its tools/ are read)')
sys.path.insert(0, str(Path(OPEN_FIELD) / 'tools'))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))   # te_compose.py and tefont.py, beside this file
from te_compose import (Pic, Page, at_move, te_width, text_box, check_words, made_picture, find_display, read_stock,
                        q10, MARKERS)

HERE = Path(__file__).resolve().parent.parent              # this repository
OUT_PORTA = HERE / 'amps' / 'porta.svg.make'
OUT_AMP = HERE / 'amps' / 'amp.svg.make'
OUT_H = HERE / 'amps' / 'amps_face.h'

# The unit's own pictures the pages are made from: name, bytes, CRC-32 (OS 1.7.3's own files).
DELAY, INPUTSYNTH, CASSETTE = ('delay.svg', 19475, 'c665bcb5'), ('inputsynth.svg', 45600, 'd7a5906a'), ('tape_cassette.svg', 6384, 'f5c19dd7')
STOCK = {'porta': [DELAY, CASSETTE], 'amp': [DELAY, INPUTSYNTH]}   # each page names only the pictures it takes from
DLY, ART = 0, 1

PT_LIGHTS = 10
MODELS = ['tweed', 'black', 'plexi', 'boost', 'lead', 'bass']
# in rails (4096 a rail): -18 dB .. +18 dB. The preamp's drive is held at 32767 (to_rails, +18 dB over the rail), so the
# top light is that limit and the ninth +15 dB (amps 4).
LIGHT_Q12 = [512, 1024, 1448, 2048, 2896, 4096, 8192, 16384, 23170, 32767]

# TE's effect page (delay.svg): each corner's name, 10 px, in the colour TE gives it there, and its value.
NAME_COL = ['#2B4261', '#8A653C', '#545E69', '#CC1F00']      # by knob: blue (top left), ochre (bottom left), grey (top right), red (bottom right)
VALUE_COL = '#A2A4A6'                                       # delay's FEEDBACK and SPEED figures
WORD_COL = '#3C6087'                                        # delay's small blue value (RANGE's 250 MS)
OFF_COL = '#E52817'
# knob k (blue, ochre, grey, red) -> its corner: (name x, name top, value x, value top, align)
CORNER = {0: (13.5, 7.2, 13.5, 22.5, 'left'),             # top left: delay's RANGE and its value
          2: (461.0, 7.1, 467.5, 36.0, 'right'),           # top right: FEEDBACK, its figures moved below markers' box
          1: (13.5, 122.5, 13.5, 145.0, 'left'),           # bottom left: SPEED and its figures
          3: (468.4, 122.6, 467.5, 145.0, 'right')}        # bottom right: INPUT's place, a value under it
BIG = 35                                                   # TE's large figures (delay, master, the amp page's level)
NAMES = {'porta': ['trim', 'low', 'high', 'tape'], 'amp': ['model', 'gain', 'tone', 'cab']}
OFF_XY = (240, 1.5)

# porta's cassette: TE's (131.5..341.6 x 30..160 in tape_cassette.svg) put in the middle, a little lower
CAS_AT = (1.0, 131.5, 30.0, 135.0, 44.0)
REELS = [(193.6, 89.6), (279.3, 89.6)]                    # the reels' middles in tape_cassette.svg
# the drive's ladder: delay's (439..452.1 x 145.1..204.9), 0.8 of it, under TRIM's value
LAD_SCALE, LAD_AT = 0.8, (16.0, 70.0)
LIGHT_COL = ['#CDD0C2'] * 5 + ['#8A653C'] + ['#CC1F00'] * 4
LADDER_OFF = '#373D42'
# amp's knobs on TE's strip: middles (192.5 + 32.5 k, 56.5); TE draws each pointer at nine o'clock
KNOB_C = [(192.5 + 32.5 * k, 56.5) for k in range(4)]


def corner_words(kind, k):
    """Every word corner k can show: its name and each of its values."""
    if kind == 'amp' and k == 0:
        return MODELS
    return [str(v) for v in range(101)]


def build(stock, kind):
    """stock: the texts of STOCK[kind]'s pictures, in its order."""
    dly, art = (Pic(t) for t in stock)
    AMP = CAS = ART
    amp = cas = art
    p = Page(stock, STOCK[kind])
    root_end = stock[DLY].index('>', stock[DLY].index('<svg')) + 1
    p.stretch(DLY, 0, root_end)                            # the head of delay.svg's picture and its black ground
    p.part(DLY, dly.find('bg'))
    face = {}
    if kind == 'amp':
        sp = amp.find('speaker')
        for i in (0, 1, 2, 4, 5, 6, 7, 9, 10, 11, 12):     # cabinet, strip, handle, mounts, feet, jack, the VU's dark lights
            p.part(AMP, sp.children[i])
        p.group('gr')                                      # the grille: 108 of TE's red squares
        p.part(AMP, sp.children[3])
        p.end()
        vu = amp.find('vu')
        for i in range(3):                                 # lit from the bottom: two teal, the red one on top
            p.group('j%d' % i)
            p.part(AMP, vu.children[i])
            p.end()
        knobs = amp.find('knobs')
        for k in range(4):
            p.group('k%d' % k)
            p.part(AMP, knobs.children[k])
            p.end()
        p.solid('amp', (147.5, 12.5, 332.5, 216))
        face['knobs'] = KNOB_C
    else:
        at = at_move(*CAS_AT)
        s, sx, sy, x, y = CAS_AT
        for c in cas.root.children:
            cid = c.id or ''
            if c.tag == 'path' and 'd' in c.attrs and len(c.attrs['d']) < 16:
                continue                                   # TE's four empty paths (a move alone)
            if cid.startswith('play_x5F_indicator') or cid.startswith('tapespeed'):
                continue                                   # the play mark and the speed figure are the tape screen's
            if cid == 'reelleft':
                p.group('rl'); p.part(CAS, c, at); p.end()
            elif cid == 'reelright':
                p.group('rr'); p.part(CAS, c, at); p.end()
            else:
                p.part(CAS, c, at)
        dx, dy = x - s * sx, y - s * sy
        face['reels'] = [(rx + dx, ry + dy) for rx, ry in REELS]
        p.solid('cassette', (131.5 + dx, 30 + dy, 341.6 + dx, 160 + dy))
        # TE's ladder, made smaller, under TRIM's value: the dark rungs, then the lit ones in groups of ours
        lat = at_move(LAD_SCALE, 439.0, 145.1, LAD_AT[0], LAD_AT[1])
        for c in dly.find('meter_x5F_bg').children:
            p.part(DLY, c, lat, {'stroke': LADDER_OFF})
        lit = dly.find('meter').children                   # m9 (top) .. m0 (bottom)
        for i in range(PT_LIGHTS):
            p.group('m%d' % i)
            p.part(DLY, lit[PT_LIGHTS - 1 - i], lat, {'stroke': LIGHT_COL[i]})
            p.end()
        p.solid('ladder', (LAD_AT[0] - 1, LAD_AT[1] - 1, LAD_AT[0] + LAD_SCALE * 13.1 + 1, LAD_AT[1] + LAD_SCALE * 59.8 + 1))
    # the corners: names and values, the unit's own letters
    places = {}
    for k in range(4):
        nx, ny, vx, vy, align = CORNER[k]
        name = NAMES[kind][k]
        p.holder('n%d' % k, nx, ny, NAME_COL[k], 10, align=align, words=(name,))
        places['name %d' % k] = [(name, text_box(nx, ny, 10, name, align))]
        h = 15 if (kind == 'amp' and k == 0) else BIG
        col = WORD_COL if h == 15 else VALUE_COL
        p.holder('v%d' % k, vx, vy, col, h, align=align)
        places['value %d' % k] = [(w, text_box(vx, vy, h, w, align)) for w in corner_words(kind, k)]
    p.holder('of', OFF_XY[0], OFF_XY[1], OFF_COL, 10, align='centre', words=('off',))
    places['off'] = [('off', text_box(OFF_XY[0], OFF_XY[1], 10, 'off', 'centre'))]
    p.stretch(DLY, stock[DLY].rindex('</svg'), len(stock[DLY]))
    return p, face, places


def check(p, places, kind):
    solids = [(n, b) for n, b, _ in p.solids]
    if kind == 'amp':
        # the amp's top (its handle) stands under OFF: OFF may cross it, nothing else
        bad = check_words({k: v for k, v in places.items() if k != 'off'}, solids)
        bad += check_words({'off': places['off']}, [])
    else:
        bad = check_words(places, solids)
    return bad


def header(faces):
    # sine of a 256th of a turn, in 1024ths, a quarter wave (65 entries): the knobs' and reels' turns
    sine = [q10(math.sin(i * 2 * math.pi / 256)) for i in range(65)]
    kc = faces['amp']['knobs']
    rc = faces['porta']['reels']
    lines = ['// Made by tools/amps_face.py: do not edit.', '#pragma once',
             'enum { PT_LIGHTS = %d, AM_MODELS = %d };' % (PT_LIGHTS, len(MODELS)),
             'static const int PT_LIGHT_Q12[PT_LIGHTS] = { %s };' % ', '.join(str(v) for v in LIGHT_Q12),
             '// sin(i / 256 of a turn) in 1024ths, i = 0 .. 64',
             'static const short AM_SINE[65] = { %s };' % ', '.join(str(v) for v in sine),
             '// the middles the parts turn about, in 1024ths of a pixel: the amp\'s four knobs, the cassette\'s two reels',
             'static const int AM_KNOB_C[4][2] = { %s };' % ', '.join('{ %d, %d }' % (q10(x), q10(y)) for x, y in kc),
             'static const int PT_REEL_C[2][2] = { %s };' % ', '.join('{ %d, %d }' % (q10(x), q10(y)) for x, y in rc)]
    return '\n'.join(lines) + '\n'


def make(display_arg=None):
    display = find_display(DELAY[0], display_arg)
    if display is None:
        print('amps_face: no copy of the unit\'s pictures (a display folder named, or UNIT_DISPLAY): the pages\' files kept as they are')
        return
    faces, datas = {}, {}
    for kind, out in (('porta', OUT_PORTA), ('amp', OUT_AMP)):
        p, face, places = build(read_stock(display, STOCK[kind]), kind)
        bad = check(p, places, kind)
        if bad:
            for b in bad:
                print('amps_face: %s: layout: %s' % (kind, b))
            sys.exit('amps_face: the layout check fails: nothing written')
        data = p.instructions()
        made = made_picture(data, display, 'amps_face')
        faces[kind], datas[kind] = face, (out, data, p, made)
    for kind, (out, data, p, made) in datas.items():
        out.write_bytes(data)
        ours = sum(len(x[1].encode()) for x in p.pieces if x[0] == 'a')
        print('%s: %d bytes of instructions (%d stretches), %d of them ours; makes %d bytes; %d text places' % (
            out.name, len(data), sum(1 for x in p.pieces if x[0] != 'a'), ours, len(made), len(p.texts)))
    OUT_H.write_text(header(faces))


if __name__ == '__main__':
    if sys.argv[1:2] == ['make']:
        make(sys.argv[2] if len(sys.argv) > 2 else None)
    elif sys.argv[1:2] == ['made'] and len(sys.argv) > 2:
        out = Path(sys.argv[2]).resolve()
        if HERE in out.parents or out == HERE:
            sys.exit('the made pictures hold the unit\'s own drawings: write them outside this folder')
        d = find_display(DELAY[0], sys.argv[3] if len(sys.argv) > 3 else None)
        out.mkdir(parents=True, exist_ok=True)
        for kind in ('porta', 'amp'):
            (out / ('amps-%s.svg' % kind)).write_bytes(made_picture(build(read_stock(d, STOCK[kind]), kind)[0].instructions(), d, 'amps_face'))
        print(out)
    else:
        sys.exit(__doc__)
