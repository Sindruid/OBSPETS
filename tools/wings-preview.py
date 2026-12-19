"""Looks at a flying pet's wings (src/wings.hpp) without OBS.

    python tools/wings-preview.py PACK_DIR OUT.png [--style dragon] [--color 5f8fbf] [--edge auto]
                                  [--span 24] [--cell COL ROW] [--at X Y] [--cw W --ch H] [--scale 4]

Cuts one cell out of the pack's sheet (--cell, the frame it flies in), draws every wing frame with
build_x64/RelWithDebInfo/wings-preview.exe (cmake --build build_x64 --config RelWithDebInfo --target
wings-preview), and saves them side by side on the pet: the far wing behind it, the near wing over
it, as the plugin draws them. --at: the wings' root, in sprite pixels forward of the cell's middle and
up from its bottom (pack.lua's fly.at). The frames are the flap from wings up, then gliding, then the
two half-open ones they unfold through.
"""
import argparse
import pathlib
import subprocess
import sys
import tempfile

from PIL import Image

HERE = pathlib.Path(__file__).resolve().parent
EXE = HERE.parent / "build_x64" / "RelWithDebInfo" / "wings-preview.exe"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("pack")
    ap.add_argument("out")
    ap.add_argument("--style", default="dragon")
    ap.add_argument("--color", default="5f8fbf")
    ap.add_argument("--edge", default="auto")
    ap.add_argument("--span", type=float, default=24)
    ap.add_argument("--cell", type=int, nargs=2, default=[0, 0])
    ap.add_argument("--at", type=float, nargs=2, default=[2, 18])
    ap.add_argument("--cw", type=int, default=0)
    ap.add_argument("--ch", type=int, default=0)
    ap.add_argument("--far", type=float, nargs=2, default=[1, 1], help="the far wing's root, this far forward and up of the near one's")
    ap.add_argument("--scale", type=int, default=4)
    a = ap.parse_args()

    pack = pathlib.Path(a.pack)
    sheet = Image.open(pack / "sheet.png").convert("RGBA")
    cw = a.cw or 46
    ch = a.ch or cw
    col, row = a.cell
    pet = sheet.crop((col * cw, row * ch, (col + 1) * cw, (row + 1) * ch))

    with tempfile.TemporaryDirectory() as td:
        raw = pathlib.Path(td) / "w.rgba"
        r = subprocess.run([str(EXE), a.style, a.color, a.edge, str(a.span), str(raw)], capture_output=True, text=True)
        if r.returncode:
            sys.exit(r.stderr)
        W, H, fw, fh, rx, ry, n = r.stdout.split()
        W, H, fw, fh, n = int(W), int(H), int(fw), int(fh), int(n)
        rx, ry = float(rx), float(ry)
        strip = Image.frombytes("RGBA", (W, H), raw.read_bytes())

    pad = fw
    frames = []
    for i in range(n):
        f = Image.new("RGBA", (cw + 2 * pad, ch + 2 * pad), (0, 0, 0, 0))
        root_x = pad + cw / 2 + a.at[0]
        root_y = pad + ch - a.at[1]
        far = strip.crop((i * fw, fh, (i + 1) * fw, 2 * fh))
        near = strip.crop((i * fw, 0, (i + 1) * fw, fh))
        f.alpha_composite(far, (round(root_x + a.far[0] - rx), round(root_y - a.far[1] - ry)))
        f.alpha_composite(pet, (pad, pad))
        f.alpha_composite(near, (round(root_x - rx), round(root_y - ry)))
        frames.append(f.crop(f.getbbox()) if f.getbbox() else f)
    h = max(f.height for f in frames)
    w = sum(f.width for f in frames) + 6 * (len(frames) + 1)
    out = Image.new("RGBA", (w, h + 12), (92, 104, 118, 255))
    x = 6
    for f in frames:
        out.alpha_composite(f, (x, 6 + h - f.height))
        x += f.width + 6
    out = out.resize((out.width * a.scale, out.height * a.scale), Image.NEAREST)
    out.save(a.out)
    print(a.out, out.size)


if __name__ == "__main__":
    main()
