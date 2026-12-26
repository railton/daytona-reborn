#!/usr/bin/env python3
"""The game's icon, from the logo (assets/logo.png): its gold D, on the
logo's blue oval with a checkered flag and a red stripe. The whole logo
cannot be read at an icon's size.

    docker run --rm -u "$(id -u):$(id -g)" -v "$PWD:/src" -w /src chevette-h3d \\
        python3 scripts/make_icon.py [PREVIEW.png]

Writes the Android launcher icon (an adaptive icon: background, foreground
and monochrome layers, platform/mobile/android/app/src/main/res/), the
Linux and macOS one (platform/linux/daytona.png), the Windows one
(src/app/windows/daytona.ico) and, given a file name, a preview of them.
"""
import math
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter
from scipy import ndimage

SS = 4            # supersampling
RES = Path('platform/mobile/android/app/src/main/res')
DENSITIES = {'mdpi': 108, 'hdpi': 162, 'xhdpi': 216, 'xxhdpi': 324, 'xxxhdpi': 432}
NAVY, BLUE, SKY, GOLD, RED = (11, 28, 58), (22, 90, 160), (76, 154, 208), (240, 184, 62), (205, 20, 45)


def vertical_gradient(size, top, bottom):
    t = np.linspace(0, 1, size)[:, None, None]
    g = np.array(top, float) * (1 - t) + np.array(bottom, float) * t
    return Image.fromarray(np.repeat(g, size, axis=1).astype(np.uint8), 'RGBA')


