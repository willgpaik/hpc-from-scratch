#!/usr/bin/env python3
"""Turn a .gol frame dump into an animated GIF.

The dump format is deliberately trivial: the 4 byte magic GOL1, then the grid
width and height as little endian int32, then one raw byte per cell for every
frame. The frame count is worked out from the file size.

Examples:
    python3 gol_animate.py life.gol -o life.gif
    python3 gol_animate.py life.gol -o life.gif --ranks 2 --scale 6
"""

import argparse
import os
import struct
import sys

import numpy as np

try:
    from PIL import Image
except ImportError:
    sys.exit("Pillow is required: pip install --user pillow")

HEADER = 12  # 4 byte magic + two int32


def read_dump(path):
    size = os.path.getsize(path)
    with open(path, "rb") as fh:
        magic = fh.read(4)
        if magic != b"GOL1":
            sys.exit("not a GOL1 dump: %s" % path)
        nx, ny = struct.unpack("<ii", fh.read(8))
        cells = nx * ny
        if cells <= 0:
            sys.exit("bad grid dimensions in header")
        payload = size - HEADER
        if payload % cells != 0:
            sys.exit("file size does not divide into whole %dx%d frames" % (nx, ny))
        nframes = payload // cells
        data = np.fromfile(fh, dtype=np.uint8, count=nframes * cells)
    return data.reshape(nframes, nx, ny), nx, ny


def main():
    ap = argparse.ArgumentParser(description="Render a .gol dump as a GIF")
    ap.add_argument("dump", help="input .gol file")
    ap.add_argument("-o", "--out", default=None, help="output GIF (default: alongside input)")
    ap.add_argument("--scale", type=int, default=4, help="pixels per cell (default 4)")
    ap.add_argument("--fps", type=float, default=10.0, help="frames per second (default 10)")
    ap.add_argument("--max-frames", type=int, default=300,
                    help="cap the frame count, sampling evenly (default 300)")
    ap.add_argument("--ranks", type=int, default=0,
                    help="draw the slab boundaries for this many MPI ranks")
    ap.add_argument("--crop", default=None, metavar="R0,R1,C0,C1",
                    help="render only this sub-rectangle of the grid")
    args = ap.parse_args()

    frames, nx, ny = read_dump(args.dump)
    print("loaded %d frames of %dx%d" % (len(frames), nx, ny))

    boundaries = []
    if args.ranks > 1:
        base, rem = divmod(nx, args.ranks)
        off = 0
        for r in range(args.ranks - 1):
            off += base + (1 if r < rem else 0)
            boundaries.append(off)

    r0, r1, c0, c1 = 0, nx, 0, ny
    if args.crop:
        try:
            r0, r1, c0, c1 = (int(v) for v in args.crop.split(","))
        except ValueError:
            sys.exit("--crop needs four comma separated integers")
        frames = frames[:, r0:r1, c0:c1]

    if len(frames) > args.max_frames:
        pick = np.linspace(0, len(frames) - 1, args.max_frames).astype(int)
        frames = frames[pick]
        print("sampled down to %d frames" % len(frames))

    images = []
    for f in frames:
        # Live cells dark on a light background, which reads better in a blog post
        # than the usual white on black.
        rgb = np.empty(f.shape + (3,), dtype=np.uint8)
        rgb[...] = np.where(f[..., None] > 0, 30, 245)

        for b in boundaries:
            row = b - r0
            if 0 <= row < rgb.shape[0]:
                rgb[row, :, 0] = 200
                rgb[row, :, 1] = 60
                rgb[row, :, 2] = 60

        img = Image.fromarray(rgb, mode="RGB")
        if args.scale > 1:
            img = img.resize((img.width * args.scale, img.height * args.scale),
                             Image.NEAREST)
        images.append(img)

    out = args.out or os.path.splitext(args.dump)[0] + ".gif"
    duration = max(int(round(1000.0 / args.fps)), 20)
    images[0].save(out, save_all=True, append_images=images[1:],
                   duration=duration, loop=0, optimize=True)
    print("wrote %s (%d frames, %dx%d px)" % (out, len(images), images[0].width, images[0].height))


if __name__ == "__main__":
    main()
