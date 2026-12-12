# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Michael Hartman

"""gen_art - colour helpers for drawing game art in Python.

The generic part of VIC-X's tools/gen_art.py (lerp, ramp, periodic), the
functions games import from it (X-Racer's gen_racer.py: lerp, ramp); VIC-X's
own demo pictures (parallax, ship, gallery) stay in VIC-X.
"""

import math


def lerp(a, b, t):
    return tuple(round(a[i] + (b[i] - a[i]) * t) for i in range(3))


def ramp(stops, n):
    """n colours along a list of (position 0-1, rgb) stops."""
    out = []
    for i in range(n):
        t = i / max(1, n - 1)
        for (p0, c0), (p1, c1) in zip(stops, stops[1:]):
            if p0 <= t <= p1:
                out.append(lerp(c0, c1, (t - p0) / (p1 - p0) if p1 > p0 else 0))
                break
    return out


def periodic(x, terms, period=512):
    return sum(a * math.sin(2 * math.pi * (k * x / period) + ph) for (a, k, ph) in terms)
