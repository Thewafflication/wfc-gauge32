"""Regenerate the original Gauge32 faces with Pillow and Windows Segoe UI."""

import os
from functools import lru_cache
from math import cos, radians, sin
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

FACES = Path(__file__).resolve().parents[1] / "faces"
FONTS = Path(os.environ["WINDIR"]) / "Fonts"
SCALE = 3
WHITE = "#ffffff"
INK = "#192b3a"
MUTED = "#4c6373"
LINE = "#9aabb6"
TRACK = "#e8eff3"
DIAL = "#f7fafb"


@lru_cache
def font(size, bold):
    name = "segoeuib.ttf" if bold else "segoeui.ttf"
    return ImageFont.truetype(FONTS / name, size * SCALE)


def pixels(items):
    return tuple(round(item * SCALE) for item in items)


class Face:
    def __init__(self, size):
        self.size = size
        self.image = Image.new("RGB", pixels(size), WHITE)
        self.draw = ImageDraw.Draw(self.image)

    def line(self, start, end, color=INK, width=1):
        self.draw.line(pixels((*start, *end)), fill=color, width=SCALE * width)

    def text(self, x, y, label, size=14, color=INK, bold=False):
        self.draw.text(
            pixels((x, y)), label, fill=color, anchor="mm",
            font=font(size, bold)
        )

    def ellipse(self, bounds, fill=None, outline=None, width=1):
        self.draw.ellipse(pixels(bounds), fill=fill, outline=outline,
                          width=width * SCALE)

    def rect(self, bounds, fill, outline=None, width=1):
        self.draw.rectangle(pixels(bounds), fill=fill, outline=outline,
                            width=width * SCALE)

    def save(self, name):
        bitmap = self.image.resize(self.size, Image.Resampling.LANCZOS)
        bitmap.save(FACES / (name + ".bmp"))
        return bitmap


def radial(center, radius, degrees):
    angle = radians(degrees)
    return (center[0] + radius * sin(angle), center[1] - radius * cos(angle))


def dial_ticks(face, center, sweep, count, lead, outer, label_at,
               major_every, label):
    # Gauge32 full-circle values move clockwise from twelve o'clock.
    # On the semicircle, the needle travels from left through up to right.
    for index in range(count + (sweep != 360)):
        direction = lead + sweep * index / count
        major = index % major_every == 0
        end = radial(center, outer, direction)
        start = radial(center, outer - (10 if major else 5), direction)
        face.line(start, end, INK if major else MUTED, 2 if major else 1)
        if major:
            x, y = radial(center, label_at, direction)
            if sweep == 180 and index in (0, count):
                y -= 12
            face.text(x, y, label(index), 15, bold=True)


def round_dial(name, title, count, major_every, label):
    face = Face((224, 224))
    center = (111.5, 111.5)
    face.ellipse((10, 10, 213, 213), DIAL, LINE, 2)
    face.ellipse((15, 15, 208, 208), None, TRACK)
    dial_ticks(face, center, 360, count, 0, 91, 69, major_every, label)
    face.text(112, 139, title, 14, MUTED)
    face.ellipse((107, 107, 116, 116), MUTED)
    return face.save(name)


def pressure_dial():
    face = Face((300, 180))
    center = (149.5, 151)
    face.draw.pieslice(pixels((10, 11, 289, 290)), 180, 360,
                       fill=DIAL, outline=LINE, width=2 * SCALE)
    dial_ticks(face, center, 180, 32, -90, 125, 101, 4, lambda n: str(n * 5))
    face.text(150, 112, "PRESSURE", 15, MUTED, True)
    face.text(150, 131, "psi", 14, MUTED)
    face.ellipse((145, 147, 154, 156), MUTED)
    return face.save("pressure-160-psi")


def horizontal_scale():
    face = Face((320, 96))
    face.rect((23, 15, 296, 47), TRACK, MUTED)
    for value in range(0, 101, 5):
        x = 24 + 272 * value / 100
        major = value % 25 == 0
        face.line((x, 51), (x, 61 if major else 56), MUTED)
        if major:
            face.text(x, 73, str(value), 14)
    face.text(160, 88, "LEVEL  %", 12, MUTED, True)
    return face.save("horizontal-level")


def vertical_scale(name, title, left, right):
    face = Face((144, 180))
    face.text(72, 12, title, 14, MUTED, True)
    face.rect((left - 1, 25, right, 158), TRACK, MUTED)
    for value in range(0, 101, 5):
        y = 158 - 132 * value / 100
        major = value % 25 == 0
        x = right + 8
        face.line((x, y), (x + (9 if major else 5), y), MUTED)
        if major:
            face.text(113, y, str(value), 14)
    return face.save(name)


def main():
    assets = [
        ("Clock | seconds",
         round_dial("clock-60", "SEC", 60, 5, lambda n: f"{n:02}")),
        ("Clock | hours",
         round_dial("clock-12", "HOUR", 60, 5, lambda n: str(n // 5 or 12))),
        ("Circular dial | percent",
         round_dial("dial-percent", "%", 50, 5, lambda n: str(2 * n))),
        ("Pressure | 0 to 160 psi", pressure_dial()),
        ("Horizontal level | percent", horizontal_scale()),
        ("Tank level | percent",
         vertical_scale("tank-level", "LEVEL  %", 24, 72)),
        ("Thermometer | 0 to 100 \u00b0C",
         vertical_scale("thermometer-celsius", "TEMP  \u00b0C", 42, 62)),
    ]
    sheet = Image.new("RGB", (1064, 920), TRACK)
    draw = ImageDraw.Draw(sheet)
    title_font = ImageFont.truetype(FONTS / "segoeuib.ttf", 28)
    label_font = ImageFont.truetype(FONTS / "segoeui.ttf", 18)
    draw.text((20, 15), "Gauge32 face library", font=title_font, fill=INK)
    for index, (label, bitmap) in enumerate(assets):
        x = 20 + 348 * (index % 3)
        y = 64 + 282 * (index // 3)
        draw.rectangle((x, y, x + 327, y + 265), fill=WHITE)
        draw.text((x + 12, y + 10), label, font=label_font, fill=INK)
        sheet.paste(bitmap, (x + (328 - bitmap.width) // 2,
                             y + 36 + (224 - bitmap.height) // 2))
    sheet.save(FACES / "catalog.png", optimize=True)


if __name__ == "__main__":
    main()
