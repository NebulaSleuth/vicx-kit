# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Michael Hartman

"""vicxkit.build - the build steps every VIC-X game repeats.

A game's build.py makes its own art, tables and generated includes, then
uses these for the rest:

  pack()       the REU image (<name>.reu), the disk data file (<name>.dat)
               and <name>/assets.inc: the XRAM addresses, the signature
               and the loader's symbols.  place(), data_file(), sign() and
               asm_tail() are its parts, for a game that packs its own way.
  assemble()   ca65 and ld65, with the kit's asm/ and hw/<version>/ on the
               include path
  mgl()        a MiSTer launcher
  disk()       a .d64 (or .d81 when the data needs more than a 1541 disk)
  check()      a headless run in the VICE fork, ending in a screenshot

The tools are found as VIC-X's demos/build.py found them: VICX_CC65 (cc65's
bin folder), VICX_X64SC, VICX_C1541 (the VICE fork) and VICX_DLLDIR (its
DLLs on Windows), with the same defaults.  VICX_DEMO_DEFS holds symbols for
ca65 (demo_defs()).

This is VIC-X's demos/build.py (and the five games' trimmed copies of it)
with what differed between the games made into parameters; it writes the
same bytes they did.
"""

import os
import subprocess
import zlib
from pathlib import Path

from . import lzpack
from . import d64write

TOOLS = Path(__file__).resolve().parent     # vicxkit/
KIT = TOOLS.parent                          # the kit (a game's kit/)
ASM = KIT / "asm"                           # kit.inc and its modules
HW = KIT / "hw"                             # hw/v1, hw/v2: vicx.inc, vicxlib.inc
LD = KIT / "ld"                             # demo.cfg
INSTRUMENTS = TOOLS / "music" / "instruments.txt"
PNG2VICX = TOOLS / "png2vicx.py"

CC65 = os.environ.get("VICX_CC65", r"D:\Repos\TimeWarrior\tools\cc65\bin")
X64SC = os.environ.get("VICX_X64SC", r"D:\Repos\vice-vicx\vice\build-headless\src\x64sc.exe")
C1541 = os.environ.get("VICX_C1541", r"D:\Repos\vice-vicx\vice\build-headless\src\c1541.exe")
DLLDIR = os.environ.get("VICX_DLLDIR", r"C:\msys64\ucrt64\bin")

REU_2MB = 2 * 1024 * 1024                  # -reusize 2048
REU_16MB = 16 * 1024 * 1024                # -reusize 16384
BLOCK = 8192                                # data file blocks (unpacked size; LD_OUT holds 8 KB)
D64_BYTES = 664 * 254                       # free space on a 1541 disk
D81_BYTES = 3160 * 254                      # free space on a 1581 disk


def run(cmd, **kw):
    subprocess.run([str(c) for c in cmd], check=True, **kw)


def vice_env():
    """The environment for the VICE fork's programs: its DLLs on PATH."""
    env = dict(os.environ)
    env["PATH"] = DLLDIR + os.pathsep + env.get("PATH", "")
    return env


def demo_defs(var="VICX_DEMO_DEFS"):
    """The symbols in an environment variable (space-separated), for ca65's -D."""
    return os.environ.get(var, "").split()


# --- packing ------------------------------------------------------------------

def place(items, image, lines, dirs=()):
    """Lay items out in the XRAM image from 0, each on a 256-byte boundary
    (or its own alignment), and add `SYM = $addr' and `SYM_LEN = n' to lines.
    An item is (symbol, data[, alignment]); data is bytes, or a file name
    looked for in dirs, the first that has it.  -> (next free address, end
    of the last item)."""
    pos = end = 0
    limit = len(image) - 16                 # the signature's 16 bytes at the top
    for item in items:
        sym, src = item[:2]
        if len(item) > 2:                   # an alignment of its own
            pos = (pos + item[2] - 1) & ~(item[2] - 1)
        if isinstance(src, (bytes, bytearray)):
            data = src
        else:
            path = next((Path(d) / src for d in dirs if (Path(d) / src).exists()), Path(dirs[0]) / src)
            data = path.read_bytes()
        if pos + len(data) > limit:
            raise SystemExit(f"{sym}: the assets do not fit in {len(image)} bytes")
        image[pos:pos + len(data)] = data
        lines.append(f"{sym:<14}= ${pos:06X}")
        lines.append(f"{sym + '_LEN':<14}= {len(data)}")
        end = pos + len(data)
        pos = (end + 0xFF) & ~0xFF
    return pos, end


