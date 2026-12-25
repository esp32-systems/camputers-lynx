; *******************************************************************************************
;
;       vsel.asm : fills the screen, left to right and top to bottom, in a new colour each
;                  time, writing in the frame blanking only, or at any time by switching
;                  VSEL. For the 48K and 96K.
;
;       MLOAD "VSEL"    (it starts itself)
;       SPACE           changes the way it writes ; ESC goes back to BASIC
;
;       VBLANK  DSEL + VSEL are set : the hardware holds the Z80 (BUSRQ) until the frame
;               blanking, so nothing can be written while the picture is drawn. The picture
;               should be clean.
;       VSEL    VSEL is set just for each write, wherever the beam is. The video loses its
;               RAM then, so there are black dashes on the picture (grey in the emulator,
;               unless it is asked for black).
;
;       Made with : pasmo vsel.asm vsel.bin
;                   python3 ../../source/scripts/maketap.py -m VSEL 9000 vsel.bin vsel.tap
;
; *******************************************************************************************

BANKS   equ 07Fh                ; bank port : 0 = read ROM and RAM, write RAM
VIDEO   equ 080h                ; video latch, and the keyboard
VSEL    equ 020h                ; the Z80 has the video RAM
DSEL    equ 080h                ; hold the Z80 except in the frame blanking

WBANK2  equ 013h                ; write bank 2 only (blue, red)   : read RAM, not ROM, so no
WBANK3  equ 015h                ; write bank 3 only (alt green, green)     ROM wait states

CURX    equ 06254h              ; BASIC's print position : x (2 pixel units), y (lines)
CURY    equ 06255h
PRINT   equ 03539h              ; ROM : print the text at HL, ended by 0

FRAME   equ 52                  ; bytes filled in each frame blanking (2.2ms is 8800 T-states)
DELAY   equ 24                  ; a wait after each byte, at any time, to slow it down

FIRST   equ 0A200h              ; the fill, in the blue plane : below the label's 16 lines,
LAST    equ 0BF00h              ; to the end of the 248 lines

; ---------------------------------- fill the next byte ------------------------------------
;
;       HL = where, in the blue plane (bank 2, $A000). D, E, C = blue, red, green : 0 or $FF.
;       The red plane is bank 2, $C000 and the green bank 3, $C000. Uses A. The stack can't
;       be used between setting the banks and putting them back.
;
write   macro value,pulse
        if pulse
        ld a,VSEL               ; VSEL on for this write only
        out (VIDEO),a
        endif
        ld (hl),value
        if pulse
        xor a
        out (VIDEO),a
        endif
        endm

fill    macro pulse
        local same
        ld a,WBANK2
        out (BANKS),a
        write d,pulse
        ld a,h                  ; $A000 to $C000
        xor 060h
        ld h,a
        write e,pulse
        ld a,WBANK3
        out (BANKS),a
        write c,pulse
        ld a,h                  ; and back
        xor 060h
        ld h,a
        xor a                   ; BASIC's banks
        out (BANKS),a
        inc hl                  ; the next byte, and at the end the next colour
        ld a,h
        cp LAST / 256
        call z,newpass
        endm

        org 09000h

start:  di
        call clear
        call newpass
        ld a,1                  ; SPACE (and anything else) taken as down to begin with
        ld (held),a
        xor a
        ld (mode),a

newmode:
        push hl
        push de
        push bc
        ld a,3
        ld (CURX),a
        ld (CURY),a
        ld hl,tvblank
        ld a,(mode)
        or a
        jr z,label
        ld hl,tvsel
label:  call PRINT
        pop bc
        pop de
        pop hl

; ------------------------------------- the main loop --------------------------------------

main:   ld a,(mode)
        or a
        jr nz,anytime

;       In the frame blanking : the Z80 stops at the first OUT until it comes.

        exx
        ld b,FRAME
        exx
        ld a,DSEL+VSEL
        out (VIDEO),a
vloop:  fill 0
        exx
        dec b
        exx
        jp nz,vloop
        jp keys

;       At any time : VSEL is on for each write, and no longer.

anytime:
        exx
        ld b,64                 ; bytes, between looking at the keys
        exx
aloop:  fill 1
        ld a,DELAY
pause:  dec a
        jr nz,pause
        exx
        dec b
        exx
        jp nz,aloop

; ---------------------------------------- the keys ----------------------------------------

keys:   xor a                   ; everything as BASIC has it
        out (VIDEO),a
        out (BANKS),a
        push bc
        ld bc,0080h             ; row 0 : ESCAPE is bit 6 (0 is down)
        in a,(c)
        bit 6,a
        jr z,quit
        ld b,4                  ; row 4 : SPACE is bit 3
        in a,(c)
        cpl
        and 8
        ld b,a
        ld a,(held)
        cp b
        jr z,same               ; no change
        ld a,b
        ld (held),a
        or a
        jr z,same               ; let go
        pop bc
        ld a,(mode)
        xor 1
        ld (mode),a
        jp newmode
same:   pop bc
        jp main

quit:   pop bc
        ret

; --------------------------- start again, in the next colour -------------------------------

newpass:
        ld a,(colour)           ; 1 to 7, as BASIC's INK : blue 1, red 2, green 4
        inc a
        and 7
        jr nz,visible
        inc a                   ; (not black)
visible:
        ld (colour),a
        ld de,0
        ld c,0
        rra
        jr nc,noblue
        dec d
noblue: rra
        jr nc,nored
        dec e
nored:  rra
        jr nc,nogreen
        dec c
nogreen:
        ld hl,FIRST
        ret

; -------------------------------- clear the three planes -----------------------------------

clear:  ld a,VSEL               ; the picture is black while this is done
        out (VIDEO),a
        ld a,017h               ; write banks 2 and 3 together
        out (BANKS),a
        ld hl,0A000h            ; blue and alternate green, then red and green
        ld bc,04000h
cloop:  ld (hl),0
        inc hl
        dec bc
        ld a,b
        or c
        jr nz,cloop
        xor a
        out (BANKS),a
        out (VIDEO),a
        ret

tvblank: defb "VBLANK",0
tvsel:  defb "VSEL  ",0
mode:   defb 0
held:   defb 0
colour: defb 0

        end start
