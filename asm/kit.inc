; SPDX-License-Identifier: GPL-3.0-or-later
; Copyright (C) 2026 Michael Hartman
;
; kit.inc - the VIC-X games' start-up, helpers, frame-rate readout and
; loader (VIC-X demos/lib/demo.inc, split into modules; see README.md)
;
; A demo defines `main', `NEED_XRAM_MB' (0 if it needs no XRAM), `NEED_FEAT'
; (the CAP_FEAT bits it cannot run without, VICX_FEAT_*) and
; `CPU_TEXT' (where the frame rate readout goes), and includes its generated
; assets.inc, which names its data file.  Before `main', start-up loads that
; file into XRAM, unless XRAM already holds the demo's data.  Start-up
; runs with interrupts off, unlocks VIC-X and checks it is there, with enough
; XRAM and every feature the demo needs; if not, it prints what is missing
; and stops.
;
; The hardware header comes from the -I path the build gives ca65:
; kit/hw/v1 or kit/hw/v2.

.include "vicx.inc"
.include "vicxlib.inc"

.include "startup.inc"         ; load address, BASIC line, start-up, demo_fail
.include "helpers.inc"         ; wait_line, XRAM_TO_VRAM, XRAM_TO_C64, POKE_REG16, PRINT_AT
.include "fps.inc"             ; cpu_start, cpu_end: the FPS readout
.include "loader.inc"          ; load_data (with uci.inc and fastload.inc)
