; SPDX-License-Identifier: GPL-3.0-or-later
; Copyright (C) 2026 Michael Hartman
;
; loader.inc - load_data: the game's data into XRAM (from VIC-X
; demos/lib/demo.inc), from the .reu over the Ultimate's UCI (uci.inc), the
; disk with the fast loader (fastload.inc) or the KERNAL, unpacking
; vicxkit/lzpack.py's format, with a progress bar

; --- self-loading ---------------------------------------------------------
; The demo's data file (data_name in assets.inc) is on the disk the demo was
; loaded from: "VX", then blocks of [packed size (2), XRAM address (3),
; unpacked size (2), packed bytes], then a packed size of 0.  Each block is
; read with the KERNAL into LD_IN, unpacked (tools/lzpack.py's format) into
; LD_OUT, and copied into XRAM by DMA.  If the 16 bytes at SIG_XRAM already
; match the demo's signature (an REU image loaded with the demo, or an
; earlier run), there is nothing to load.

.ifndef LD_IN                   ; a demo whose program is longer can move it up
LD_IN   = $3000                 ; packed block (up to ~8.2 KB, or DATA_PACKMAX bytes)
.endif
.ifndef LD_OUT                  ; (a demo with a longer program can move it up)
LD_OUT  = $6000                 ; unpacked block (8 KB)
.endif
.import __MAIN_LAST__           ; the end of the program (demo.cfg)
.assert __MAIN_LAST__ <= LD_IN, lderror, "the program runs into LD_IN: set LD_IN higher"
; the packed block must fit between LD_IN and LD_OUT: a game that has the
; build give its largest packed block says which symbol has it
.if .defined(LD_IN_FIT)         ; a demo that sized LD_IN from its own data
.assert LD_IN + DATA_MAX_PACKED + $100 <= LD_OUT, lderror, "a packed block reaches LD_OUT"
.elseif .defined(LD_IN_PACKMAX) ; the build's DATA_PACKMAX
.assert LD_IN + DATA_PACKMAX <= LD_OUT, lderror, "a packed block runs into LD_OUT: set LD_IN lower"
.else
.assert LD_IN + $2100 <= LD_OUT, lderror, "LD_IN is too close to LD_OUT"
.endif
ld_src  = $F0                   ; zero-page pointers
ld_dst  = $F2
ld_ref  = $F4
ld_cnt  = $F6
SETNAM  = $FFBD
SETLFS  = $FFBA
OPEN    = $FFC0
CLOSE   = $FFC3
CHKIN   = $FFC6
CLRCHN  = $FFCC
CHRIN   = $FFCF
CLALL   = $FFE7
STATUS  = $90
LAST_DEVICE = $BA
ld_getv = $FD                   ; (word) CHRIN or fl_get

load_data:
        XRAM_TO_C64 SIG_XRAM, ld_sig, 16
        ldx #15
:       lda ld_sig,x
        cmp demo_sig,x
        bne ld_go
        dex
        bpl :-
        rts                             ; already there

ld_go:  jsr uci_load                    ; on an Ultimate: the .reu straight from USB
        bcs :+
        rts
:
.ifdef DATA_NO_DISK                     ; data no disk holds: say how to get it in
        ldx #<msg_nodata
        ldy #>msg_nodata
        jmp demo_fail
.endif
        jsr ld_screen
        lda #<fl_get                    ; a 1541 or 1581: the fast loader
        sta ld_getv
        lda #>fl_get
        sta ld_getv + 1
        jsr fl_start
        bcs :+
        jmp ld_hdr
:       lda #<CHRIN                     ; else the KERNAL
        sta ld_getv
        lda #>CHRIN
        sta ld_getv + 1
        lda #DATA_NAME_LEN
        ldx #<data_name
        ldy #>data_name
        jsr SETNAM
        lda #2
        ldx LAST_DEVICE
        bne :+
        ldx #8
:       ldy #2
        jsr SETLFS
        jsr OPEN
        bcc :+
        jmp ld_err
:
        ldx #2
        jsr CHKIN
        bcc :+
        jmp ld_err
:
.ifdef FL_RAWTEST
; test build: the file as it arrives, 8 KB at a time, into XRAM from 0
ld_hdr: lda #0
        sta ld_xaddr
        sta ld_xaddr + 1
        sta ld_xaddr + 2
        sta ld_raw
        lda #$04
        sta ld_raw + 1
@blk:   lda #<LD_OUT
        sta ld_dst
        lda #>LD_OUT
        sta ld_dst + 1
@b:     jsr ld_get
        ldy #0
        sta (ld_dst),y
        inc ld_dst
        bne @b
        inc ld_dst + 1
        lda ld_dst + 1
        cmp #>(LD_OUT + $0400)
        bne @b
        jsr ld_store
        clc
        lda ld_xaddr + 1
        adc #$04
        sta ld_xaddr + 1
        bcc @blk
        inc ld_xaddr + 2
        jmp @blk
.else
ld_hdr:
.endif
        jsr ld_get                      ; "VX"
        cmp #$56
        beq :+
        jmp ld_err
