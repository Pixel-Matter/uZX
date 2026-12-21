#!/usr/bin/env python3
"""Draws the macOS DMG window background: drag to Applications, then the Open Anyway steps.

Writes resources/dmg/background.png and background@2x.png; dmgbuild combines the two into
one HiDPI TIFF. The layout matches resources/dmg/settings.py: change both together.

    python3 -B scripts/make_dmg_background.py
"""

from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parent.parent
FONTS = ROOT / "resources" / "fonts"
OUT = ROOT / "resources" / "dmg"

# Window content size and icon centres, in points; settings.py uses the same numbers
WIDTH, HEIGHT = 640, 440
ICON_Y = 150
APP_X, APPLICATIONS_X = 160, 480

BACKGROUND = (241, 245, 249)  # slate-100
TEXT = (30, 41, 59)  # slate-800
MUTED = (71, 85, 105)  # slate-600
RULE = (203, 213, 225)  # slate-300
GREEN = (0, 150, 100)  # the icon's #009664
BUTTON = (255, 255, 255)
BUTTON_EDGE = (148, 163, 184)  # slate-400

STEPS = [
    "Open the app from Applications. macOS can't check it, because Apple",
    "hasn't notarized it: close the message.",
    None,
    "Open System Settings → Privacy & Security, scroll down to Security",
    "and click",
    None,
    "Click Open Anyway again and enter your password.",
]


def font(name: str, size: float, scale: int) -> ImageFont.FreeTypeFont:
    return ImageFont.truetype(str(FONTS / name), round(size * scale))


def draw(scale: int) -> Image.Image:
    s = scale
    img = Image.new("RGB", (WIDTH * s, HEIGHT * s), BACKGROUND)
    d = ImageDraw.Draw(img)

    title = font("Inter-Bold.ttf", 18, s)
    d.text((WIDTH * s / 2, 34 * s), "Drag to Applications to install", font=title, fill=TEXT, anchor="mm")

    # Arrow between the two icons
    x0, x1, y = (APP_X + 84) * s, (APPLICATIONS_X - 84) * s, ICON_Y * s
    head = 16 * s
    d.line([(x0, y), (x1 - head, y)], fill=GREEN, width=6 * s)
    d.polygon([(x1, y), (x1 - head, y - 11 * s), (x1 - head, y + 11 * s)], fill=GREEN)

    d.line([(40 * s, 262 * s), ((WIDTH - 40) * s, 262 * s)], fill=RULE, width=s)

    heading = font("Inter-Bold.ttf", 14, s)
    body = font("Inter-Regular.ttf", 12.5, s)
    number = font("Inter-Bold.ttf", 12.5, s)
    left, text_left = 48 * s, 70 * s
    d.text((left, 278 * s), "First launch", font=heading, fill=TEXT)

    line_h = 18 * s
    y = 304 * s
    step = 1
    new_step = True
    for line in STEPS:
        if line is None:
            y += 6 * s
            new_step = True
            continue
        if new_step:
            d.text((left, y), f"{step}.", font=number, fill=GREEN)
            step += 1
            new_step = False
        d.text((text_left, y), line, font=body, fill=MUTED)
        if line == "and click":
            # A drawing of the Open Anyway button, so the step reads as in System Settings
            bx = text_left + d.textlength(line + " ", font=body)
            label = "Open Anyway"
            bw = d.textlength(label, font=body) + 20 * s
            d.rounded_rectangle(
                [bx, y - 3 * s, bx + bw, y + 16 * s], radius=5 * s, fill=BUTTON, outline=BUTTON_EDGE, width=s
            )
            d.text((bx + 10 * s, y), label, font=body, fill=TEXT)
            d.text((bx + bw + 4 * s, y), "beside the app.", font=body, fill=MUTED)
        y += line_h
    return img


def main() -> None:
    OUT.mkdir(parents=True, exist_ok=True)
    draw(1).save(OUT / "background.png", dpi=(72, 72))
    draw(2).save(OUT / "background@2x.png", dpi=(144, 144))


if __name__ == "__main__":
    main()
