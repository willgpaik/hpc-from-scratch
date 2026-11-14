#!/usr/bin/env python3
"""Render two .gol dumps side by side as a single animated GIF.

Intended for the halo exchange demo: run the MPI program twice, once normally
and once with --no-halo, then put the two runs next to each other. The left
panel keeps moving across the rank boundary. The right panel does not, because
the ranks never told each other what was on the other side.

Example:
    python3 gol_compare_gif.py with_halo.gol no_halo.gol \\
        -o compare.gif --ranks 2 --scale 5 --fps 12 \\
        --labels "halo exchange on" "halo exchange off"
"""

import argparse
import os
import struct
import sys

import numpy as np

try:
    from PIL import Image, ImageDraw, ImageFont
except ImportError:
    sys.exit("Pillow is required: pip install --user pillow")

HEADER = 12
BG = (245, 245, 245)
FG = (30, 30, 30)
LINE = (200, 60, 60)
GUTTER = (215, 215, 215)
TEXT = (40, 40, 40)


def read_dump(path):
    size = os.path.getsize(path)
    with open(path, "rb") as fh:
        if fh.read(4) != b"GOL1":
            sys.exit("not a GOL1 dump: %s" % path)
        nx, ny = struct.unpack("<ii", fh.read(8))
        cells = nx * ny
        if cells <= 0:
            sys.exit("bad grid dimensions in %s" % path)
        payload = size - HEADER
        if payload % cells != 0:
            sys.exit("%s does not divide into whole %dx%d frames" % (path, nx, ny))
        nframes = payload // cells
        data = np.fromfile(fh, dtype=np.uint8, count=nframes * cells)
    return data.reshape(nframes, nx, ny), nx, ny


def boundary_rows(nx, nranks):
    rows = []
    if nranks > 1:
        base, rem = divmod(nx, nranks)
        off = 0
        for r in range(nranks - 1):
            off += base + (1 if r < rem else 0)
            rows.append(off)
    return rows


def load_font(px):
    for path in ("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
                 "/usr/share/fonts/dejavu/DejaVuSans-Bold.ttf",
                 "/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf"):
        if os.path.exists(path):
            try:
                return ImageFont.truetype(path, px)
            except IOError:
                pass
    return ImageFont.load_default()


def render_panel(frame, scale, bounds):
    rgb = np.empty(frame.shape + (3,), dtype=np.uint8)
    rgb[...] = np.where(frame[..., None] > 0, FG, BG)
    for row in bounds:
        if 0 <= row < rgb.shape[0]:
            rgb[row, :] = LINE
    img = Image.fromarray(rgb, mode="RGB")
    if scale > 1:
        img = img.resize((img.width * scale, img.height * scale), Image.NEAREST)
    return img


def main():
    ap = argparse.ArgumentParser(description="Compare two .gol dumps side by side")
    ap.add_argument("dumps", nargs=2, help="the two .gol files, left then right")
    ap.add_argument("-o", "--out", default="compare.gif", help="output GIF")
    ap.add_argument("--scale", type=int, default=4, help="pixels per cell (default 4)")
    ap.add_argument("--fps", type=float, default=10.0, help="frames per second (default 10)")
    ap.add_argument("--max-frames", type=int, default=300, help="cap frames (default 300)")
    ap.add_argument("--ranks", type=int, default=0,
                    help="draw slab boundaries for this many MPI ranks")
    ap.add_argument("--labels", nargs=2, metavar=("LEFT", "RIGHT"),
                    default=["halo exchange on", "halo exchange off"],
                    help="captions under each panel")
    ap.add_argument("--gap", type=int, default=16, help="gutter width in pixels")
    ap.add_argument("--no-labels", action="store_true", help="omit the captions")
    args = ap.parse_args()

    left, nx_l, ny_l = read_dump(args.dumps[0])
    right, nx_r, ny_r = read_dump(args.dumps[1])

    if (nx_l, ny_l) != (nx_r, ny_r):
        sys.exit("grid sizes differ: %dx%d vs %dx%d" % (nx_l, ny_l, nx_r, ny_r))

    n = min(len(left), len(right))
    if len(left) != len(right):
        print("frame counts differ (%d vs %d), using %d" % (len(left), len(right), n))
    left, right = left[:n], right[:n]

    if n > args.max_frames:
        pick = np.linspace(0, n - 1, args.max_frames).astype(int)
        left, right = left[pick], right[pick]
        print("sampled down to %d frames" % len(left))

    bounds = boundary_rows(nx_l, args.ranks)
    panel_w = ny_l * args.scale
    panel_h = nx_l * args.scale

    label_h = 0
    font = None
    if not args.no_labels:
        font = load_font(max(12, panel_h // 22))
        label_h = max(20, panel_h // 16)

    total_w = panel_w * 2 + args.gap
    total_h = panel_h + label_h

    images = []
    for a, b in zip(left, right):
        canvas = Image.new("RGB", (total_w, total_h), GUTTER)
        canvas.paste(render_panel(a, args.scale, bounds), (0, 0))
        canvas.paste(render_panel(b, args.scale, bounds), (panel_w + args.gap, 0))
        if label_h:
            d = ImageDraw.Draw(canvas)
            d.rectangle([0, panel_h, total_w, total_h], fill=GUTTER)
            for text, x0 in ((args.labels[0], 0), (args.labels[1], panel_w + args.gap)):
                try:
                    box = d.textbbox((0, 0), text, font=font)
                    tw = box[2] - box[0]
                except AttributeError:
                    tw = d.textsize(text, font=font)[0]
                d.text((x0 + (panel_w - tw) // 2, panel_h + (label_h - font.size) // 2
                        if hasattr(font, "size") else panel_h + 2),
                       text, fill=TEXT, font=font)
        images.append(canvas)

    duration = max(int(round(1000.0 / args.fps)), 20)
    images[0].save(args.out, save_all=True, append_images=images[1:],
                   duration=duration, loop=0, optimize=True)
    print("wrote %s (%d frames, %dx%d px)" % (args.out, len(images),
                                              images[0].width, images[0].height))


if __name__ == "__main__":
    main()