def data_file(image, end, block=BLOCK, limit=None):
    """The data file the loader reads from disk: "VX", then for each block
    of the image's first `end' bytes (or only its first `limit' bytes)
    packed size (2), XRAM address (3), unpacked size (2) and the packed
    bytes, then a packed size of 0.  -> (bytes, blocks, largest packed block)."""
    stop = end if limit is None else min(end, limit)
    out = bytearray(b"VX")
    blocks = packmax = 0
    for a in range(0, stop, block):
        raw = bytes(image[a:min(a + block, stop)])
        packed = lzpack.pack(raw)
        packmax = max(packmax, len(packed))
        out += len(packed).to_bytes(2, "little") + a.to_bytes(3, "little")
        out += len(raw).to_bytes(2, "little") + packed
        blocks += 1
    out += b"\0\0"
    return bytes(out), blocks, packmax


def sign(name, image, end):
    """The game's name and a checksum of its data, in the image's last 16
    bytes: a changed build loads its data again, even where XRAM still holds
    an older build's (the MiSTer keeps the REU over resets), and a preloaded
    image needs no loading.  -> the 16 bytes."""
    sig = f"{name.upper()[:9]:<9} {zlib.crc32(bytes(image[:end])) & 0xFFFFFF:06X}".encode("ascii")
    image[len(image) - 16:] = sig
    return sig


def asm_tail(name, sig, blocks, reu_size, reu_name=None, extra=()):
    """assets.inc's last lines: SIG_XRAM, DATA_BLOCKS, the extra lines
    (e.g. a largest-packed-block symbol), DATA_NAME_LEN, data_name,
    demo_sig, reu_name (ASCII, for the Ultimate's UCI) and REU_IMAGE_LEN."""
    dat = f"{name.upper()}.DAT"
    reu_name = reu_name or f"{name}.reu"
    return ["", f"SIG_XRAM      = ${reu_size - 16:06X}", f"DATA_BLOCKS   = {blocks}",
            *extra,
            f"DATA_NAME_LEN = {len(dat) + 4}",
            ".pushseg", ".rodata",
            f'data_name:    .byte "{dat},S,R"',
            f'demo_sig:     .byte "{sig.decode()}"',
            f"REU_NAME_LEN  = {len(reu_name)}",
            f'reu_name:     .byte "{reu_name}"',
            f"REU_IMAGE_LEN = {reu_size}",
            ".popseg"]


def pack(name, assets, build, dirs=None, reu_size=REU_2MB, block=BLOCK, data_limit=None,
         lines=(), packmax_sym=None, reu_name=None):
    """Write build/<name>.reu, build/<name>.dat and build/<name>/assets.inc.

    assets: (symbol, file name or bytes[, alignment]), files looked for in
    dirs (default: build).  lines: the game's own lines for assets.inc,
    before the addresses.  block: the data file's block size (smaller when
    the game's LD_IN-LD_OUT gap is smaller); data_limit: put only the
    image's first data_limit bytes in the data file (a game whose data no
    disk holds).  packmax_sym: also give the largest packed block under
    this name (DATA_MAX_PACKED for LD_IN_FIT, DATA_PACKMAX for
    LD_IN_PACKMAX).  reu_name: the .reu's name on the Ultimate (default
    <name>.reu).  -> the bytes of the image used (to the last 256-byte
    boundary)."""
    build = Path(build)
    image = bytearray(reu_size)
    out = [f"; assets.inc - XRAM addresses of the {name} demo's data (generated by build.py)", ""]
    out += lines
    pos, end = place(assets, image, out, dirs or (build,))
    dat, blocks, packmax = data_file(image, end, block, data_limit)
    if blocks > 255:
        raise SystemExit(f"{name}: {blocks} blocks; the loader's progress bar handles up to 255")
    (build / f"{name}.dat").write_bytes(dat)
    sig = sign(name, image, end)
    extra = [f"{packmax_sym:<13} = {packmax}"] if packmax_sym else []
    out += asm_tail(name, sig, blocks, reu_size, reu_name, extra)
    (build / f"{name}.reu").write_bytes(image)
    inc = build / name
    inc.mkdir(exist_ok=True)
    (inc / "assets.inc").write_text("\n".join(out) + "\n", newline="\n")
    return pos


# --- assembling ---------------------------------------------------------------

