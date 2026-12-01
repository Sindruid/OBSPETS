"""Looks at OBSPETS's 3D estimate of a pet (src/model3d.hpp) without OBS.

    python tools/model3d-preview.py PACK_DIR OUT.png [--cell COL ROW] [--turns N] [--puff P] [--scale S]
                                    [--hide-legs] [--mask] [--brim W] [--disco BEAT] [--up N]

Cuts one cell out of the pack's sheet (the first idle frame unless --cell says), draws it at N turns
with build_x64/RelWithDebInfo/model3d-preview.exe (cmake --build build_x64 --config RelWithDebInfo
--target model3d-preview), and saves the strip scaled up, the flat frame first, on a grey ground. --hide-legs leaves its legs off
(sunk onto where they were, as a stunt shows it); --mask tints the legs it found red in the flat frame.
--brim W puts a made-up hat W pixels wide on its head, to check a hat doesn't upset finding its legs
(the frame grows upward to fit it; its legs are found on the frame without it, as the plugin does).
--disco BEAT lights it as the spin's disco light does at full, on beat BEAT (0-4), on a dark ground.
--up N models it N (1-3) times finer (default 1, as the plugin does: MODEL_UP in src/pet-render.cpp).
"""
import argparse
import os
import pathlib
import re
import subprocess
import sys
import tempfile

from PIL import Image

HERE = pathlib.Path(__file__).resolve().parent
EXE = HERE.parent / "build_x64" / "RelWithDebInfo" / "model3d-preview.exe"


def first_idle_cell(lua: str):
    m = re.search(r"idle\s*=\s*\{[^}]*?cells\s*=\s*\{\s*\{\s*(\d+)\s*,\s*(\d+)", lua, re.S)
    if m:
        return int(m.group(1)), int(m.group(2))
    m = re.search(r"idle\s*=\s*\{[^}]*?row\s*=\s*(\d+)", lua, re.S)
    return (0, int(m.group(1))) if m else (0, 0)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("pack")
    ap.add_argument("out")
    ap.add_argument("--cell", nargs=2, type=int)
    ap.add_argument("--turns", type=int, default=8)
    ap.add_argument("--puff", type=float, default=1.0)
    ap.add_argument("--scale", type=int, default=5)
    ap.add_argument("--hide-legs", action="store_true")
    ap.add_argument("--mask", action="store_true")
    ap.add_argument("--brim", type=int, default=0)
    ap.add_argument("--disco", type=int)
    ap.add_argument("--up", type=int, default=1)
    a = ap.parse_args()
    pack = pathlib.Path(a.pack)
    lua = (pack / "pack.lua").read_text(encoding="utf-8")
    cw, ch = map(int, re.search(r"cell\s*=\s*\{\s*(\d+)\s*,\s*(\d+)", lua).groups())
    col, row = a.cell or first_idle_cell(lua)
    sheet = Image.open(pack / "sheet.png").convert("RGBA")
    frame = sheet.crop((col * cw, row * ch, (col + 1) * cw, (row + 1) * ch))
    bare = None
    if a.brim:   # a top hat: a brim a.brim wide, a crown half that, on the topmost pixel of its head
        ys = [y for y in range(ch) for x in range(cw) if frame.getpixel((x, y))[3] >= 128]
        y0 = min(ys)
        xs = [x for x in range(cw) if frame.getpixel((x, y0))[3] >= 128]
        hx = sum(xs) // len(xs)
        pad = max(0, 7 - y0)
        grown = Image.new("RGBA", (cw, ch + pad))
        grown.alpha_composite(frame, (0, pad))
        bare, frame, ch = grown.copy(), grown, ch + pad
        hat = Image.new("RGBA", (a.brim, 7))
        hat.paste((40, 40, 48, 255), (0, 5, a.brim, 7))
        hat.paste((40, 40, 48, 255), (a.brim // 4, 0, a.brim - a.brim // 4, 5))
        hat.paste((170, 30, 40, 255), (a.brim // 4, 3, a.brim - a.brim // 4, 4))
        frame.alpha_composite(hat, (max(0, hx - a.brim // 2), y0 + pad - 6))
    with tempfile.TemporaryDirectory() as td:
        fin, fout = pathlib.Path(td, "in.rgba"), pathlib.Path(td, "out.rgba")
        fin.write_bytes(frame.tobytes())
        args = [str(EXE), str(fin), str(cw), str(ch), str(fout), str(a.turns), str(a.puff), "0" if a.hide_legs else "1"]
        if bare is not None:
            fbare = pathlib.Path(td, "bare.rgba")
            fbare.write_bytes(bare.tobytes())
            args.append(str(fbare))
        env = dict(os.environ)
        if a.disco is not None:
            env["OBSPET_DISCO"] = str(a.disco)
        env["OBSPET_UP"] = str(a.up)
        r = subprocess.run(args, capture_output=True, text=True, check=True, env=env)
        w, h, sink, up = map(int, r.stdout.split())
        print(r.stderr.strip())
        strip = Image.frombytes("RGBA", (w, h), fout.read_bytes())
        mask = Image.frombytes("L", (cw, ch), pathlib.Path(str(fout) + ".mask").read_bytes())
    if a.mask:
        red = Image.new("RGBA", (cw, ch), (255, 40, 40, 255))
        frame = Image.composite(red, frame, mask.point(lambda v: 255 if v else 0))
    frame = frame.resize((cw * up, ch * up), Image.NEAREST)
    W = w // a.turns
    canvas = Image.new("RGBA", (W * (a.turns + 1), h), (18, 16, 26, 255) if a.disco is not None else (96, 100, 110, 255))
    canvas.alpha_composite(frame, ((W - cw * up) // 2, 0))
    canvas.alpha_composite(strip, (W, sink))   # (without its legs it sinks onto where they were)
    s = max(1, round(a.scale / up))
    canvas = canvas.resize((canvas.width * s, canvas.height * s), Image.NEAREST)
    canvas.save(a.out)
    print(a.out, f"cell {col},{row}", f"{canvas.width}x{canvas.height}")


if __name__ == "__main__":
    sys.exit(main())
