"""Draws the Dead Hour app icon and writes every size the builds need.

    python -I Art/Icon/make_icon.py

Writes Art/Icon/DeadHour_Icon_1024.png, Build/Windows/Application.ico (EXE icon)
and Build/Android/res/drawable*/icon.png (UBT copies Build/Android over the engine's res).
Motif: a cracked clock stopped at midnight in front of a blood moon, with blood running off it.
"""
import math
import os
import random

from PIL import Image, ImageDraw, ImageFilter

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
S = 2048  # drawn at 2x, scaled down for smooth edges
C = S / 2

BONE = (232, 224, 204, 255)
BONE_DARK = (150, 140, 120, 255)
BLOOD = (150, 8, 8, 255)
BLOOD_HI = (205, 24, 18, 255)


def radial(size, inner, outer, cx, cy, radius):
    img = Image.new("RGBA", (size, size))
    px = img.load()
    for y in range(size):
        for x in range(size):
            t = min(1.0, math.hypot(x - cx, y - cy) / radius)
            t = t * t
            px[x, y] = tuple(int(inner[i] + (outer[i] - inner[i]) * t) for i in range(3)) + (255,)
    return img


def draw_icon():
    # background: dark red core fading to near black (drawn small, it is smooth anyway)
    bg = radial(256, (70, 10, 10), (10, 9, 12), 128, 110, 190).resize((S, S), Image.BICUBIC)
    img = bg.copy()

    # blood moon with a soft glow, a little above and right of the clock
    glow = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    gd = ImageDraw.Draw(glow)
    mx, my, mr = C + 210, C - 250, 560
    gd.ellipse([mx - mr - 120, my - mr - 120, mx + mr + 120, my + mr + 120], fill=(200, 20, 10, 150))
    glow = glow.filter(ImageFilter.GaussianBlur(110))
    img = Image.alpha_composite(img, glow)
    moon = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    md = ImageDraw.Draw(moon)
    md.ellipse([mx - mr, my - mr, mx + mr, my + mr], fill=(168, 22, 14, 255))
    rng = random.Random(7)
    for _ in range(14):  # craters
        a, d = rng.uniform(0, 6.283), rng.uniform(0, mr * 0.8)
        r = rng.uniform(30, 110)
        x, y = mx + math.cos(a) * d, my + math.sin(a) * d
        md.ellipse([x - r, y - r, x + r, y + r], fill=(156, 19, 12, 255))
    img = Image.alpha_composite(img, moon)

    # clock: dark face, bone ring, ticks, both hands on twelve
    cx, cy, R = C - 60, C + 120, 640
    d = ImageDraw.Draw(img)
    shadow = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    ImageDraw.Draw(shadow).ellipse([cx - R - 30, cy - R + 10, cx + R + 50, cy + R + 70], fill=(0, 0, 0, 200))
    img = Image.alpha_composite(img, shadow.filter(ImageFilter.GaussianBlur(40)))
    d = ImageDraw.Draw(img)
    d.ellipse([cx - R, cy - R, cx + R, cy + R], fill=BONE)
    d.ellipse([cx - R + 70, cy - R + 70, cx + R - 70, cy + R - 70], fill=(24, 20, 22, 255))
    for i in range(12):
        a = math.radians(i * 30 - 90)
        r0 = R - 115 if i % 3 else R - 175
        w = 26 if i % 3 else 46
        d.line([cx + math.cos(a) * r0, cy + math.sin(a) * r0, cx + math.cos(a) * (R - 92), cy + math.sin(a) * (R - 92)], fill=BONE, width=w)

    # hands at midnight: the long one a touch off so both read
    def hand(angle_deg, length, width, color):
        a = math.radians(angle_deg - 90)
        ex, ey = cx + math.cos(a) * length, cy + math.sin(a) * length
        bx, by = cx - math.cos(a) * 70, cy - math.sin(a) * 70
        nx, ny = -math.sin(a) * width / 2, math.cos(a) * width / 2
        d.polygon([(bx + nx, by + ny), (ex + nx * 0.25, ey + ny * 0.25), (ex - nx * 0.25, ey - ny * 0.25), (bx - nx, by - ny)], fill=color)

    hand(0, R - 160, 64, BONE)          # minute hand
    hand(0, R - 320, 110, BONE)         # hour hand, both on twelve
    hand(-9, R - 110, 20, BLOOD_HI)     # second hand, a moment before midnight
    hand(171, 150, 34, BLOOD_HI)        # its tail
    d.ellipse([cx - 66, cy - 66, cx + 66, cy + 66], fill=BONE)
    d.ellipse([cx - 28, cy - 28, cx + 28, cy + 28], fill=BLOOD)

    # the face is filling up with blood
    inner = R - 70
    level = cy + inner * 0.5
    deg = math.degrees(math.asin((level - cy) / inner))
    d.chord([cx - inner, cy - inner, cx + inner, cy + inner], deg, 180 - deg, fill=BLOOD)
    rng = random.Random(5)
    half = math.sqrt(inner ** 2 - (level - cy) ** 2) - 50
    x = cx - half
    while x < cx + half - 40:  # wobbly surface
        w = rng.uniform(70, 120)
        d.ellipse([x, level - rng.uniform(12, 26), x + w, level + 26], fill=BLOOD)
        x += w * 0.7

    # and running over the rim: short tapered streaks with a drop at the end
    for deg, length, w in [(68, 150, 70), (80, 250, 86), (91, 190, 78), (102, 290, 92), (114, 140, 66)]:
        a = math.radians(deg)
        x0 = cx + math.cos(a) * (R - 40)
        y0 = cy + math.sin(a) * (R - 40) - 40
        y1 = y0 + length
        d.polygon([(x0 - w / 2, y0), (x0 + w / 2, y0), (x0 + w * 0.3, y1 - w * 0.2), (x0 - w * 0.3, y1 - w * 0.2)], fill=BLOOD)
        d.ellipse([x0 - w * 0.45, y1 - w * 0.6, x0 + w * 0.45, y1 + w * 0.35], fill=BLOOD)
        d.ellipse([x0 - w * 0.25, y1 - w * 0.35, x0 - w * 0.05, y1 - w * 0.12], fill=BLOOD_HI)

    # rim light and a dark vignette so it sits well on any launcher
    vig = radial(256, (0, 0, 0), (0, 0, 0), 128, 128, 181)
    alpha = radial(256, (0, 0, 0), (255, 255, 255), 128, 128, 200).split()[0].point(lambda v: int(v * 0.55))
    vig.putalpha(alpha)
    img = Image.alpha_composite(img, vig.resize((S, S), Image.BICUBIC))
    return img.resize((1024, 1024), Image.LANCZOS)