def assemble(src, prg, hw, include=(), cfg=None, defs=None, debug=True, lbl=True, mapfile=False, extra=()):
    """ca65 then ld65: src -> prg (the object file beside it).

    hw: "v1" or "v2", the VIC-X version whose vicx.inc and vicxlib.inc the
    game is built against (kit/hw/<hw>; None: no hardware header).  The
    kit's asm/ comes next on the include path, then the game's include
    folders.  cfg: the linker config (default the kit's ld/demo.cfg).
    defs: symbols for -D (default VICX_DEMO_DEFS).  lbl, mapfile: also
    write <prg>.lbl (VICE labels) and <prg>.map.  extra: more ca65
    arguments (e.g. --bin-include-dir)."""
    prg = Path(prg)
    obj = prg.with_suffix(".o")
    defs = demo_defs() if defs is None else defs
    inc = ([HW / hw] if hw else []) + [ASM] + list(include)
    run([Path(CC65) / "ca65", *(["-g"] if debug else []), *[x for d in defs for x in ("-D", d)],
         *[x for i in inc for x in ("-I", i)], *extra, "-o", obj, src])
    run([Path(CC65) / "ld65", "-C", cfg or LD / "demo.cfg",
         *(["-Ln", prg.with_suffix(".lbl")] if lbl else []),
         *(["-m", prg.with_suffix(".map")] if mapfile else []), "-o", prg, obj])
    return prg


# --- launchers, disks, a headless run --------------------------------------

def mgl(name, build, core="_Computer/C64X", folder="vicx-demos"):
    """build/<name>.mgl: a MiSTer launcher that loads the C64X core, then
    <name>.reu into the REU and <name>.prg, from games/C64X/vicx-demos; the
    game finds its data already in XRAM and starts at once."""
    (Path(build) / f"{name}.mgl").write_text(
        "<mistergamedescription>\n"
        f"  <rbf>{core}</rbf>\n"
        f'  <file delay="2" type="f" index="1" path="{folder}/{name}.reu"/>\n'
        f'  <file delay="4" type="f" index="1" path="{folder}/{name}.prg"/>\n'
        "</mistergamedescription>\n", newline="\n")


def disk(name, prg, build, kind=None, title=None):
    """build/<name>.d64, or .d81 when the data needs more than a 1541 disk
    (or kind="d81"): the PRG first, so it autostarts, then the data file
    <NAME>.DAT.  None, and no disk, when even a 1581 is too small.  title:
    the disk's name (default VIC-X <NAME>; ID VX)."""
    build = Path(build)
    dat = build / f"{name}.dat"
    size = prg.stat().st_size + dat.stat().st_size
    kind = kind or ("d64" if size < D64_BYTES - 2048 else "d81")
    for old in (build / f"{name}.d64", build / f"{name}.d81"):
        old.unlink(missing_ok=True)
    if size > D81_BYTES - 4096:
        return None                         # too big for a disk: the REU image only
    title = title or f"VIC-X {name.upper()}"
    image = build / f"{name}.{kind}"
    if kind == "d64":
        # the data file's sectors ~122 ms apart, what the fast loader needs
        # between two (d64write.py); the 1581 reads whole tracks
        d64write.write(image, title, "VX",
                       [(name.upper(), "prg", prg.read_bytes(), 10),
                        (f"{name.upper()}.DAT", "seq", dat.read_bytes(), "122ms")])
        return image
    run([C1541, "-format", f"{title.lower()},vx", kind, image,
         "-write", prg, name, "-write", dat, f"{name}.dat,s"], stdout=subprocess.DEVNULL, env=vice_env())
    return image


def check(name, prg, build, cycles, ntsc=False, reu_size=REU_2MB, shot=None, timeout=600):
    """Run the game headless in the VICE fork (warp, the REU image
    preloaded) for `cycles' cycles and save a screenshot: shot, or
    build/<name>-check[-ntsc].png."""
    build = Path(build)
    shot = shot or build / f"{name}-check{'-ntsc' if ntsc else ''}.png"
    data = Path(X64SC).parents[2] / "data"
    cmd = [X64SC, "-default", "-warp", "-sounddev", "dummy", "-autostartprgmode", "1",
           "-directory", data, "-vicx", "-reu", "-reusize", str(reu_size // 1024),
           "-reuimage", build / f"{name}.reu", "-limitcycles", str(cycles),
           "-exitscreenshot", shot, "-autostart", prg]
    if ntsc:
        cmd[2:2] = ["-ntsc"]                # after -default, which would reset it
    subprocess.run([str(c) for c in cmd], env=vice_env(), capture_output=True, cwd=build, timeout=timeout)
    return shot
