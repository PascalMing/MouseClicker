"""Generate the multi-resolution application icon used by resource.rc."""

from __future__ import annotations

import math
from pathlib import Path

from PIL import Image, ImageDraw

SIZE = 1024


def rounded_mask(size: int, radius_ratio: float) -> Image.Image:
    mask = Image.new("L", (size, size), 0)
    draw = ImageDraw.Draw(mask)
    radius = int(size * radius_ratio)
    draw.rounded_rectangle((0, 0, size - 1, size - 1), radius=radius, fill=255)
    return mask


def vertical_gradient(size: int, top: tuple[int, int, int], bottom: tuple[int, int, int]) -> Image.Image:
    image = Image.new("RGB", (size, size))
    draw = ImageDraw.Draw(image)
    for y in range(size):
        t = y / (size - 1)
        color = tuple(round(top[i] + (bottom[i] - top[i]) * t) for i in range(3))
        draw.line(((0, y), (size, y)), fill=color)
    return image


def draw_click_rays(draw: ImageDraw.ImageDraw) -> None:
    center_x, center_y = SIZE * 0.735, SIZE * 0.295
    for angle_degrees in (-90.0, -40.0, 8.0):
        angle = math.radians(angle_degrees)
        inner, outer = SIZE * 0.100, SIZE * 0.160
        start = (center_x + math.cos(angle) * inner, center_y + math.sin(angle) * inner)
        end = (center_x + math.cos(angle) * outer, center_y + math.sin(angle) * outer)
        width = int(SIZE * 0.035)
        draw.line((start, end), fill=(251, 191, 36), width=width)
        for point in (start, end):
            cap = width / 2
            draw.ellipse((point[0] - cap, point[1] - cap, point[0] + cap, point[1] + cap),
                         fill=(251, 191, 36))


def draw_pointer(draw: ImageDraw.ImageDraw) -> None:
    points = [
        (0.335, 0.155),
        (0.335, 0.775),
        (0.435, 0.665),
        (0.520, 0.865),
        (0.615, 0.820),
        (0.530, 0.620),
        (0.665, 0.598),
    ]
    scaled = [(x * SIZE, y * SIZE) for x, y in points]
    draw.polygon(scaled, fill=(255, 255, 255))
    draw.line(scaled + [scaled[0]], fill=(15, 23, 42), width=int(SIZE * 0.030), joint="curve")


def main() -> None:
    canvas = Image.new("RGBA", (SIZE, SIZE), (0, 0, 0, 0))
    background = vertical_gradient(SIZE, (37, 99, 235), (29, 64, 175))
    canvas.paste(background, (0, 0), rounded_mask(SIZE, 0.22))

    overlay = Image.new("RGBA", (SIZE, SIZE), (0, 0, 0, 0))
    draw = ImageDraw.Draw(overlay)
    draw_click_rays(draw)
    draw_pointer(draw)
    canvas = Image.alpha_composite(canvas, overlay)

    root = Path(__file__).resolve().parent.parent
    preview = canvas.resize((256, 256), Image.LANCZOS)
    preview.save(root / "res" / "icon-preview.png")
    preview.save(
        root / "res" / "app.ico",
        format="ICO",
        sizes=[(16, 16), (20, 20), (24, 24), (32, 32), (40, 40), (48, 48), (64, 64), (96, 96), (128, 128), (256, 256)],
    )


if __name__ == "__main__":
    main()