def main():
    icon = draw_icon()
    out_dir = os.path.dirname(os.path.abspath(__file__))
    icon.save(os.path.join(out_dir, "DeadHour_Icon_1024.png"))

    win = os.path.join(ROOT, "Build", "Windows")
    os.makedirs(win, exist_ok=True)
    icon.convert("RGBA").save(os.path.join(win, "Application.ico"), sizes=[(16, 16), (24, 24), (32, 32), (48, 48), (64, 64), (128, 128), (256, 256)])

    # launcher icons: a rounded square, Android masks or shows it as is
    mask = Image.new("L", (1024, 1024), 0)
    ImageDraw.Draw(mask).rounded_rectangle([0, 0, 1023, 1023], radius=190, fill=255)
    rounded = icon.copy()
    rounded.putalpha(mask)
    for folder, px in [("drawable", 192), ("drawable-ldpi", 36), ("drawable-mdpi", 48), ("drawable-hdpi", 72),
                       ("drawable-xhdpi", 96), ("drawable-xxhdpi", 144), ("drawable-xxxhdpi", 192)]:
        path = os.path.join(ROOT, "Build", "Android", "res", folder)
        os.makedirs(path, exist_ok=True)
        rounded.resize((px, px), Image.LANCZOS).save(os.path.join(path, "icon.png"))
    print("icon written")


if __name__ == "__main__":
    main()
