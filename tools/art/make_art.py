#!/usr/bin/env python3
"""Turns the reference sheets in ref/ into the pictures built into the firmware: src/art_data.cpp.

    pip install opencv-python-headless numpy pillow
    python3 tools/art/make_art.py

Each picture is a palette of up to 256 RGB565 colours plus run-length coded indexes (see src/art.h).
"""
import importlib.util
import os

import cv2
import numpy as np
from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location('cut', os.path.join(HERE, 'cut.py'))
cut = importlib.util.module_from_spec(spec)
spec.loader.exec_module(cut)

ANIMALS = ['cat', 'dog', 'monkey']
CREAM = {}


# ---------------------------------------------------------------- encoding
def rgb565(r, g, b):
    return ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)


def rle(data):
    out, i, n = bytearray(), 0, len(data)
    while i < n:
        j = i
        while j < n and j - i < 129 and data[j] == data[i]:
            j += 1
        if j - i >= 3:
            out += bytes([128 + (j - i) - 2, data[i]])
            i = j
            continue
        j = i
        while j < n and j - i < 128 and not (j + 2 < n and data[j] == data[j + 1] == data[j + 2]):
            j += 1
        out += bytes([j - i - 1]) + bytes(data[i:j])
        i = j
    return bytes(out)


def encode(im, colours, dither=False):
    """im: PIL RGBA or RGB. Index 0 means "see through" when the picture has an alpha channel."""
    rgb = im.convert('RGB')
    alpha = np.array(im.split()[-1]) if im.mode == 'RGBA' else None
    n = colours - (1 if alpha is not None else 0)
    q = rgb.quantize(n, method=Image.MEDIANCUT, dither=Image.NONE)
    if dither:
        q = rgb.quantize(palette=q, dither=Image.FLOYDSTEINBERG)
    pal = q.getpalette()[:n * 3]
    idx = np.array(q).astype(int)
    colours565 = [rgb565(*pal[k:k + 3]) for k in range(0, len(pal), 3)]
    if alpha is not None:
        idx = np.where(alpha < 128, 0, idx + 1)
        colours565 = [0] + colours565
    assert max(colours565) <= 0xFFFF and idx.max() < len(colours565)
    return im.size[0], im.size[1], colours565, rle(idx.astype(np.uint8).tobytes())


# ---------------------------------------------------------------- animals
def poses(name):
    out = []
    for i in range(1, 13):
        rgba, bg = cut.clean(name, i)
        CREAM[name] = bg
        rgba = rgba.astype(np.uint8)
        ys, xs = np.nonzero(rgba[..., 3])
        im = Image.fromarray(rgba, 'RGBA').crop((xs.min(), ys.min(), xs.max() + 1, ys.max() + 1))
        k = min(1.12, 126.0 / max(im.size))
        out.append(im.resize((round(im.width * k), round(im.height * k)), Image.LANCZOS))
    return out


def solid_parts(t):
    """Mask of the biggest thing in the box that stands out from the paper round its edge, holes filled."""
    edge = np.concatenate([t[0], t[-1], t[:, 0], t[:, -1]]).astype(float)
    fg = (np.abs(t.astype(float) - np.median(edge, axis=0)).sum(2) > 34).astype(np.uint8)
    fg = cv2.morphologyEx(fg, cv2.MORPH_CLOSE, np.ones((3, 3), np.uint8))
    num, lab, st, _ = cv2.connectedComponentsWithStats(fg, connectivity=8)
    big = 1 + int(np.argmax(st[1:, 4]))
    cs, _ = cv2.findContours((lab == big).astype(np.uint8), cv2.RETR_EXTERNAL, cv2.CHAIN_APPROX_NONE)
    solid = np.zeros_like(fg)
    cv2.drawContours(solid, cs, -1, 1, -1)
    return solid


def from_tile(name, i, box, size):
    """One loose object out of a tile, on a see-through background, its longer side `size` pixels."""
    t = cut.tile(name, i)[box[1]:box[3], box[0]:box[2]]
    solid = solid_parts(t)
    ys, xs = np.nonzero(solid)
    im = Image.fromarray(np.dstack([t, solid * 255]).astype(np.uint8), 'RGBA')
    im = im.crop((xs.min(), ys.min(), xs.max() + 1, ys.max() + 1))
    k = size / max(im.size)
    return im.resize((round(im.width * k), round(im.height * k)), Image.LANCZOS)


