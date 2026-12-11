## @file   make_icon.py
#
#  @brief  Draw the Windows exe icon, a handheld in the design system's dark theme colours
#
#  @date   2026-12-11
#  @author Aryan Kashem
#
#  @details Usage, python packaging/make_icon.py. Writes packaging/gameboy.ico with 16 to 256 pixel sizes, which
#           packaging/gameboy.rc embeds in Gameboy.exe. Needs Pillow

from pathlib import Path

from PIL import Image, ImageDraw

CHARCOAL = "#0f1115"  # dark theme paper
BODY = "#c9a76a"  # dark theme accent
SCREEN = "#171a20"  # dark theme raised paper
LCD = "#e8eaed"  # dark theme ink
SIZES = [16, 24, 32, 48, 64, 128, 256]


def draw(size=256):
    image = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    pen = ImageDraw.Draw(image)
    s = size / 256
    box = lambda x0, y0, x1, y1: [round(x0 * s), round(y0 * s), round(x1 * s), round(y1 * s)]

    pen.rounded_rectangle(box(40, 8, 216, 248), radius=round(28 * s), fill=BODY)
    pen.rounded_rectangle(box(60, 28, 196, 132), radius=round(10 * s), fill=SCREEN)
    pen.rectangle(box(80, 46, 176, 114), fill=LCD)
    pen.rectangle(box(70, 168, 118, 184), fill=CHARCOAL)  # d-pad
    pen.rectangle(box(86, 152, 102, 200), fill=CHARCOAL)
    pen.ellipse(box(160, 150, 188, 178), fill=CHARCOAL)  # A and B
    pen.ellipse(box(132, 174, 160, 202), fill=CHARCOAL)
    return image


def main():
    out = Path(__file__).with_name("gameboy.ico")
    draw().save(out, sizes=[(n, n) for n in SIZES])
    print("wrote", out)


if __name__ == "__main__":
    main()