:
        jsr ld_get
        cmp #$58
        beq :+
        jmp ld_err
:
        lda #0
        sta ld_acc
        sta ld_acc + 1
        sta ld_col

ld_block:
        jsr ld_get                       ; packed size, 0 = end
        sta ld_csize
        jsr ld_get
        sta ld_csize + 1
        ora ld_csize
        beq ld_done
        jsr ld_get                       ; XRAM address
        sta ld_xaddr
        jsr ld_get
        sta ld_xaddr + 1
        jsr ld_get
        sta ld_xaddr + 2
        jsr ld_get                       ; unpacked size
        sta ld_raw
        jsr ld_get
        sta ld_raw + 1
        lda #<LD_IN                     ; read the packed bytes
        sta ld_dst
        lda #>LD_IN
        sta ld_dst + 1
        lda ld_csize
        sta ld_cnt
        lda ld_csize + 1
        sta ld_cnt + 1
        lda fl_on
        beq ld_rd
        jsr fl_read                     ; fast: straight from the sector buffer
        jmp ld_rdone
ld_rd:  jsr ld_get
        ldy #0
        sta (ld_dst),y
        inc ld_dst
        bne :+
        inc ld_dst + 1
:       lda ld_cnt
        bne :+
        dec ld_cnt + 1
:       dec ld_cnt
        lda ld_cnt
        ora ld_cnt + 1
        bne ld_rd
ld_rdone:
        lda STATUS                      ; device missing, timeouts
        and #%10000011
        beq :+
        jmp ld_err
:
        jsr lz_unpack
        jsr ld_store
        jsr ld_progress
        jmp ld_block

ld_done:
        lda fl_on
        beq :+
        jsr fl_drain                    ; let the fast loader finish
:       jsr CLRCHN
        lda #2
        jsr CLOSE
        ; the signature last: only a complete load counts
        DMA_DESC 0, VICX_DMA_COPY, VICX_DMA_SRC_C64 | VICX_DMA_DST_XRAM, demo_sig, SIG_XRAM, 16, 0, 0, 0, 0, 0, VICX_DMA_NONE
        lda #0
        sta VICX_DMA_CMD
        rts

ld_err: jsr CLRCHN
        lda #2
        jsr CLOSE
        ldx #<msg_loaderr
        ldy #>msg_loaderr
        jmp demo_fail

        .include "uci.inc"             ; uci_load: the .reu from USB on an Ultimate
        .include "fastload.inc"        ; fl_start, fl_get: 1541 and 1581

ld_get: jmp (ld_getv)

; DMA LD_OUT (ld_raw bytes) to XRAM ld_xaddr; the CPU waits while it runs.
ld_store:
        VICX_P0_SET VICX_DMADESC, VICX_STEP_1
        lda #VICX_DMA_COPY
        sta VICX_P0_DATA
        lda #VICX_DMA_SRC_C64 | VICX_DMA_DST_XRAM
        sta VICX_P0_DATA
        lda #<LD_OUT
        sta VICX_P0_DATA
        lda #>LD_OUT
        sta VICX_P0_DATA
        lda #0
        sta VICX_P0_DATA
        sta VICX_P0_DATA
        lda ld_xaddr
        sta VICX_P0_DATA
        lda ld_xaddr + 1
        sta VICX_P0_DATA
        lda ld_xaddr + 2
        sta VICX_P0_DATA
        lda #0
        sta VICX_P0_DATA
        lda ld_raw
        sta VICX_P0_DATA
        lda ld_raw + 1
        sta VICX_P0_DATA
        lda #0
        ldx #8
:       sta VICX_P0_DATA
        dex
        bne :-
        lda #VICX_DMA_NONE
        sta VICX_P0_DATA
        lda #0
        sta VICX_DMA_CMD
        rts

; Unpack LD_IN into LD_OUT (ld_raw bytes).  Literals and matches are both
; copied with lz_copy, a page at a time.
lz_unpack:
        lda #<LD_IN
        sta ld_src
        lda #>LD_IN
        sta ld_src + 1
        lda #<LD_OUT
        sta ld_dst
        lda #>LD_OUT
        sta ld_dst + 1
        clc
        lda #<LD_OUT
        adc ld_raw
        sta ld_end
        lda #>LD_OUT
        adc ld_raw + 1
        sta ld_end + 1
lz_tok: jsr lz_get                      ; token
        sta ld_tok
        lsr
        lsr
        lsr
        lsr
        sta ld_cnt                      ; literal count
        lda #0
        sta ld_cnt + 1
        lda ld_cnt
        cmp #15
        bne :+
        jsr lz_ext
:       lda ld_cnt
        ora ld_cnt + 1
        beq lz_lend
        lda ld_src                      ; the literals
        sta ld_ref
        lda ld_src + 1
        sta ld_ref + 1
        jsr lz_copy
        lda ld_ref
        sta ld_src
        lda ld_ref + 1
        sta ld_src + 1
lz_lend:
        lda ld_dst + 1                  ; output full?
        cmp ld_end + 1
        bcc lz_match
        lda ld_dst
        cmp ld_end
        bcc lz_match
        rts
