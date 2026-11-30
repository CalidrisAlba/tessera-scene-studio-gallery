#!/usr/bin/env python3
"""Makes the pictures of preview/ once: eight little gradient swatches, the stand-ins of Scene
Studio's preset pictures that tools/preview.py shows the tiles with (docs/PREVIEW.md). Run it in
the plugin's folder when preview/ is missing:

    python3 scripts/make_preview_images.py

The standard library only; the swatches are plain PNGs a few hundred bytes each.
"""

import struct
import zlib
from pathlib import Path

W, H = 192, 108

# A colour for every key of preview.yaml's pictures, top of the swatch to its bottom.
GRADIENTS = {
    "relax":       ((255, 176, 92),  (178, 84, 40)),    # warm amber
    "sunset":      ((255, 120, 60),  (120, 40, 140)),   # orange into purple
    "energize":    ((210, 235, 255), (120, 170, 240)),  # cool daylight
    "read":        ((255, 230, 180), (235, 200, 150)),  # warm white
    "concentrate": ((190, 220, 255), (140, 180, 230)),  # blue-white
    "nightlight":  ((255, 190, 120), (90, 50, 30)),    # dim amber
    "bloom":       ((255, 160, 180), (110, 60, 130)),   # pink into violet
    "forest":      ((120, 200, 140), (20, 70, 60)),     # green
}


def write_png(path: Path, top, bottom) -> None:
    """A vertical gradient, RGB8, rows top-down in the image and bottom-up in the file."""
    raw = bytearray()
    for y in range(H):
        t = y / (H - 1)
        colour = tuple(round(a + (b - a) * t) for a, b in zip(top, bottom))
        raw += b"\x00" + bytes(colour) * W

    def chunk(kind: bytes, data: bytes) -> bytes:
        whole = kind + data
        return struct.pack(">I", len(data)) + whole + struct.pack(">I", zlib.crc32(whole))

    ihdr = struct.pack(">IIBBBBB", W, H, 8, 2, 0, 0, 0)
    path.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", ihdr)
                     + chunk(b"IDAT", zlib.compress(bytes(raw), 9)) + chunk(b"IEND", b""))


def main() -> None:
    folder = Path(__file__).resolve().parent.parent / "preview"
    folder.mkdir(exist_ok=True)
    for name, (top, bottom) in GRADIENTS.items():
        write_png(folder / f"{name}.png", top, bottom)
        print(f"{folder / f'{name}.png'}")
    print(f"{len(GRADIENTS)} swatches in {folder}")


if __name__ == "__main__":
    main()
