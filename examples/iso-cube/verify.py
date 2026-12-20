"""Check the two depth-test poses captured by the Studio player."""
from pathlib import Path

def rgb(c):
    return bytes(((c >> 11)*255//31, ((c >> 5) & 63)*255//63, (c & 31)*255//31))

for frame in (0, 6):
    path = Path(f"build/frame-{frame}.ppm")
    header, pixels = path.read_bytes().split(b"255\n", 1)
    assert header == b"P6\n320 240\n" and len(pixels) == 320*240*3
    area = 320*240 - sum(pixels[i:i+3] in (rgb(0x10c4), rgb(0x1967))
                         for i in range(0, len(pixels), 3))
    assert 5000 <= area <= 30000 and pixels[(89*320+160)*3] >= 248
    path.replace(f"build/cube-{frame}.ppm")
    print(f"frame {frame}: {area} geometry pixels")
