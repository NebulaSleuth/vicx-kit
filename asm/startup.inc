; SPDX-License-Identifier: GPL-3.0-or-later
; Copyright (C) 2026 Michael Hartman
;
; startup.inc - the start-up every game shares (from VIC-X demos/lib/demo.inc)
;
; The PRG's load address and BASIC line (SYS 2061), then at $080D: interrupts
; off, VIC-X unlocked, its ID, XRAM size (NEED_XRAM_MB) and features
; (NEED_FEAT) checked, the frame-rate readout reset, the data loaded
; (load_data, loader.inc), and `main'.  What is missing is printed by
; demo_fail, which then stops (or, with FAIL_EXITS defined, goes back to
; BASIC).

.segment "LOADADDR"
        .word $0801

.segment "EXEHDR"
        .word @next
        .word 10                ; 10 SYS 2061
        .byte $9e, "2061", 0
@next:  .word 0

.segment "CODE"
        sei                     ; $080D
        cld
        ldx #$ff
        txs
        lda #$7F                ; CIA interrupts off: the demos poll the raster
        sta $DC0D
        sta $DD0D
        lda $DC0D
        lda $DD0D
        VICX_UNLOCK_SEQ
        lda VICX_ID0
        cmp #$56
        bne @novicx
        lda VICX_ID1
        cmp #$58
        bne @novicx
        lda VICX_CAP_XRAM
        cmp #NEED_XRAM_MB
        bcc @noxram
        lda VICX_CAP_FEAT               ; every feature this demo needs?
        eor #$FF
        and #NEED_FEAT
        beq :+
        jmp demo_nofeat
:
        lda #0
        sta fps_on
        sta cpu_frames
        jsr load_data
        jmp main
@novicx:
        ldx #<msg_novicx
        ldy #>msg_novicx
        jmp demo_fail
@noxram:
        ldx #<msg_noxram
        ldy #>msg_noxram
        jmp demo_fail

; Print the zero-terminated string at Y:X with the KERNAL and stop.
demo_fail:
        stx $FB
        sty $FC
        lda #$93                ; clear screen
        jsr $FFD2
        ldy #0
:       lda ($FB),y
        beq :+
        jsr $FFD2
        iny
        bne :-
:
.ifdef FAIL_EXITS                       ; a demo that wants BASIC back after the message
        lda #$81                        ; the KERNAL's timer interrupt on again
        sta $DC0D
        cli
        jmp ($A002)                     ; BASIC's warm start
.else
:       jmp :-
.endif

msg_novicx:
        .byte "VIC-X NOT FOUND.", 13, 13
        .byte "THIS DEMO NEEDS A C64 WITH VIC-X:", 13
        .byte "X64SC -VICX, OR AN FPGA CORE WITH IT.", 0
; This build of VIC-X lacks features the demo needs (A = the missing
; CAP_FEAT bits): name them and stop.
demo_nofeat:
        sta $FD
        lda #$93
        jsr $FFD2
        ldy #0
:       lda msg_nofeat,y
        beq :+
        jsr $FFD2
        iny
        bne :-
:       ldx #0                          ; X: feature bit, Y: its name
        ldy #0
@bit:   lsr $FD
        bcc @skip
:       lda feat_names,y
        beq :+
        jsr $FFD2
        iny
        bne :-
:       lda #13
        jsr $FFD2
        iny
        bne @next
@skip:  lda feat_names,y                ; over this name
        beq :+
        iny
        bne @skip
:       iny
@next:  inx
        cpx #5
        bne @bit
:       jmp :-

msg_nofeat:
        .byte "THIS BUILD OF VIC-X LACKS FEATURES", 13
        .byte "THE DEMO NEEDS:", 13, 13, 0
feat_names:                             ; CAP_FEAT bits 0-4
        .byte "  TILE LAYERS", 0
        .byte "  BITMAP LAYERS", 0
        .byte "  SPRITES", 0
        .byte "  DMA ENGINE AND BLITTER", 0
        .byte "  XRAM WINDOWS", 0
msg_noxram:
.if NEED_XRAM_MB > 2
        .byte "THIS DEMO NEEDS AN REU OF 16 MB.", 13, 13
        .byte "X64SC: -REU -REUSIZE 16384", 13
        .byte "ULTIMATE: RAM EXPANSION UNIT ENABLED,", 13
        .byte "REU SIZE 16 MB.", 0
.else
        .byte "THIS DEMO NEEDS AN REU OF 2 MB OR MORE.", 13, 13
        .byte "X64SC: -REU -REUSIZE 2048", 13
        .byte "ULTIMATE: RAM EXPANSION UNIT ENABLED,", 13
        .byte "REU SIZE 2 MB OR MORE.", 0
.endif
