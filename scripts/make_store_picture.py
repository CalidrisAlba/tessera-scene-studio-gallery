#!/usr/bin/env python3
"""The store picture, `store.png`, with the bench's own photographs of the plugin's pages in the lead.

    python3 scripts/make_store_picture.py .preview/guition/page-4-light.png
    python3 scripts/make_store_picture.py .preview/guition/page-4-dark.png .preview/guition/page-4-light.png

The plugins repository's `tools/store_image.py` rearranges the bench's tile photographs into a
page of its own for the lead; this script takes the bench's photograph of a whole page as it is,
instead: the page you pick, light or dark, framed the same way, on the same ground, with the
plugin's name and summary (translations/en.json, `app`) large at the top left. One page stands
alone on the right; with two, the first stands in front of the second, overlapping at its lower
left. docs/PUBLISHING.md, "The picture on the Plugins page", says what the app takes: PNG, 16:9,
640 x 360 to 2560 x 1440 (1280 x 720 is best), at most 1 MB.

It needs Pillow, which the bench's Python has: run it from the plugins repository, where it also
finds the bench's copy of Roboto, or give a folder of fonts with --font-dir.

Run the bench first (python3 tools/preview.py /path/to/this-repo) and pick a page from its --out
folder: .preview/<board>/page-<n>-<light|dark>.png.
"""
import argparse
import json
import os
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]

try:
    from PIL import Image, ImageDraw, ImageFilter, ImageFont
except ImportError:   # the bench's own Python has Pillow; run there
    python = None
    for candidate in sorted(Path.cwd().glob('tools/.cache/preview-venv/bin/python*')):
        python = candidate
        break
    if python is None:
        raise SystemExit('make_store_picture: needs Pillow; run it from the plugins repository '
                         '(python3 tools/preview.py --setup makes a Python with it there)')
    raise SystemExit(subprocess.run([str(python), __file__, *sys.argv[1:]]).returncode)


WIDTH, HEIGHT = 1280, 720          # what the app takes: 16:9, and sharp on a large display
SCALE = 2                          # drawn at twice the size, then made smaller, for smooth edges
MAX_BYTES = 1024 * 1024
# Tessera's mark (components/smart_display/theme.h, MARK_*): the colours of the glow behind the screens.
MARK = {'blue': (0x00, 0x9F, 0xE3), 'amber': (0xFF, 0xC1, 0x07), 'purple': (0x92, 0x6B, 0xC7), 'green': (0x4C, 0xAF, 0x50)}
GROUND = (242, 242, 239)           # a calm, light ground
INK, MUTED = (17, 17, 17), (92, 96, 104)


def say(text):
    print(text, flush=True)


def font_dirs():
    """Where Roboto may be: --font-dir, TESSERA_TREE, and the copy of Tessera the bench keeps."""
    dirs = []
    for own in (font_dirs.given, os.environ.get('TESSERA_TREE')):
        if own:
            dirs.append(Path(own))
    for pattern in ('tools/.cache/tessera-*/fonts', '*/tools/.cache/tessera-*/fonts',
                    '../tessera-plugins/tools/.cache/tessera-*/fonts'):
        dirs += [p for p in Path.cwd().glob(pattern) if p.is_dir()]
    return dirs


def font(weight, size):
    """Roboto, the screens' own font, from the folders above, else Pillow's own."""
    for folder in font_dirs():
        path = folder / f'Roboto-{weight}.ttf'
        if path.is_file():
            return ImageFont.truetype(str(path), size)
    if not font.warned:
        font.warned = True
        say('make_store_picture: no Roboto found; using Pillow\'s own font '
            '(--font-dir or TESSERA_TREE names a folder with Roboto-*.ttf)')
    try:
        return ImageFont.load_default(size=size)
    except TypeError:   # an older Pillow, whose default font has no size
        return ImageFont.load_default()


font.warned = False


def lines_of(text, face, width, most):
    """`text` in lines no wider than `width`, at most `most` of them (the last one ends in an ellipsis when cut)."""
    words, lines = text.split(), []
    while words and len(lines) < most:
        line = words.pop(0)
        while words and face.getlength(f'{line} {words[0]}') <= width:
            line += ' ' + words.pop(0)
        lines.append(line)
    if words:
        last = lines[-1]
        while last and face.getlength(last + '\u2026') > width:
            last = last.rsplit(' ', 1)[0] if ' ' in last else last[:-1]
        lines[-1] = last.rstrip(' ,.;:') + '\u2026'
    return lines


def mark(draw, x, y, size):
    """Tessera's mark: amber, blue, purple and green, as the top bar of every screen draws it."""
    u = size / 100
    box = lambda a, b, c, d: (x + a * u, y + b * u, x + c * u, y + d * u)
    draw.rounded_rectangle(box(0, 0, 46, 46), 13 * u, fill=MARK['amber'])
    draw.rounded_rectangle(box(53, 0, 100, 62), 13 * u, fill=MARK['blue'])
    draw.rounded_rectangle(box(0, 53, 62, 100), 13 * u, fill=MARK['purple'])
    draw.ellipse(box(69, 69, 100, 100), fill=MARK['green'])


