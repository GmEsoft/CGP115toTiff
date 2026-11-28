"""Verify BitmapTest's TIFF output with Pillow: python verify_tiff.py <output-prefix>."""

import sys

from PIL import Image


prefix = sys.argv[1]
colors = [
    (255, 255, 255), (0, 255, 255), (255, 0, 255), (0, 0, 255),
    (255, 255, 0), (0, 128, 0), (255, 0, 0), (0, 0, 0), (0, 128, 0),
]

with Image.open(prefix + "-multi.tif") as image:
    assert image.size == (9, 2) and image.n_frames == 2
    assert image.tag_v2[258] == (4,) and image.tag_v2[262] == 3
    assert image.tag_v2[305] == "CGP115toTiff"
    assert image.tag_v2[296] == 3
    assert image.tag_v2[282] == 400 and image.tag_v2[283] == 400
    rgb = image.convert("RGB")
    assert [rgb.getpixel((x, 0)) for x in range(9)] == colors
    assert [rgb.getpixel((x, 1)) for x in range(2)] == colors[2:4]
    image.seek(1)
    rgb = image.convert("RGB")
    assert rgb.getpixel((8, 1)) == colors[1]
    assert rgb.getpixel((0, 0)) == colors[0]

with Image.open(prefix + "-single.tif") as image:
    assert image.size == (9, 1) and image.n_frames == 1
    rgb = image.convert("RGB")
    assert rgb.getpixel((8, 0)) == colors[6]
    assert rgb.getpixel((0, 0)) == colors[0]
