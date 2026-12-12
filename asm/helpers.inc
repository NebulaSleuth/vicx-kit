; SPDX-License-Identifier: GPL-3.0-or-later
; Copyright (C) 2026 Michael Hartman
;
; helpers.inc - wait_line and the macros the games use (from VIC-X
; demos/lib/demo.inc): XRAM_TO_VRAM, XRAM_TO_C64, POKE_REG16, PRINT_AT

; Wait for the start of raster line X (< 256).
wait_line:
:       cpx $D012
        beq :-
:       cpx $D012
        bne :-
        lda $D011
        bmi :-
        rts

; Copy `len' bytes from XRAM to the port space (VRAM or registers) with DMA
; descriptor 0, and wait.
.macro XRAM_TO_VRAM xsrc, vdst, len
        DMA_DESC 0, VICX_DMA_COPY, VICX_DMA_SRC_XRAM | VICX_DMA_DST_VRAM, xsrc, vdst, len, 0, 0, 0, 0, 0, VICX_DMA_NONE
        lda #0
        sta VICX_DMA_CMD
        DMA_WAIT
.endmacro

; Copy `len' bytes from XRAM to C64 RAM with DMA descriptor 0 (the CPU halts).
.macro XRAM_TO_C64 xsrc, cdst, len
        DMA_DESC 0, VICX_DMA_COPY, VICX_DMA_SRC_XRAM | VICX_DMA_DST_C64, xsrc, cdst, len, 0, 0, 0, 0, 0, VICX_DMA_NONE
        lda #0
        sta VICX_DMA_CMD
.endmacro

; Write 16-bit `value' at register-space address `addr' through port 0.
.macro POKE_REG16 addr, value
        POKE16 addr, value
.endmacro

; Print the zero-terminated string at `addr' to screen row `row' (0-24),
; column 0, in screen codes for upper-case letters, digits and spaces.
.macro PRINT_AT row, addr
        .local loop, done
        ldx #0
loop:   lda addr,x
        beq done
        and #$3F
        sta $0400 + (row) * 40,x
        inx
        bne loop
done:
.endmacro
