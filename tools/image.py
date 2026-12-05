# /// script
# requires-python = ">=3.10"
# dependencies = ["pillow"]
# ///
"""Converts an image to 1-bit bitmaps for the 200x200 e-paper panel.

Usage: uv run tools/image.py <input> <output.h> [--size 200] [--fill] [--threshold 128] [--dither] [--invert]
                             [--zoom X,Y,W --frames N [--ease linear|in|out|in-out] [--start PX] [--extra N]] [--preview <path>]

Scales the image to fit in size x size (keeping its aspect ratio; with --fill, to exactly size x size, cropping
what sticks out), turns it black and white
(a luminance threshold by default: best for line art; --dither for photos), and writes:
- <output>.h: a PROGMEM bitmap for Adafruit GFX drawBitmap (1 bit per pixel, MSB first,
  rows padded to whole bytes, 1 = black), with <NAME>_WIDTH and <NAME>_HEIGHT, and the command that made it;
- a preview of the same pixels: <output>.png, or --preview.

With --zoom X,Y,W and --frames N it writes an animation instead: N frames, all the same size, from
the whole image (with --fill, the biggest centred part of it that has the frames' shape) to the part W
source pixels wide (and as tall as the frames' shape makes it) around the source pixel X,Y. With --ease linear
(the default) the zoom is even (each frame is the same factor closer); in starts slow and speeds up, out starts fast
and slows down, in-out does both (quadratic). --extra N takes the zoom N steps of the even zoom further in on X,Y,
with N more frames, all on the easing. X,Y moves towards the centre as it zooms. With --start PX the first frame shows
all of the image instead, fitted in PX x PX with white around it, so the zoom starts further out. The header holds <name>[<NAME>_FRAMES][<NAME>_FRAME_BYTES] and
the preview is an animated GIF (<output>.gif by default).
"""

import argparse
import re
import shlex
import sys
from pathlib import Path

from PIL import Image, ImageOps


def to_black_and_white(image, size, args):
    image = ImageOps.fit(image, size, Image.Resampling.LANCZOS) if image.size != size else image
    if args.dither:
        image = image.convert("1")
    else:
        image = image.point(lambda v: 255 if v >= args.threshold else 0).convert("1")
    if args.invert:
        image = ImageOps.invert(image.convert("L")).convert("1")
    return image


EASINGS = {
    "linear": lambda t: t,
    "in": lambda t: t * t,
    "out": lambda t: 1 - (1 - t) * (1 - t),
    "in-out": lambda t: 2 * t * t if t < 0.5 else 1 - 2 * (1 - t) * (1 - t),
}


def zoom_frames(source, size, args):
    x, y, w = (float(v) for v in args.zoom.split(","))
    sw, sh = source.size
    aspect = size[0] / size[1]
    if args.start:
        # All of the image, fitted in start x start of the first frame: white around it, out to the frames' shape and size
        w0 = max(sw, sh * aspect) * size[0] / args.start
        h0 = w0 / aspect
        left0, top0 = round((w0 - sw) / 2), round((h0 - sh) / 2)
        padded = Image.new("L", (round(w0), round(h0)), 255)
        padded.paste(source, (left0, top0))
        source, x, y = padded, x + left0, y + top0
    else:
        # The biggest centred part of the image with the frames' shape
        w0, h0 = min(sw, sh * aspect), min(sw, sh * aspect) / aspect
        left0, top0 = round((sw - w0) / 2), round((sh - h0) / 2)
        source = source.crop((left0, top0, left0 + round(w0), top0 + round(h0)))
        x, y = x - left0, y - top0
    sw, sh = source.size
    w0 = min(sw, sh * aspect)  # the first frame: all of it
    frames = []
    # With --extra, the zoom ends that many even steps past W, and has as many more frames: all of them on the easing
    total = args.frames + args.extra
    end = 1 + args.extra / max(args.frames - 1, 1)
    for i in range(total):
        t = EASINGS[args.ease](i / (total - 1) if total > 1 else 1) * end
        scale = (w / w0) ** t  # crop width / first crop width: even steps on a log scale
        cw, ch = w0 * scale, w0 * scale / aspect
        # Moves from the image's centre to x,y as fast as it zooms, so the zoom heads straight for x,y
        progress = min((1 - scale) / (1 - w / w0), 1)  # past the end: stays on x,y
        cx = sw / 2 + (x - sw / 2) * progress
        cy = sh / 2 + (y - sh / 2) * progress
        left = min(max(cx - cw / 2, 0), sw - cw)
        top = min(max(cy - ch / 2, 0), sh - ch)
        crop = source.resize(size, Image.Resampling.LANCZOS, box=(left, top, left + cw, top + ch))
        frames.append(to_black_and_white(crop, size, args))
    return frames