# the wool for each hour: (hue 0..179, saturation x, brightness x) applied to the sheet's teal ball
WOOL = [(105, 1.1, 0.95), (2, 1.25, 0.98), (22, 1.2, 1.12), (88, 1.0, 1.0), (135, 0.85, 0.98), (168, 0.9, 1.08),
        (13, 1.35, 1.08), (60, 0.95, 0.95), (118, 1.0, 0.9), (26, 1.3, 1.1), (145, 0.75, 1.05), (10, 1.0, 0.82)]


def wool_balls(size=34):
    """The balls in the sheet are mostly tangled with paws, so all twelve are the one loose ball, re-dyed."""
    t = cut.tile('cat', 8)[118:168, 28:80]
    hsv = cv2.cvtColor(t, cv2.COLOR_RGB2HSV)
    teal = ((hsv[..., 1] > 70) & (hsv[..., 0] > 70) & (hsv[..., 0] < 105)).astype(np.uint8)
    teal = cv2.morphologyEx(teal, cv2.MORPH_OPEN, cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (9, 9)))
    cs, _ = cv2.findContours(teal, cv2.RETR_EXTERNAL, cv2.CHAIN_APPROX_NONE)
    (cx, cy), r = cv2.minEnclosingCircle(max(cs, key=cv2.contourArea))
    r += 1.5                                              # its dark outline
    x0, y0, d = cx - r, cy - r, 2 * r
    s = 8
    ball = Image.fromarray(t).crop((round(x0), round(y0), round(x0 + d), round(y0 + d)))
    ball = ball.resize((size * s, size * s), Image.BICUBIC)
    disc = Image.new('L', ball.size, 0)
    ImageDraw.Draw(disc).ellipse((s, s, size * s - s - 1, size * s - s - 1), fill=255)
    out = []
    for hue, sat, val in WOOL:
        a = cv2.cvtColor(np.array(ball), cv2.COLOR_RGB2HSV).astype(float)
        a[..., 0] = hue
        a[..., 1] = np.clip(a[..., 1] * sat, 0, 255)
        a[..., 2] = np.clip(a[..., 2] * val, 0, 255)
        dyed = Image.fromarray(cv2.cvtColor(a.astype(np.uint8), cv2.COLOR_HSV2RGB))
        im = Image.new('RGBA', (size * s, (size + 6) * s), (0, 0, 0, 0))
        d2 = ImageDraw.Draw(im)
        px = np.array(dyed)[size * s // 2 - 40:size * s // 2 + 40, size * s // 2 - 40:size * s // 2 + 40]
        thread = tuple(int(v * 0.8) for v in np.median(px.reshape(-1, 3), axis=0))
        t_ = np.linspace(0, 1, 60)                        # the loose end of the wool
        line = [((size * 0.55 + u * size * 0.45) * s, (size * 0.93 + 3.2 * np.sin(u * 5.2) + u * 0.5) * s) for u in t_]
        d2.line(line, fill=thread + (255,), width=int(2.2 * s), joint='curve')
        dyed.putalpha(disc)
        im.alpha_composite(dyed)
        out.append(im.resize((size, size + 6), Image.LANCZOS))
    return out


def banana(size):
    """The monkey sheet only has bananas tucked behind the monkey, so this one is drawn in the same style."""
    s = 8
    im = Image.new('RGBA', (100 * s, 100 * s), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    t = np.linspace(0, 1, 40)

    def bez(a, b, c):
        return [tuple(((1 - u) ** 2 * np.array(a) + 2 * (1 - u) * u * np.array(b) + u * u * np.array(c)) * s) for u in t]

    body = bez((28, 8), (100, 45), (22, 92)) + bez((18, 86), (58, 46), (20, 12))
    d.polygon(body, fill=(250, 207, 62, 255))
    d.line(body + [body[0]], fill=(96, 62, 24, 255), width=5 * s, joint='curve')
    d.line(bez((31, 18), (72, 46), (32, 80)), fill=(255, 232, 130, 255), width=7 * s)
    d.line([(28 * s, 9 * s), (19 * s, 3 * s)], fill=(96, 62, 24, 255), width=9 * s)
    d.ellipse((17 * s, 84 * s, 27 * s, 94 * s), fill=(96, 62, 24, 255))
    im = im.crop(im.getbbox())
    k = size / max(im.size)
    return im.resize((round(im.width * k), round(im.height * k)), Image.LANCZOS)


def items():
    return {
        'cat_hour': wool_balls(),
        'cat_minute': from_tile('cat', 2, (86, 34, 118, 78), 32),
        'dog_hour': from_tile('dog', 9, (14, 86, 66, 118), 36),
        'dog_minute': from_tile('dog', 2, (80, 16, 115, 49), 24),
        'monkey_hour': banana(23),
        'monkey_minute': banana(38),
        'leaf': from_tile('monkey', 1, (8, 14, 40, 44), 24),
    }


# ---------------------------------------------------------------- village
SCENES = {'sunrise': (278, 324), 'day': (746, 324), 'sunset': (278, 766), 'night': (746, 766)}
NUMBERS = [(120, 14), (173, 29), (213, 68), (228, 120), (213, 173), (174, 211), (120, 228), (65, 211), (26, 173), (11, 120),
           (30, 68), (67, 29)]
SKY_BODY = {'sunrise': (59, 92, 15), 'day': (169, 50, 22), 'sunset': (177, 98, 14), 'night': (178, 56, 15)}   # painted sun/moon
# everything above this line is sky: the moving sun and moon pass behind the rest
SKYLINE = [(0, 82), (18, 80), (30, 92), (40, 96), (48, 99), (60, 116), (74, 122), (90, 112), (97, 108), (100, 106), (100, 78),
           (95, 76), (104, 62), (112, 40), (119, 22), (126, 40), (134, 62), (143, 75), (139, 78), (139, 110), (152, 112),
           (168, 108), (186, 99), (202, 95), (218, 96), (240, 92)]


def village():
    sheet = np.array(Image.open(os.path.join(HERE, 'ref', 'village.png')).convert('RGB'))
    out = {}
    for name, (cx, cy) in SCENES.items():
        r = 182
        big = sheet[cy - r:cy + r, cx - r:cx + r].copy()
        s = big.shape[0] / 240.0
        big = cv2.resize(big, (480, 480), interpolation=cv2.INTER_CUBIC)
        yy, xx = np.mgrid[0:480, 0:480]
        dist = np.hypot(xx - 240, yy - 240)
        # the printed numbers and ticks go (the buddy draws its own, as numbers, Roman or ticks)
        blur = cv2.medianBlur(big, 13)
        differs = np.abs(big.astype(int) - blur.astype(int)).sum(2) > 26
        mask = np.zeros((480, 480), np.uint8)
        k = 240.0 / 237.0                                 # NUMBERS were read with a crop 1.5% wider
        for x, y in NUMBERS:
            x2, y2 = 240 + (x - 120) * 2 * k, 240 + (y - 120) * 2 * k
            mask[((np.abs(xx - x2) < 21) & (np.abs(yy - y2) < 17)) & differs] = 255
        mask[(dist > 214) & differs] = 255
        mask[dist > 232] = 255
        mask = cv2.dilate(mask, np.ones((5, 5), np.uint8))
        mask[404:442, 138:342] = 255                      # the painted time label (the buddy draws a live one)
        x, y, rr = SKY_BODY[name]
        cv2.circle(mask, (int(240 + (x - 120) * 2 * k), int(240 + (y - 120) * 2 * k)), rr * 2, 255, -1)
        big = cv2.inpaint(big, mask, 7, cv2.INPAINT_TELEA)
        out[name] = Image.fromarray(cv2.resize(big, (240, 240), interpolation=cv2.INTER_AREA))
    sky = Image.new('L', (240, 240), 0)
    ImageDraw.Draw(sky).polygon(SKYLINE + [(240, 0), (0, 0)], fill=255)
    bits = np.packbits((np.array(sky) > 127).astype(np.uint8), axis=1, bitorder='little')
    return out, bits.tobytes()


# ---------------------------------------------------------------- space
SPACE_K = 120.0 / 141.0                  # sheet pixels to screen pixels: a dial on the sheet has radius 141
SPACE = {  # name: (dial centre, planet radius on screen or 0 = see-through shape)
    'earth': ((192, 323), 48), 'moon': ((512, 323), 47), 'mars': ((832, 323), 46),
    'jupiter': ((192, 743), 50), 'saturn': ((512, 743), 0), 'solar': ((832, 743), 17)}
# loose things, as boxes (x0, y0, x1, y1) in sheet pixels, and the longer side they get on screen
CRAFT = {
    'moon_obj': ('earth', (111, 259, 142, 288), 22), 'earth_sat': ('earth', (106, 346, 159, 387), 38),
    'lunar_sat': ('moon', (435, 257, 478, 308), 40), 'rock_moon': ('moon', (430, 352, 466, 384), 24),
    'phobos': ('mars', (753, 261, 782, 289), 22), 'rock_mars': ('mars', (750, 351, 784, 383), 24),
    'io': ('jupiter', (112, 677, 145, 710), 24), 'rock_trojan': ('jupiter', (106, 771, 146, 809), 25),
    'titan': ('saturn', (433, 681, 466, 712), 24), 'rock_ring': ('saturn', (556, 791, 589, 823), 23),
    'voyager1': ('solar', (744, 674, 794, 750), 48), 'voyager2': ('solar', (738, 766, 830, 832), 52)}


def dial_of(sheet, name):
    (cx, cy), _ = SPACE[name]
    return sheet[cy - 150:cy + 151, cx - 150:cx + 151].astype(float)


def radial(dial):
    """The median colour at each distance from the middle: keeps the glow and the rings, drops all else."""
    yy, xx = np.mgrid[-150:151, -150:151]
    d = np.rint(np.hypot(xx, yy)).astype(int)
    return np.array([np.median(dial[d == r], axis=0) for r in range(151)])


def smooth(prof, inner):
    """A screen-sized profile (radius 0..170) without the thin orbit rings, flat inside `inner`."""
    src = np.array([np.median(prof[max(0, r - 3):r + 4], axis=0) for r in range(len(prof))])
    out = np.array([src[min(int(round(r / SPACE_K)), 136)] for r in range(171)])
    out = np.array([out[max(0, r - 4):r + 5].mean(axis=0) for r in range(171)])
    out[:inner] = out[inner]
    return out


def differs(dial, prof):
    yy, xx = np.mgrid[-150:151, -150:151]
    d = np.clip(np.rint(np.hypot(xx, yy)).astype(int), 0, 150)
    return np.abs(dial - prof[d]).sum(2)


def rgba_of(rgb, alpha, size):
    im = Image.fromarray(np.dstack([rgb, alpha]).astype(np.uint8), 'RGBA')
    ys, xs = np.nonzero(alpha > 40)
    im = im.crop((xs.min(), ys.min(), xs.max() + 1, ys.max() + 1))
    k = size / max(im.size)
    return im.resize((round(im.width * k), round(im.height * k)), Image.LANCZOS)


def craft(sheet, name):
    dial_name, (x0, y0, x1, y1), size = CRAFT[name]
    (cx, cy), _ = SPACE[dial_name]
    dial = dial_of(sheet, dial_name)
    d = differs(dial, radial(dial))[y0 - cy + 150:y1 - cy + 150, x0 - cx + 150:x1 - cx + 150]
    t = sheet[y0:y1, x0:x1]
    fg = (d > 45).astype(np.uint8)
    fg = cv2.morphologyEx(fg, cv2.MORPH_CLOSE, np.ones((3, 3), np.uint8))
    num, lab, st, _ = cv2.connectedComponentsWithStats(fg, connectivity=8)
    big = max(st[1:, 4])
    keep = np.isin(lab, [i for i in range(1, num) if st[i, 4] > big * 0.12]).astype(np.uint8)
    if not name.startswith(('voyager', 'earth_sat', 'lunar_sat')):     # moons and rocks are solid
        cs, _ = cv2.findContours(keep, cv2.RETR_EXTERNAL, cv2.CHAIN_APPROX_NONE)
        cv2.drawContours(keep, cs, -1, 1, -1)
        # cut away the orbit line that runs into them
        keep = cv2.morphologyEx(keep, cv2.MORPH_OPEN, cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (7, 7)))
    if name in ('earth_sat', 'lunar_sat'):                # in front of their planet, so use the drawn outline
        mask = np.zeros(sheet.shape[:2], np.uint8)
        cv2.fillPoly(mask, [np.array(OVER[dial_name], np.int32)], 1)
        keep = mask[y0:y1, x0:x1]
    return rgba_of(t, keep * 255, size)


# the two satellites on the sheet reach over their planet: their outlines, to paint that part back in
OVER = {
    'earth': [(106, 378), (126, 363), (120, 354), (132, 349), (139, 357), (152, 346), (159, 356), (142, 367), (147, 376),
              (147, 386), (137, 384), (130, 373), (113, 388)],
    'moon': [(444, 278), (450, 272), (457, 275), (469, 257), (478, 263), (465, 279), (472, 284), (468, 289), (472, 293),
             (464, 296), (456, 291), (446, 308), (435, 301), (449, 285), (442, 281)]}


def without_craft(sheet, name):
    """The sheet with this dial's moons and satellites painted over, so no piece of one stays in the planet."""
    (cx, cy), radius = SPACE[name]
    dial = dial_of(sheet, name)
    prof = radial(dial)
    out = sheet.copy()
    if name in OVER:
        mask = np.zeros(sheet.shape[:2], np.uint8)
        cv2.fillPoly(mask, [np.array(OVER[name], np.int32)], 255)
        out = cv2.inpaint(out, cv2.dilate(mask, np.ones((3, 3), np.uint8)), 4, cv2.INPAINT_TELEA)
    for dial_name, (x0, y0, x1, y1), _ in CRAFT.values():
        if dial_name != name:
            continue
        for y in range(y0 - 2, y1 + 3):
            for x in range(x0 - 2, x1 + 3):
                d = np.hypot(x - cx, y - cy)
                if name == 'saturn' or d > radius / SPACE_K + 1:
                    out[y, x] = prof[min(int(round(d)), 150)]
    return out


def planet(sheet, name):
    sheet = without_craft(sheet, name)
    (cx, cy), radius = SPACE[name]
    if name == 'saturn':                                  # globe and rings, over whatever is behind
        dial = dial_of(sheet, name)
        flat = radial(dial)
        flat[:90] = flat[90]
        d = differs(dial, flat)
        yy, xx = np.mgrid[-150:151, -150:151]
        alpha = np.clip((d - 14) / 30.0, 0, 1) * (np.hypot(xx, yy) < 80)
        alpha[np.hypot(xx, yy) < 33] = 1
        num, lab, st, _ = cv2.connectedComponentsWithStats((alpha > 0.15).astype(np.uint8), connectivity=8)
        alpha *= lab == 1 + int(np.argmax(st[1:, 4]))
        solid = cv2.morphologyEx((d > 30).astype(np.uint8), cv2.MORPH_OPEN, np.ones((3, 3), np.uint8))
        near = cv2.dilate(solid, np.ones((5, 5), np.uint8))       # no faint grain away from the globe and rings
        alpha *= near | (np.hypot(xx, yy) < 33)
        return rgba_of(dial, alpha * 255, 132)
    glow = 7 if name != 'solar' else 10
    r = (radius + glow) / SPACE_K
    n = int(r) + 2
    t = sheet[cy - n:cy + n + 1, cx - n:cx + n + 1]
    yy, xx = np.mgrid[-n:n + 1, -n:n + 1]
    alpha = np.clip((r - np.hypot(xx, yy)) / (glow / SPACE_K), 0, 1) * 255
    size = 2 * (radius + glow)
    return Image.fromarray(np.dstack([t, alpha]).astype(np.uint8), 'RGBA').resize((size, size), Image.LANCZOS)


def space():
    sheet = np.array(Image.open(os.path.join(HERE, 'ref', 'space.png')).convert('RGB'))
    profiles, pics = {}, {}
    for name, (_, radius) in SPACE.items():
        inner = radius + 8 if name != 'saturn' else 68
        profiles[name] = smooth(radial(dial_of(sheet, name)), inner)
        pics['planet_%s' % name] = planet(sheet, name)
    for name in CRAFT:
        pics[name] = craft(sheet, name)
    return profiles, pics


# ---------------------------------------------------------------- output
def c_array(name, kind, values, per_line, fmt):
    lines = [', '.join(fmt % v for v in values[i:i + per_line]) for i in range(0, len(values), per_line)]
    return 'static const %s %s[] = {\n  %s\n};\n' % (kind, name, ',\n  '.join(lines))


def main():
    body, names, total = [], [], 0

    def add(name, pic):
        nonlocal total
        w, h, pal, data = pic
        body.append(c_array(name + '_pal', 'uint16_t', pal, 12, '0x%04X'))
        body.append(c_array(name + '_px', 'uint8_t', list(data), 24, '%d'))
        body.append('const Art %s = {%d, %d, %s_pal, %d, %s_px, %d};\n' % (name, w, h, name, len(pal), name, len(data)))
        names.append(name)
        total += len(data) + 2 * len(pal)

    for a in ANIMALS:
        for i, im in enumerate(poses(a)):
            add('art_%s_%02d' % (a, i + 1), encode(im, 96))
    it = items()
    for i, im in enumerate(it.pop('cat_hour')):
        add('art_cat_hour_%02d' % (i + 1), encode(im, 48))
    for k, im in it.items():
        add('art_%s' % k, encode(im, 48))
    profiles, pics = space()
    for k, im in pics.items():
        add('art_%s' % k, encode(im, 256 if k.startswith('planet_') else 96))
    for k, prof in profiles.items():
        rgb = [int(round(float(v))) for v in prof.reshape(-1)]
        body.append('const uint8_t art_bg_%s[171 * 3] = {\n  %s\n};\n' % (
            k, ',\n  '.join(', '.join('%d' % v for v in rgb[i:i + 24]) for i in range(0, len(rgb), 24))))
        total += len(rgb)
    scenes, sky = village()
    for k, im in scenes.items():
        add('art_village_%s' % k, encode(im, 256, dither=True))

    decl = ''.join('extern const Art %s;\n' % n for n in names)
    decl += ''.join('extern const uint8_t art_bg_%s[171 * 3];   // colour at each distance from the middle\n' % n for n in SPACE)
    tables = ''.join('static const Art* const %s_POSES[12] = {%s};\n' % (a.upper(), ', '.join('&art_%s_%02d' % (a, i) for i in range(1, 13)))
                     for a in ANIMALS)
    tables += 'static const Art* const CAT_HOURS[12] = {%s};\n' % ', '.join('&art_cat_hour_%02d' % i for i in range(1, 13))
    cream = ''.join('#define ART_%s_BG 0x%04X\n' % (a.upper(), rgb565(*[int(v) for v in CREAM[a]])) for a in ANIMALS)
    src = os.path.join(HERE, '..', '..', 'src')
    with open(os.path.join(src, 'art_data.h'), 'w') as f:
        f.write('#pragma once\n// Made by tools/art/make_art.py from the pictures in tools/art/ref. Do not edit by hand.\n'
                '#include "art.h"\n\n' + cream + '\n' + decl + '\nextern const uint8_t art_village_sky[240 * 30];\n\n' + tables)
    with open(os.path.join(src, 'art_data.cpp'), 'w') as f:
        f.write('// Made by tools/art/make_art.py from the pictures in tools/art/ref. Do not edit by hand.\n'
                '#include "art_data.h"\n\n' + ''.join(body) +
                '\nconst uint8_t art_village_sky[240 * 30] = {\n  %s\n};\n' % ',\n  '.join(
                    ', '.join('%d' % b for b in sky[i:i + 30]) for i in range(0, len(sky), 30)))
    print('%d pictures, %d bytes of art' % (len(names), total + len(sky)))


main()
