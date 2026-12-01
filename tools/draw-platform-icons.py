"""Draws the small platform marks a source's properties show by each sign-in (data/icons/*.png).

    python tools/draw-platform-icons.py

32 x 32 PNGs (OBS shows them at 16 x 16, so they stay sharp at 200 % scaling), drawn 8 times bigger
and scaled down. Simple shapes in each platform's colour, not their artwork.
"""
import pathlib

from PIL import Image, ImageDraw

OUT = pathlib.Path(__file__).resolve().parent.parent / "data" / "icons"
S = 32
K = 8   # drawn this many times bigger
N = S * K


def save(img, name):
    OUT.mkdir(parents=True, exist_ok=True)
    img.resize((S, S), Image.LANCZOS).save(OUT / name)


def u(*v):
    return [x * K for x in v]


def twitch():
    im = Image.new("RGBA", (N, N))
    d = ImageDraw.Draw(im)
    purple = (145, 70, 255, 255)
    # a speech bubble with its top left corner cut off and a tail down at the bottom right
    d.polygon(u(7, 2, 29, 2, 29, 19, 22, 26, 16, 26, 12, 30, 12, 26, 3, 26, 3, 7), fill=purple)
    d.polygon(u(8, 5, 26, 5, 26, 17, 21, 22, 15, 22, 11, 26, 11, 22, 6, 22, 6, 8), fill=(0, 0, 0, 0))
    d.polygon(u(8, 5, 26, 5, 26, 17, 21, 22, 15, 22, 11, 26, 11, 22, 6, 22, 6, 8), fill=(255, 255, 255, 255))
    d.rectangle(u(13, 9, 15, 16), fill=purple)
    d.rectangle(u(19, 9, 21, 16), fill=purple)
    save(im, "twitch.png")


def kick():
    im = Image.new("RGBA", (N, N))
    d = ImageDraw.Draw(im)
    d.rounded_rectangle(u(1, 1, 31, 31), radius=6 * K, fill=(83, 252, 24, 255))
    black = (0, 0, 0, 255)
    # a blocky K
    d.rectangle(u(8, 7, 13, 25), fill=black)
    d.polygon(u(13, 14, 18, 7, 24, 7, 17, 16, 24, 25, 18, 25, 13, 18), fill=black)
    save(im, "kick.png")


def youtube():
    im = Image.new("RGBA", (N, N))
    d = ImageDraw.Draw(im)
    d.rounded_rectangle(u(1, 6, 31, 26), radius=6 * K, fill=(255, 0, 0, 255))
    d.polygon(u(13, 11, 13, 21, 22, 16), fill=(255, 255, 255, 255))
    save(im, "youtube.png")


twitch()
kick()
youtube()
print("wrote", ", ".join(sorted(p.name for p in OUT.glob("*.png"))))
