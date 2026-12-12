; SPDX-License-Identifier: GPL-3.0-or-later
; Copyright (C) 2026 Michael Hartman
;
; fps.inc - the frame-rate readout, cpu_start / cpu_end (from VIC-X
; demos/lib/demo.inc)

; --- frame rate readout ---------------------------------------------------
; Call cpu_end when a frame's work is done (cpu_start, before the work, is
; kept for the demos that call it and does nothing).  Every 16 calls the
; rate of those 16 is printed as "FPS nn" at screen address CPU_TEXT (defined
; by the demo, 8 characters): 16 times the machine's frames a second (50 on
; PAL, 60 on NTSC; the KERNAL notes which at $02A6) over the frames VIC-X
; counted meanwhile (FRAME).  A demo that draws every frame shows 50; one
; whose work takes longer than a frame, and so shows every second frame,
; shows 25.  cpu_start and cpu_end keep X and Y; they use A.
;
; This was a load readout once ("CPU nnn%": the raster lines the work took,
; as a share of a frame).  It took the line the work ended on alone, so work
; of 115 % of a frame read as 15 %: the scenes that looked nearly idle were
; the ones running at half rate.

cpu_start:
        rts

cpu_end:
        inc cpu_frames
        lda cpu_frames
        and #15
        beq :+
        rts
:       txa                             ; keep X and Y
        pha
        tya
        pha
        jsr fps_show
        pla
        tay
        pla
        tax
        rts

fps_show:
        lda VICX_FRAME
        tax
        sec
        sbc fps_f0                      ; frames these 16 calls took
        stx fps_f0
        ldy fps_on                      ; the first 16 only set the start
        bne :+
        inc fps_on
        rts
:       sta fps_div
        cmp #0
        bne :+
        rts
:       lda $02A6                       ; 16 * 50 or 16 * 60
        beq :+
        lda #<800
        ldx #>800
        bne :++
:       lda #<960
        ldx #>960
:       sta fps_num
        stx fps_num + 1
        ldy #0                          ; Y = fps_num / fps_div (255 at most)
@div:   lda fps_num
        sec
        sbc fps_div
        tax
        lda fps_num + 1
        sbc #0
        bcc @done
        sta fps_num + 1
        stx fps_num
        iny
        cpy #255
        bne @div
@done:  ; print "FPS nn"
        ldx #0
:       lda fps_label,x
        sta CPU_TEXT,x
        inx
        cpx #4
        bne :-
        tya
        ldy #0                          ; hundreds
:       cmp #100
        bcc :+
        sbc #100
        iny
        bne :-
:       pha
        tya
        beq :+
        ora #$30
        sta CPU_TEXT,x
        inx
:       pla
        ldy #0                          ; tens
:       cmp #10
        bcc :+
        sbc #10
        iny
        bne :-
:       pha
        tya
        cpx #4                          ; no leading zero
        bne :+
        cmp #0
        beq :++
:       ora #$30
        sta CPU_TEXT,x
        inx
:       pla
        ora #$30
        sta CPU_TEXT,x
        inx
        lda #$20
:       cpx #8
        beq :+
        sta CPU_TEXT,x
        inx
        bne :-
:       rts

fps_label: .byte $06, $10, $13, $20     ; "FPS " in screen codes

.pushseg
.bss
fps_f0:     .res 1                      ; FRAME at the last readout
fps_on:     .res 1                      ; 0 until fps_f0 is set
fps_div:    .res 1
fps_num:    .res 2
cpu_frames: .res 1
.popseg
