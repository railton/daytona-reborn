#!/usr/bin/env python3
"""The game's icon, drawn from shapes only (no font, nothing of the game's):
an italic gold D over a slanted checkered flag, on the home screen's navy
with its neon stripes.

    docker run --rm -u "$(id -u):$(id -g)" -v "$PWD:/src" -w /src chevette-h3d \\
        python3 scripts/make_icon.py [PREVIEW.png]

Writes the Android launcher icon (an adaptive icon: background, foreground
and monochrome layers, platform/mobile/android/app/src/main/res/) and, given
a file name, a preview of it under the launchers' masks.
"""
import math
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

SS = 4            # supersampling
SIZE = 432        # the adaptive icon's layer at xxxhdpi (108 dp); its safe circle: 66 %
RES = Path('platform/mobile/android/app/src/main/res')
DENSITIES = {'mdpi': 108, 'hdpi': 162, 'xhdpi': 216, 'xxhdpi': 324, 'xxxhdpi': 432}
SLANT = 0.24      # the home screen's lean (home_menu.cpp)


def lerp(a, b, t):
    return tuple(int(round(a[i] + (b[i] - a[i]) * t)) for i in range(len(a)))


def vertical_gradient(size, top, bottom):
    t = np.linspace(0, 1, size)[:, None, None]
    g = np.array(top, float) * (1 - t) + np.array(bottom, float) * t
    return Image.fromarray(np.repeat(g, size, axis=1).astype(np.uint8), 'RGBA')


def slant(points, cy):
    return [(x + (cy - y) * SLANT, y) for x, y in points]


def d_shape(x0, y0, x1, y1, stem, bowl):
    """The D's outline and its counter, upright, as polygons."""
    def outline(ax, ay, bx, by, flat):
        cy, ry = (ay + by) / 2, (by - ay) / 2
        mx = ax + flat
        rx = bx - mx
        pts = [(ax, ay), (mx, ay)]
        for k in range(1, 64):
            t = -math.pi / 2 + math.pi * k / 64
            pts.append((mx + rx * math.cos(t), cy + ry * math.sin(t)))
        return pts + [(mx, by), (ax, by)]
    w = x1 - x0
    return outline(x0, y0, x1, y1, w * 0.42), outline(x0 + stem, y0 + bowl, x1 - stem * 1.05, y1 - bowl, w * 0.30)


def background(n):
    img = vertical_gradient(n, (30, 48, 98, 255), (6, 11, 28, 255))
    d = ImageDraw.Draw(img)
    # the neon stripes, top right, leaning as the home screen's
    for k in range(3):  # inside the launchers' safe circle (the middle 61 %)
        x = n * (0.665 + k * 0.042)
        d.polygon(slant([(x, n * 0.27), (x + n * 0.018, n * 0.27), (x + n * 0.018, n * 0.37), (x, n * 0.37)], n * 0.32),
                  fill=(64, 170, 255, 170 - k * 45))
    # a faint glow under the D
    glow = Image.new('L', (n, n), 0)
    ImageDraw.Draw(glow).ellipse((n * 0.22, n * 0.28, n * 0.80, n * 0.80), fill=90)
    glow = glow.filter(ImageFilter.GaussianBlur(n * 0.08))
    img.paste((70, 130, 255, 255), (0, 0), glow)
    return img


