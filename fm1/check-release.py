"""Check the actual FM-1 voice marker after an early key-up on A08 Halation."""
from PIL import Image


def marker(frame):
    with Image.open(f"build-fm1/release-{frame}.png") as image:
        pixels = image.convert("RGB").load()
        points = [(x, y) for x in range(240) for y in range(40, 132)
                  if pixels[x, y][0] > 210 and pixels[x, y][1] < 120]
    if not points:
        raise AssertionError(f"No voice marker at {frame}")
    return tuple(round(sum(axis) / len(axis)) for axis in zip(*points))


# Halation's T4 runs from the end of Hold at (165, 73) to (231, 128).
for frame, low, high in (("start", 165, 167), ("mid", 185, 201)):
    x, y = marker(frame)
    expected = 73 + (x - 165) * 55 / 66
    if not low <= x <= high or abs(y - expected) > 1:
        raise AssertionError(f"Voice at ({x}, {y}) is off T4 at {frame}")
    print(f"  ok T4 {frame} at ({x}, {y})")