def words(draw, name, summary, left, top, width, bottom):
    """The plugin's name, on one line as large as fits (two lines only when one would be too small), and what it does
    under it, in the colours of a light screen, ending above `bottom` (cut with an ellipsis when it is longer)."""
    for size in range(176, 119, -8):
        title = font(700, size)
        if title.getlength(name) <= width:
            name_lines = [name]
            break
    else:
        # Two lines, no larger than leaves room for two lines of the summary under them.
        most = min(152, int((bottom - top - 80 - 44 - 26 - 2 * 80) / 2.16))
        for size in range(most, 71, -4):
            title = font(700, size)
            name_lines = lines_of(name, title, width, 2)
            if not name_lines[-1].endswith('\u2026'):
                break
    mark(draw, left, top, 80)
    y = top + 80 + 44
    for line in name_lines:
        draw.text((left, y), line, font=title, fill=INK, anchor='lt')
        y += round(size * 1.08)
    y += 26
    # The summary whole, a size smaller where it would be cut, and cut with an ellipsis only at the smallest.
    for size in (60, 54, 48):
        body, step = font(400, size), round(size * 1.33)
        lines = lines_of(summary, body, width, min(3, max(1, (bottom - y) // step)))
        if not lines or not lines[-1].endswith('\u2026'):
            break
    for line in lines:
        draw.text((left, y), line, font=body, fill=MUTED, anchor='lt')
        y += step


def rounded(size, radius):
    mask = Image.new('L', size, 0)
    ImageDraw.Draw(mask).rounded_rectangle((0, 0, size[0] - 1, size[1] - 1), radius, fill=255)
    return mask


def framed(page, width):
    """A page in a display's frame, `width` wide (the frame included): a black bezel with a faint edge of light."""
    bezel = max(10, round(width * 0.022))
    inner_w = width - 2 * bezel
    inner_h = round(page.height * inner_w / page.width)
    screen = page.resize((inner_w, inner_h), Image.LANCZOS)
    size = (width, inner_h + 2 * bezel)
    radius = round(bezel * 1.6)
    frame = Image.new('RGBA', size, (0, 0, 0, 0))
    body = Image.new('RGBA', size, (12, 13, 16, 255))
    frame.paste(body, (0, 0), rounded(size, radius))
    edge = ImageDraw.Draw(frame)
    edge.rounded_rectangle((1, 1, size[0] - 2, size[1] - 2), radius, outline=(70, 74, 84, 255), width=max(2, bezel // 8))
    frame.paste(screen, (bezel, bezel), rounded(screen.size, max(4, round(radius * 0.45))))
    return frame


def shadow(layer, blur, opacity):
    alpha = layer.split()[-1].point(lambda a: a * opacity)
    soft = Image.new('RGBA', layer.size, (0, 0, 0, 0))
    soft.putalpha(alpha)
    pad = blur * 3
    out = Image.new('RGBA', (layer.width + 2 * pad, layer.height + 2 * pad), (0, 0, 0, 0))
    out.paste(soft, (pad, pad))
    return out.filter(ImageFilter.GaussianBlur(blur)), pad


def place(canvas, layer, x, y, lift=28):
    soft, pad = shadow(layer, 46, 0.32)
    canvas.alpha_composite(soft, (x - pad, y - pad + lift))
    canvas.alpha_composite(layer, (x, y))


def picture(pages, name, summary):
    """A thumbnail, as a video has one: the plugin's name large and what it does at the top left, and the rest filled
    with the pages you picked, the first one in front. One page: alone on the right. Two: the first large on the
    right, the second behind it at its lower left."""
    width, height = WIDTH * SCALE, HEIGHT * SCALE
    canvas = Image.new('RGBA', (width, height), GROUND + (255,))
    if len(pages) == 1:
        words(ImageDraw.Draw(canvas), name, summary, 130, 110, 1000, 1300)
        main = framed(pages[0], 960)
        place(canvas, main, width - main.width - 150, round((height - main.height) / 2) + 40)
    else:
        words(ImageDraw.Draw(canvas), name, summary, 130, 110, 1000, 780)
        main = framed(pages[0], 1150)
        x, y = width - main.width - 150, round((height - main.height) / 2) + 30
        place(canvas, main, x, y)
        behind = framed(pages[1], 540)
        place(canvas, behind, x - 290, height - behind.height - 50)
    return canvas.convert('RGB').resize((WIDTH, HEIGHT), Image.LANCZOS)


def save(image, path):
    """PNG, made smaller with a palette when it is over the app's limit."""
    image.save(path, optimize=True)
    if path.stat().st_size > MAX_BYTES:
        image.quantize(colors=256, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.FLOYDSTEINBERG).save(path, optimize=True)
    return path.stat().st_size


def main():
    parser = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    parser.add_argument('pages', type=Path, nargs='+', help='a bench page photograph, .preview/<board>/page-<n>-<light|dark>.png; one or two, the first leads')
    parser.add_argument('--out', type=Path, help='where to write the picture (default <repo>/store.png)')
    parser.add_argument('--name', help='the name at the top left (default translations/en.json, app.name)')
    parser.add_argument('--summary', help='what it does under the name (default translations/en.json, app.summary)')
    parser.add_argument('--font-dir', type=Path, help='a folder with Roboto-*.ttf (default: the bench\'s copy, or TESSERA_TREE)')
    args = parser.parse_args()
    if len(args.pages) > 2:
        raise SystemExit('make_store_picture: one or two pages, no more')
    font_dirs.given = str(args.font_dir) if args.font_dir else None
    app = json.loads((ROOT / 'translations' / 'en.json').read_text(encoding='utf-8')).get('app') or {}
    name, summary = args.name or app.get('name') or 'Scene gallery', args.summary or app.get('summary') or ''
    pages = [Image.open(page).convert('RGB') for page in args.pages]
    out = (args.out or ROOT / 'store.png').resolve()
    size = save(picture(pages, name, summary), out)
    say(f'make_store_picture: {out} ({WIDTH} x {HEIGHT}, {size // 1024} KB)')


if __name__ == '__main__':
    main()