def letter():
    """The logo's D, cut out: its picture, its outline's mask and its counter's."""
    logo = np.asarray(Image.open('assets/logo.png').convert('RGBA')).astype(int)
    r, g, b, a = (logo[..., i] for i in range(4))
    gold = ndimage.binary_opening((r > 150) & (r - b > 70) & (g > 70) & (g - b > 10) & (a > 200))
    labels, n = ndimage.label(gold)
    # the D: the large gold shape furthest to the left that is a letter's size
    boxes = ndimage.find_objects(labels)
    size = ndimage.sum(gold, labels, range(1, n + 1))
    letters = [i for i in range(n) if size[i] > 6000 and boxes[i][1].stop - boxes[i][1].start < logo.shape[1] * 0.2]
    i = min(letters, key=lambda k: boxes[k][1].start)
    box = tuple(slice(s.start - 4, s.stop + 4) for s in boxes[i])
    body = ndimage.binary_closing(labels[box] == i + 1, iterations=2)
    solid = ndimage.binary_fill_holes(body)
    smooth = lambda m: Image.fromarray((m * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(0.7))
    return Image.fromarray(logo[box][..., :3].astype(np.uint8)), smooth(solid), smooth(solid & ~body)


D_PICTURE, D_SOLID, D_COUNTER = letter()


def oval(n, cx, cy, rx, ry, turn):
    """How far each pixel is out of a turned oval's centre: 1 on its edge."""
    y, x = np.mgrid[0:n, 0:n].astype(float) / n
    c, s = math.cos(turn), math.sin(turn)
    u, v = (x - cx) * c + (y - cy) * s, -(x - cx) * s + (y - cy) * c
    return np.hypot(u / rx, v / ry)


def background(n):
    img = vertical_gradient(n, (30, 58, 116, 255), (6, 12, 30, 255))
    glow = Image.new('L', (n, n), 0)
    ImageDraw.Draw(glow).ellipse((n * 0.20, n * 0.20, n * 0.80, n * 0.80), fill=100)
    img.paste((70, 140, 255, 255), (0, 0), glow.filter(ImageFilter.GaussianBlur(n * 0.08)))
    return img


def foreground(n, mono=False):
    img = np.zeros((n, n, 4), np.uint8)
    d = oval(n, 0.5, 0.485, 0.315, 0.262, -0.42)
    if mono:
        img[(d < 1) & (d > 0.86)] = 255
    else: # the logo's oval: navy edges, light blue lines, a gold streak
        for edge, colour in ((1.0, NAVY), (0.95, SKY), (0.915, BLUE), (0.85, GOLD), (0.805, BLUE), (0.745, SKY), (0.71, NAVY)):
            img[d < edge] = (*colour, 255)
    # the flag, waving across the oval's top
    y, x = np.mgrid[0:n, 0:n].astype(float) / n
    wave = y - (0.352 - 0.30 * (x - 0.5) - 0.022 * np.sin((x - 0.3) * 15))
    cell = 0.043
    inside = (d < (0.80 if mono else 0.69)) & (wave > -1.5 * cell) & (wave < 2.5 * cell)
    white = (np.floor((x + wave * 0.35) / cell) + np.floor(wave / cell + 9.5)) % 2 == 0
    img[inside & white] = (246, 249, 255, 255)
    img = Image.fromarray(img, 'RGBA')
    draw = ImageDraw.Draw(img)
    # the D, a navy rim round it
    wide = int(n * 0.375)
    size = (wide, round(wide * D_SOLID.height / D_SOLID.width))
    at = (int(n * 0.505 - size[0] / 2), int(n * 0.475 - size[1] / 2))
    solid, counter = Image.new('L', (n, n), 0), Image.new('L', (n, n), 0)
    crisp = lambda m: m.resize(size, Image.BICUBIC).filter(ImageFilter.GaussianBlur(n * 0.0035)).point(lambda v: min(255, max(0, (v - 96) * 4)))
    solid.paste(crisp(D_SOLID), at)
    counter.paste(crisp(D_COUNTER), at)
    rim = solid.filter(ImageFilter.GaussianBlur(n * 0.013)).point(lambda v: 255 if v > 22 else 0)
    # the red stripe under it
    lean, y0, y1 = 0.02, 0.655, 0.725
    bar = lambda a, b, y0=y0, y1=y1: [(n * (a + lean), n * y0), (n * (b + lean), n * y0), (n * (b - lean), n * y1), (n * (a - lean), n * y1)]
    if mono:
        clear = Image.new('L', (n, n), 0)
        ImageDraw.Draw(clear).polygon(bar(0.255, 0.745, 0.64, 0.74), fill=255)
        img.paste((0, 0, 0, 0), (0, 0), clear)
        img.paste((0, 0, 0, 0), (0, 0), rim)
        draw.polygon(bar(0.28, 0.72), fill=(255, 255, 255, 255))
        img.paste((255, 255, 255, 255), (0, 0), solid)
        img.paste((0, 0, 0, 0), (0, 0), counter)
        return img
    draw.polygon(bar(0.245, 0.755, 0.637, 0.743), fill=(*NAVY, 255))
    draw.polygon(bar(0.27, 0.73), fill=(*RED, 255))
    for x0 in (0.305, 0.665):
        draw.polygon(bar(x0, x0 + 0.03), fill=(255, 255, 255, 255))
    img.paste((*NAVY, 255), (0, 0), rim)
    picture = Image.new('RGB', (n, n))
    picture.paste(D_PICTURE.resize(size, Image.LANCZOS), at)
    img.paste(picture, (0, 0), solid)
    return img


def layer(fn, size, **kw):
    return fn(size * SS, **kw).resize((size, size), Image.LANCZOS)


def desktop(size):
    """The desktops' icon: both layers in a rounded square."""
    n = size * SS
    big = round(n / 0.70)
    img = Image.alpha_composite(background(big), foreground(big))
    cut = (big - n) // 2
    img = img.crop((cut, cut - round(n * 0.02), cut + n, cut - round(n * 0.02) + n))
    mask = Image.new('L', (n, n), 0)
    ImageDraw.Draw(mask).rounded_rectangle((n * 0.02, n * 0.02, n * 0.98, n * 0.98), radius=n * 0.2, fill=255)
    out = Image.new('RGBA', (n, n), (0, 0, 0, 0))
    out.paste(img, (0, 0), mask)
    return out.resize((size, size), Image.LANCZOS)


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
    desktop(256).save('platform/linux/daytona.png', optimize=True)
    sizes = (16, 24, 32, 48, 64, 128, 256)
    desktop(256).save('src/app/windows/daytona.ico', sizes=[(s, s) for s in sizes], append_images=[desktop(s) for s in sizes[:-1]])
    if len(sys.argv) > 1: # a preview: the layers under a circle, a squircle and a rounded square, and themed
        n = 432
        full = Image.alpha_composite(layer(background, n), layer(foreground, n))
        sheet = Image.new('RGB', (4 * 300 + 50, 650), (236, 238, 242))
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
        for i, s in enumerate((256, 128, 64, 48, 32, 16)):
            icon = desktop(s)
            sheet.paste(icon, (25 + i * 180 + (120 if i else 0), 340), icon)
        sheet.save(sys.argv[1])


if __name__ == '__main__':
    main()