def foreground(n, mono=False):
    img = Image.new('RGBA', (n, n), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    cy = n * 0.46
    outer, inner = d_shape(n * 0.355, n * 0.295, n * 0.645, n * 0.605, n * 0.088, n * 0.07)
    outer, inner = slant(outer, cy), slant(inner, cy)
    # the checkered flag: a slanted band under the D, two rows
    rows, cols, cell = 2, 10, n * 0.031
    fx, fy = n * 0.335, n * 0.632
    if not mono:
        band = [(fx - cell * 0.3, fy - cell * 0.3), (fx + cols * cell + cell * 0.3, fy - cell * 0.3),
                (fx + cols * cell + cell * 0.3, fy + rows * cell + cell * 0.3), (fx - cell * 0.3, fy + rows * cell + cell * 0.3)]
        d.polygon(slant(band, fy + cell), fill=(8, 12, 26, 255))
    for r in range(rows):
        for c in range(cols):
            if (r + c) % 2 == 0 or mono:
                if mono and (r + c) % 2:
                    continue
            q = [(fx + c * cell, fy + r * cell), (fx + (c + 1) * cell, fy + r * cell),
                 (fx + (c + 1) * cell, fy + (r + 1) * cell), (fx + c * cell, fy + (r + 1) * cell)]
            white = (r + c) % 2 == 0
            if mono and not white:
                continue
            d.polygon(slant(q, fy + cell), fill=(250, 250, 250, 255) if white else (20, 24, 40, 255))
    if mono:
        mask = Image.new('L', (n, n), 0)
        ImageDraw.Draw(mask).polygon(outer, fill=255)
        ImageDraw.Draw(mask).polygon(inner, fill=0)
        img.paste((255, 255, 255, 255), (0, 0), mask)
        return img
    # the D: a dark rim, its gold body (lighter at the top), a thin light edge on its counter
    rim = Image.new('L', (n, n), 0)
    ImageDraw.Draw(rim).polygon(outer, fill=255)
    rim = rim.filter(ImageFilter.MaxFilter(2 * int(n * 0.012) + 1))
    shadow = rim.filter(ImageFilter.GaussianBlur(n * 0.012))
    img.paste((0, 0, 0, 150), (int(n * 0.01), int(n * 0.018)), shadow)
    img.paste((10, 14, 30, 255), (0, 0), rim)
    body = Image.new('L', (n, n), 0)
    ImageDraw.Draw(body).polygon(outer, fill=255)
    ImageDraw.Draw(body).polygon(inner, fill=0)
    gold = vertical_gradient(n, (255, 236, 140, 255), (236, 160, 20, 255))
    img.paste(gold, (0, 0), body)
    counter = Image.new('L', (n, n), 0)
    ImageDraw.Draw(counter).polygon(inner, fill=255)
    hole = counter.filter(ImageFilter.MaxFilter(2 * int(n * 0.012) + 1))
    img.paste((10, 14, 30, 255), (0, 0), Image.fromarray(np.minimum(np.asarray(hole), np.asarray(body.filter(ImageFilter.MaxFilter(3))))))
    img.paste((0, 0, 0, 0), (0, 0), counter)
    return img


def layer(fn, size, **kw):
    return fn(size * SS, **kw).resize((size, size), Image.LANCZOS)


def main():
    for name, px in DENSITIES.items():
        folder = RES / f'mipmap-{name}'
        folder.mkdir(parents=True, exist_ok=True)
        layer(background, px).save(folder / 'ic_launcher_background.png', optimize=True)
        layer(foreground, px).save(folder / 'ic_launcher_foreground.png', optimize=True)
        layer(foreground, px, mono=True).save(folder / 'ic_launcher_monochrome.png', optimize=True)
    any_dpi = RES / 'mipmap-anydpi-v26'
    any_dpi.mkdir(parents=True, exist_ok=True)
    (any_dpi / 'ic_launcher.xml').write_text(
        '<?xml version="1.0" encoding="utf-8"?>\n'
        '<!-- The game\'s icon (scripts/make_icon.py): its layers in the mipmap folders -->\n'
        '<adaptive-icon xmlns:android="http://schemas.android.com/apk/res/android">\n'
        '    <background android:drawable="@mipmap/ic_launcher_background" />\n'
        '    <foreground android:drawable="@mipmap/ic_launcher_foreground" />\n'
        '    <monochrome android:drawable="@mipmap/ic_launcher_monochrome" />\n'
        '</adaptive-icon>\n')
    if len(sys.argv) > 1: # a preview: the layers under a circle, a squircle and a rounded square, and themed
        n = 432
        full = Image.alpha_composite(layer(background, n), layer(foreground, n))
        sheet = Image.new('RGB', (4 * 300 + 50, 350), (236, 238, 242))
        def masked(img, shape):
            m = Image.new('L', (n * SS, n * SS), 0)
            dm = ImageDraw.Draw(m)
            inset = n * SS * 18 / 108  # the launcher shows the middle 72 dp of 108
            box = (inset, inset, n * SS - inset, n * SS - inset)
            if shape == 'circle': dm.ellipse(box, fill=255)
            elif shape == 'squircle': dm.rounded_rectangle(box, radius=(box[2] - box[0]) * 0.36, fill=255)
            else: dm.rounded_rectangle(box, radius=(box[2] - box[0]) * 0.18, fill=255)
            m = m.resize((n, n), Image.LANCZOS)
            out = Image.new('RGBA', (n, n), (0, 0, 0, 0))
            out.paste(img, (0, 0), m)
            return out.crop((72, 72, n - 72, n - 72)).resize((256, 256), Image.LANCZOS)
        themed = Image.alpha_composite(Image.new('RGBA', (n, n), (40, 52, 70, 255)),
                                       Image.fromarray((np.asarray(layer(foreground, n, mono=True)) *
                                                        np.array([0.78, 0.85, 1.0, 1.0])).astype(np.uint8)))
        for i, (img, shape) in enumerate(((full, 'circle'), (full, 'squircle'), (full, 'square'), (themed, 'circle'))):
            sheet.paste(masked(img, shape), (25 + i * 300, 30), masked(img, shape))
        sheet.save(sys.argv[1])


if __name__ == '__main__':
    main()
