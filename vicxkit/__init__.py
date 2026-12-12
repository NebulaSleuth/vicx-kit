# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Michael Hartman

"""vicxkit - the Python side of the VIC-X games' shared kit.

Put the kit's folder (the game's `kit/` submodule) on sys.path, then
`from vicxkit import build, lzpack, d64write` and so on; the music tools are
`vicxkit.sound.sidplay` and `vicxkit.sound.musfmt`.  The tools are VIC-X's,
unchanged, and some import their neighbours by bare name (`import pngio`),
so this package's folder and its sound/ folder are added to the end of
sys.path when it is imported.
"""

import os
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
for _d in (_HERE, os.path.join(_HERE, "sound")):
    if _d not in sys.path:
        sys.path.append(_d)