lz_match:
        jsr lz_get                      ; offset back from the output end
        sta ld_ref
        jsr lz_get
        sta ld_ref + 1
        sec
        lda ld_dst
        sbc ld_ref
        sta ld_ref
        lda ld_dst + 1
        sbc ld_ref + 1
        sta ld_ref + 1
        lda ld_tok                      ; match length - 3
        and #15
        sta ld_cnt
        lda #0
        sta ld_cnt + 1
        lda ld_cnt
        cmp #15
        bne :+
        jsr lz_ext
:       clc
        lda ld_cnt
        adc #3
        sta ld_cnt
        bcc :+
        inc ld_cnt + 1
:       jsr lz_copy
        jmp lz_tok

; Copy ld_cnt (> 0) bytes from (ld_ref) to (ld_dst), forward one byte at a
; time (so a match may overlap its own output); both pointers move on.
lz_copy:
        ldy #0
        ldx ld_cnt + 1                  ; whole pages
        beq @rest
@pg:    lda (ld_ref),y
        sta (ld_dst),y
        iny
        bne @pg
        inc ld_ref + 1
        inc ld_dst + 1
        dex
        bne @pg
@rest:  ldx ld_cnt
        beq @out
@r:     lda (ld_ref),y
        sta (ld_dst),y
        iny
        dex
        bne @r
        tya
        clc
        adc ld_ref
        sta ld_ref
        bcc :+
        inc ld_ref + 1
:       tya
        clc
        adc ld_dst
        sta ld_dst
        bcc @out
        inc ld_dst + 1
@out:   rts

lz_get: ldy #0
        lda (ld_src),y
        inc ld_src
        bne :+
        inc ld_src + 1
:       rts

; add extension bytes to ld_cnt until one is below 255
lz_ext: jsr lz_get
        pha
        clc
        adc ld_cnt
        sta ld_cnt
        bcc :+
        inc ld_cnt + 1
:       pla
        cmp #255
        beq lz_ext
        rts

; the loading screen: the file's name, and a 32-character bar on row 12
ld_screen:
        lda #0
        sta $D020
        sta $D021
        ldx #0
:       lda #$20
        sta $0400,x
        sta $0500,x
        sta $0600,x
        sta $06E8,x
        lda #1
        sta $D800,x
        sta $D900,x
        sta $DA00,x
        sta $DAE8,x
        inx
        bne :-
        ldx #0
:       lda msg_loading,x
        beq :+
        and #$3F
        sta $0400 + 10 * 40 + 4,x
        inx
        bne :-
:       ldx #0
:       lda data_name,x
        cmp #$2C                        ; ','
        beq :+
        and #$3F
        sta $0400 + 10 * 40 + 23,x
        inx
        cpx #DATA_NAME_LEN
        bne :-
:       ldx #31
        lda #$2E                        ; '.'
:       sta $0400 + 12 * 40 + 4,x
        dex
        bpl :-
        rts

; one more block done: fill the bar in proportion (32 * blocks / total;
; the sum 16-bit, for up to 255 blocks)
ld_progress:
        clc
        lda ld_acc
        adc #32
        sta ld_acc
        bcc :+
        inc ld_acc + 1
:       lda ld_acc + 1
        bne :+
        lda ld_acc
        cmp #DATA_BLOCKS
        bcc :+++
:       sec
        lda ld_acc
        sbc #DATA_BLOCKS
        sta ld_acc
        bcs :+
        dec ld_acc + 1
:       ldx ld_col
        lda #$A0                        ; reverse space
        sta $0400 + 12 * 40 + 4,x
        inc ld_col
        bne :---
:       rts

msg_loading:
        .byte "LOADING DEMO DATA:", 0
.ifdef DATA_NO_DISK
msg_nodata:
        .byte "THIS DEMO'S DATA IS NOT IN THE REU.", 13, 13
        .byte "LOAD ITS .REU FILE INTO THE REU FIRST:", 13, 13
        .byte "X64SC: -REUIMAGE AND THE FILE", 13
        .byte "ULTIMATE: LOAD REU IN THE MENU, OR TURN", 13
        .byte "COMMAND INTERFACE ON AND KEEP THE FILE", 13
        .byte "IN THE DEMO'S FOLDER, NAMED AFTER IT", 13, 13
        .byte "THEN RUN THE DEMO AGAIN.", 0
.endif
msg_loaderr:
        .byte "COULD NOT LOAD THE DEMO DATA.", 13, 13
        .byte "THE DATA FILE MUST BE ON THE SAME DISK", 13
        .byte "AS THE DEMO. ON AN ULTIMATE, THE .REU", 13
        .byte "FILE CAN BE IN THE DEMO'S USB FOLDER", 13
        .byte "(COMMAND INTERFACE ENABLED).", 0

.pushseg
.bss
ld_sig:   .res 16
ld_csize: .res 2
ld_xaddr: .res 3
ld_raw:   .res 2
ld_end:   .res 2
ld_tok:   .res 1
ld_acc:   .res 2
ld_col:   .res 1
.popseg
