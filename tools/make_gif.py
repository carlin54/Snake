#!/usr/bin/env python3
"""Render a game recorded with `snake --record FILE` into an animated GIF.

Every frame comes from the recording, so the GIF shows exactly what the
solver did. Needs Pillow (pip install pillow) and ffmpeg.

    ./build/snake --solver hamiltonian --size 10x10 --seed 7 --record game.txt
    python3 tools/make_gif.py game.txt docs/solve.gif
"""
import argparse
import os
import subprocess
import tempfile

from PIL import Image, ImageDraw, ImageFont


BG = (18, 20, 26)
GRID = (30, 33, 42)
CYCLE = (48, 54, 70)
APPLE = (235, 72, 72)
HEAD = (170, 240, 140)
BODY = (70, 170, 95)
TEXT = (210, 214, 224)
WIN = (170, 240, 140)


def load(path):
    with open(path) as f:
        w, h = map(int, f.readline().split())
        cycle, frames, result = None, [], "won"
        for line in f:
            parts = line.split()
            if parts[0] == "end":
                result = parts[1]
                continue
            nums = list(map(int, parts[1:]))
            pts = list(zip(nums[0::2], nums[1::2]))
            if parts[0] == "cycle":
                cycle = pts
            elif parts[0] == "frame":
                apple = pts[0] if pts[0] != (-1, -1) else None
                frames.append((apple, pts[1:]))
    return w, h, cycle, frames, result


def render(w, h, cycle, apple, body, cell, bar, font, caption, won):
    img = Image.new("RGB", (w * cell, h * cell + bar), BG)
    d = ImageDraw.Draw(img)
    c = lambda p: (p[0] * cell + cell // 2, p[1] * cell + cell // 2)

    for x in range(w):
        for y in range(h):
            cx, cy = c((x, y))
            d.ellipse((cx - 1, cy - 1, cx + 1, cy + 1), fill=GRID)
    if cycle:
        pts = [c(p) for p in cycle] + [c(cycle[0])]
        d.line(pts, fill=CYCLE, width=max(1, cell // 10))

    if apple:
        ax, ay = c(apple)
        r = cell * 0.32
        d.ellipse((ax - r, ay - r, ax + r, ay + r), fill=APPLE)

    n = len(body)
    thick = int(cell * 0.62)
    for i in range(n - 1, -1, -1):  # tail first so the head draws on top
        # Solid body colour: a gradient would repaint the whole snake every
        # tick and bloat the GIF.
        col = WIN if won else (HEAD if i == 0 else BODY)
        x, y = c(body[i])
        if i + 1 < n:
            d.line([c(body[i]), c(body[i + 1])], fill=col, width=thick)
        r = thick / 2
        d.rounded_rectangle((x - r, y - r, x + r, y + r), radius=r * 0.45, fill=col)

    d.text((10, h * cell + bar // 2), caption, fill=WIN if won else TEXT, font=font, anchor="lm")
    return img


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("recording")
    ap.add_argument("output")
    ap.add_argument("--cell", type=int, default=32, help="pixels per cell")
    ap.add_argument("--ms", type=int, default=20, help="milliseconds per frame (GIFs can't go below 20)")
    ap.add_argument("--speedup", type=float, default=3.0,
                    help="skip up to this many extra ticks per frame as the snake fills the board")
    ap.add_argument("--hold", type=int, default=3000, help="milliseconds to hold the final frame")
    ap.add_argument("--no-cycle", action="store_true", help="don't draw the Hamiltonian cycle")
    args = ap.parse_args()

    w, h, cycle, frames, result = load(args.recording)
    if args.no_cycle:
        cycle = None
    bar = max(28, args.cell)
    font = ImageFont.load_default(size=max(12, bar // 2))
    cells = w * h

    # Show every tick while the snake is short, then speed up a little as it
    # grows, so the GIF stays watchable without hiding any of the early play.
    picked, i = [], 0
    while i < len(frames):
        picked.append(i)
        _, body = frames[i]
        i += 1 + int(args.speedup * len(body) / cells)
    if picked[-1] != len(frames) - 1:
        picked.append(len(frames) - 1)

    images, wins = [], []
    for k in picked:
        apple, body = frames[k]
        won = len(body) == cells
        last = k == len(frames) - 1
        if won:
            caption = f"board filled: {cells}/{cells} in {k} ticks"
        elif last and result == "lost":
            caption = f"crashed at length {len(body)}/{cells}"
        elif last and result == "stalled":
            caption = f"stuck looping at length {len(body)}/{cells}"
        else:
            caption = f"length {len(body):>3}/{cells}   tick {k}"
        images.append(render(w, h, cycle, apple, body, args.cell, bar, font, caption, won))
        wins.append(won or last)

    # Encode with ffmpeg: its GIF encoder only stores the pixels that change
    # between frames, which keeps a game of a thousand-plus frames small.
    fps = 1000 / args.ms
    hold = max(1, round(args.hold / args.ms))
    with tempfile.TemporaryDirectory() as tmp:
        n = 0
        for im, won in zip(images, wins):
            for _ in range(hold if won else 1):
                im.save(os.path.join(tmp, f"{n:06d}.png"))
                n += 1
        subprocess.run(
            ["ffmpeg", "-loglevel", "error", "-y", "-framerate", f"{fps:g}", "-i",
             os.path.join(tmp, "%06d.png"), "-filter_complex",
             "split[a][b];[a]palettegen=max_colors=64:stats_mode=full[p];[b][p]paletteuse=dither=none:diff_mode=rectangle",
             "-loop", "0", args.output],
            check=True)
    print(f"{args.output}: {len(images)} frames from {len(frames)} ticks")


if __name__ == "__main__":
    main()
