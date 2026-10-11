"""Joins two redrawn halves of a backdrop into one 1920x720 picture at its own resolution.

The left half covers x 0..1280 of the result, the right one 640..1920; in the overlap the halves
are aligned by the best small shift, then cut along the seam where they differ least and feathered.

    python tools/stitch_backdrop.py left.jpg right.jpg out.png

A backdrop is static, so the halves are drawn with "no torches, no fire, no candles, no lanterns,
no lit windows, no glowing objects, no flags" in the prompt; what shines or moves is a prop.
"""
import sys

import numpy as np
from PIL import Image

W, H = 1920, 720
HALF = 1280
FEATHER = 24


def load(path):
    return np.asarray(Image.open(path).convert('RGB').resize((HALF, H), Image.LANCZOS), dtype=np.float32)


def best_shift(a, b, reach=40):
    """Shift of b against a that matches the overlap best, on a small copy for speed."""
    k = 4
    sa = a[::k, ::k]
    best, shift = None, (0, 0)
    for dy in range(-reach // k, reach // k + 1):
        for dx in range(-reach // k, reach // k + 1):
            ya, yb = max(0, dy), max(0, -dy)
            xa, xb = max(0, dx), max(0, -dx)
            h = sa.shape[0] - abs(dy)
            w = sa.shape[1] - abs(dx)
            sb = b[::k, ::k]
            err = np.mean(np.abs(sa[ya:ya + h, xa:xa + w] - sb[yb:yb + h, xb:xb + w]))
            if best is None or err < best:
                best, shift = err, (dx * k, dy * k)
    return shift


def seam(cost):
    """A top to bottom path of least cost, one column per row."""
    h, w = cost.shape
    acc = cost.copy()
    for y in range(1, h):
        prev = acc[y - 1]
        left = np.r_[np.inf, prev[:-1]]
        right = np.r_[prev[1:], np.inf]
        acc[y] += np.minimum(np.minimum(left, prev), right)
    path = np.zeros(h, dtype=int)
    path[-1] = int(np.argmin(acc[-1]))
    for y in range(h - 2, -1, -1):
        x = path[y + 1]
        lo, hi = max(0, x - 1), min(w, x + 2)
        path[y] = lo + int(np.argmin(acc[y, lo:hi]))
    return path


def stitch(left_path, right_path):
    left, right = load(left_path), load(right_path)
    start = W - HALF                      # where the right half begins
    overlap = HALF - start
    dx, dy = best_shift(left[:, start:], right[:, :overlap])
    # move the right half so that its overlap lands on the left one
    right = np.roll(right, (-dy, -dx), axis=(0, 1))
    if dx > 0:
        right[:, -dx:] = right[:, -dx - 1:-dx]
    elif dx < 0:
        right[:, :-dx] = right[:, -dx:-dx + 1]
    if dy > 0:
        right[-dy:] = right[-dy - 1:-dy]
    elif dy < 0:
        right[:-dy] = right[-dy:-dy + 1]

    # the halves were drawn separately and their colours drift apart a little (the sky most of all):
    # bring the right one to the left one, row by row, by what differs in the overlap
    diff = (left[:, start:] - right[:, :overlap]).mean(axis=1)
    kernel = np.ones(41) / 41
    diff = np.stack([np.convolve(np.pad(diff[:, c], 20, mode='edge'), kernel, mode='valid') for c in range(3)], axis=1)
    right = right + diff[:, None, :]

    out = np.zeros((H, W, 3), dtype=np.float32)
    out[:, :HALF] = left
    out[:, HALF:] = right[:, overlap:]
    # the cut stays in the middle part of the overlap, away from the pictures' edges
    margin = overlap // 4
    a = left[:, start + margin:HALF - margin]
    b = right[:, margin:overlap - margin]
    cost = np.abs(a - b).sum(axis=2)
    path = seam(cost) + start + margin
    xs = np.arange(W)[None, :]
    t = np.clip((xs - path[:, None]) / FEATHER + 0.5, 0, 1)[..., None]
    shifted = np.zeros_like(out)
    shifted[:, start:] = right
    region = slice(start, HALF)
    out[:, region] = left[:, region] * (1 - t[:, region]) + shifted[:, region] * t[:, region]
    return Image.fromarray(np.clip(out, 0, 255).astype(np.uint8))


if __name__ == '__main__':
    stitch(sys.argv[1], sys.argv[2]).save(sys.argv[3])
