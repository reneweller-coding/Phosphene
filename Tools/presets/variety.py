"""How different the presets of the factory banks sound (25.12.2026): is a new group a new sound?

    PHOS_BANK_FEATURES=<file> PHOS_BANK_TRIMS=<file> phos_selftest --only testPresetBank   (plays every preset)
    python Tools/presets/variety.py <file> [--old 16]

The self test writes for every preset the level of 84 bands of a semitone (from 65 Hz, against the loudest; the bank's
phrase has always the same notes, so the partials show) and how far each of 24 bands of a third of an octave moves in
time, both in dB. The distance of two presets is the root mean square of the differences, the bands under -45 dB of both
left out: about 3 dB are a turn of a knob, 7 dB another sound. PHOS_BANK_STEP=4 plays every fourth. Per bank it prints

- groups: how many, the first @p old and the ones behind them;
- sounds: how many presets it takes until every other one lies within 7 dB of one of them (a greedy cover) -- the
  bank's vocabulary, for the first groups and for all;
- and for every new group how far its presets lie from the nearest one of the first groups (the median); a group under
  4 dB says again what the bank could say already.
"""
import argparse
import sys

import numpy as np


def distance(a, b):
    """The distances of every row of a to every row of b (84 levels, 24 movements)."""
    out = np.empty((len(a), len(b)), dtype=np.float32)
    for i, x in enumerate(a):
        heard = (x[:84] > -45) | (b[:, :84] > -45)
        lev = np.maximum(x[:84], -48) - np.maximum(b[:, :84], -48)
        mov = np.minimum(x[84:], 18) - np.minimum(b[:, 84:], 18)
        out[i] = np.sqrt((lev * lev * heard).sum(axis=1) / np.maximum(1, heard.sum(axis=1)) + 0.5 * (mov * mov).mean(axis=1))
    return out


def cover(d, radius):
    """How many rows it takes until every row lies within the radius of one of them (greedy)."""
    near = d < radius
    left = np.ones(len(d), dtype=bool)
    count = 0
    while left.any():
        gain = near[:, left].sum(axis=1)
        k = int(gain.argmax())
        left &= ~near[k]
        left[k] = False
        count += 1
    return count


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("features")
    ap.add_argument("--old", type=int, default=16, help="the groups counted as the first ones")
    ap.add_argument("--radius", type=float, default=7.0)
    a = ap.parse_args()
    banks = {}
    for line in open(a.features, encoding="utf8"):
        parts = line.rstrip("\n").split(",")
        banks.setdefault(int(parts[0]), []).append((int(parts[1]), parts[2], [float(x) for x in parts[3:]]))
    for bank, rows in sorted(banks.items()):
        rows.sort()
        x = np.array([r[2] for r in rows], dtype=np.float32)
        old = np.array([r[0] < 64 * a.old for r in rows])
        d = distance(x, x)
        line = f"bank {bank:2d}: {len({r[1] for r in rows})} groups, {len(rows)} presets, sounds {cover(d[old][:, old], a.radius) if old.any() else 0}"
        if (~old).any() and old.any():
            line += f" -> {cover(d, a.radius)}"
            near = d[~old][:, old].min(axis=1)
            names = np.array([r[1] for r in rows if r[0] >= 64 * a.old])
            per = [(float(np.median(near[names == n])), n) for n in dict.fromkeys(names)]
            line += "\n    " + ", ".join(f"{n} {v:.1f}" for v, n in sorted(per))
        print(line)
    return 0


if __name__ == "__main__":
    sys.exit(main())