def to_bytes(image):
    width, height = image.size
    pixels = image.load()
    stride = (width + 7) // 8
    data = bytearray(stride * height)
    for y in range(height):
        for x in range(width):
            if pixels[x, y] == 0:  # black
                data[y * stride + x // 8] |= 0x80 >> (x % 8)
    return data


def byte_lines(data, indent):
    return [indent + ", ".join(f"0x{b:02x}" for b in data[i : i + 16]) + "," for i in range(0, len(data), 16)]


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("input")
    parser.add_argument("output")
    parser.add_argument("--size", type=int, default=200, help="max width and height in pixels")
    parser.add_argument("--fill", action="store_true", help="exactly size x size: crop instead of fitting")
    parser.add_argument("--threshold", type=int, default=128, help="0-255: darker pixels become black")
    parser.add_argument("--dither", action="store_true", help="Floyd-Steinberg dithering instead of a threshold")
    parser.add_argument("--invert", action="store_true", help="swap black and white")
    parser.add_argument("--zoom", help="X,Y,W in source pixels: animate a zoom from the whole image to there")
    parser.add_argument("--frames", type=int, default=10, help="with --zoom: how many frames, both ends included")
    parser.add_argument("--ease", choices=EASINGS, default="linear", help="with --zoom: how the zoom's speed changes")
    parser.add_argument("--extra", type=int, default=0, help="with --zoom: zoom N even steps past W, in N more frames")
    parser.add_argument("--start", type=int, help="with --zoom: px, all of the image fits in PX x PX in the first frame")
    parser.add_argument("--preview", help="where to write the preview (default: next to the header)")
    args = parser.parse_args()

    source = Image.open(args.input).convert("L")
    size = (args.size, args.size) if args.fill else ImageOps.contain(source, (args.size, args.size)).size
    frames = zoom_frames(source, size, args) if args.zoom else [to_black_and_white(source, size, args)]

    output = Path(args.output).with_suffix("")
    preview = Path(args.preview) if args.preview else output.with_suffix(".gif" if args.zoom else ".png")
    if args.zoom:
        frames[0].save(preview, save_all=True, append_images=frames[1:], duration=300, loop=0)
    else:
        frames[0].save(preview)

    width, height = size
    data = [to_bytes(frame) for frame in frames]
    name = re.sub(r"[^a-z0-9]+", "_", output.name.lower()).strip("_")
    upper = name.upper()
    # How to make it again; tools/format.sh would wrap the long line, so clang-format leaves it alone
    command = shlex.join(["uv", "run", *sys.argv])
    lines = ["#pragma once", "", "#include <Arduino.h>", "", "// clang-format off", f"// Made with: {command}", "// clang-format on"]
    if args.zoom:
        start = f"all of it in {args.start} px" if args.start else "the whole frame"
        extra = f", {args.extra} step{'s' if args.extra > 1 else ''} past it" if args.extra else ""
        lines += [
            f"// {Path(args.input).name} zooming from {start} to {args.zoom} in {len(frames)} frames ({args.ease}{extra}) of {width}x{height},",
            f"// 1 bit per pixel, MSB first, 1 = black. Generated by tools/image.py; draw frame i with",
            f"// display->drawBitmap(x, y, {name}[i], {upper}_WIDTH, {upper}_HEIGHT, GxEPD_BLACK).",
            f"#define {upper}_WIDTH {width}",
            f"#define {upper}_HEIGHT {height}",
            f"#define {upper}_FRAMES {len(frames)}",
            f"#define {upper}_FRAME_BYTES {len(data[0])}",
            "",
            f"static const uint8_t {name}[{upper}_FRAMES][{upper}_FRAME_BYTES] PROGMEM = {{",
        ]
        for frame in data:
            lines += ["  {"] + byte_lines(frame, "    ") + ["  },"]
    else:
        lines += [
            f"// {Path(args.input).name}, {width}x{height}, 1 bit per pixel, MSB first, 1 = black. Generated by",
            f"// tools/image.py; draw with",
            f"// display->drawBitmap(x, y, {name}, {upper}_WIDTH, {upper}_HEIGHT, GxEPD_BLACK).",
            f"#define {upper}_WIDTH {width}",
            f"#define {upper}_HEIGHT {height}",
            "",
            f"static const uint8_t {name}[] PROGMEM = {{",
        ]
        lines += byte_lines(data[0], "  ")
    lines.append("};")
    output.with_suffix(".h").write_text("\n".join(lines) + "\n")
    total = sum(len(d) for d in data)
    print(f"{len(frames)} x {width}x{height}, {total} bytes -> {output.with_suffix('.h')}, {preview}")


if __name__ == "__main__":
    main()
