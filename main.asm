; BLITZ ATTACK : Z80 wall raycaster for MZ-700 (80x50 semigraphics)
; Assemble: pasmo --bin main.asm main.bin  (tables.inc is made by build.py)

BCH     equ 04000h      ; back buffer : characters
BAT     equ 04400h      ; back buffer : attributes (BCH + 400h)
SCH     equ 04800h      ; shadow of VRAM : characters
SAT     equ 04C00h      ; shadow of VRAM : attributes
VCH     equ 0D000h
VAT     equ 0D800h
CELLS   equ 920         ; 40 x 23
NCOUNT  equ 60000
NF      equ 6
FMARG   equ 96          ; enemy body half width (1/256 cell)

        org 1200h
start:  di
        ld sp,10F0h
        ; clear the screen, attribute = white on black
        ld hl,VCH
        ld de,VCH+1
        ld bc,999
        ld (hl),0
        ldir
        ld hl,VAT
        ld de,VAT+1
        ld bc,999
        ld (hl),70h
        ldir
        ; shadow = FFh so that the first frame is fully transferred
        ld hl,SCH
        ld de,SCH+1
        ld bc,7FFh
        ld (hl),0FFh
        ldir
        ld hl,msg
        ld de,VCH+24*40
        ld bc,msglen
        ldir
        ; PCG-700 : define F0h-FFh as 2x2 blocks (the CG-ROM has none)
        out (0E3h),a    ; make sure E010h-E012h are visible
        ld hl,pcgtab
        ld de,0380h     ; (F0h-80h)*8
        ld b,128
pcg1:   ld a,(hl)
        ld (0E010h),a
        ld a,e
        ld (0E011h),a
        ld a,d
        or 10h          ; strobe
        ld (0E012h),a
        xor a
        ld (0E012h),a   ; strobe off, software control = PCG on, CG-ROM0
        inc hl
        inc de
        djnz pcg1
        ; 8253 counter 1 : mode 2, count 60000 on the 15.6kHz clock
        ld a,74h
        ld (0E007h),a
        ld a,low NCOUNT
        ld (0E005h),a
        ld a,high NCOUNT
        ld (0E005h),a
        call readtm
        ld (tlast),hl
        call restart
        call totitle    ; title + demo : wait for the S key

main:   call fire
        ld a,(state)
        or a
        jr nz,main2
        ld a,(qkey)     ; Q : cancel the game, no record
        or a
        jr z,mn1
        call totitle
        jr frame
mn1:    call input
        call doors
        call logic
        jr frame
main2:  cp 3
        jr z,demo
        ld a,(sedge)    ; clear / game over : S -> title
        or a
        jr z,frame
        call totitle
        jr frame
demo:   ld a,(sedge)    ; title : S starts, otherwise the demo runs
        or a
        jr z,dm1
        call restart
        jr frame
dm1:    call autopilot
frame:  call render
        call sprites
        call hitres
        call overlay
        call present
        call yflash
        call timing
        jp main

; ---------------- keyboard ----------------
input:  ld a,0F7h       ; strobe 7 : cursor keys (active low)
        ld (0E000h),a
        ld a,(0E001h)
        cpl
        ld (keys),a
        bit 3,a         ; right
        jr z,in1
        ld hl,(pa)
        ld de,TURN
        add hl,de
        call setpa
in1:    ld a,(keys)
        bit 2,a         ; left
        jr z,in2
        ld hl,(pa)
        ld de,1024-TURN
        add hl,de
        call setpa
in2:    ld a,(keys)
        bit 5,a         ; up
        jr z,in3
        call getmv
        jp move
in3:    ld a,(keys)
        bit 4,a         ; down
        ret z
        call getmv
        ld a,d
        neg
        ld d,a
        ld a,e
        neg
        ld e,a
        jp move
; ---------------- demo : autopilot along the waypoint table ----------------
autopilot:
        ld hl,(hd)      ; wanted heading
        ld de,(pa)
        or a
        sbc hl,de
        ld a,h
        and 3
        ld h,a
        or l
        jr z,apf        ; facing the right way : walk
        ld de,TURN
        or a
        sbc hl,de
        jr c,aps        ; closer than one step : snap to it
        add hl,de
        ld de,1024-TURN
        or a
        sbc hl,de
        jr nc,aps
        add hl,de
        bit 1,h         ; 180 degrees or more : turn left
        ld hl,(pa)
        jr nz,apl
        ld de,TURN
        jr apt
apl:    ld de,1024-TURN
apt:    add hl,de
        jp setpa
aps:    ld hl,(hd)
        jp setpa
apf:    call getmv
        call move
        ld hl,(wpp)     ; reached the next waypoint (centre +-32/256) ?
        ld d,(hl)
        ld e,128
        ld hl,(px)
        or a
        sbc hl,de
        ld bc,32
        add hl,bc
        ld a,h
        or a
        ret nz
        ld a,l
        cp 65
        ret nc
        ld hl,(wpp)
        inc hl
        ld d,(hl)
        ld e,128
        ld hl,(py)
        or a
        sbc hl,de
        ld bc,32
        add hl,bc
        ld a,h
        or a
        ret nz
        ld a,l
        cp 65
        ret nc
        ld hl,(wpp)     ; arrived : take over its heading, aim at the next one
        inc hl
        inc hl
        ld a,(hl)
        ld (hd+1),a
        inc hl
        ld de,pathend
        or a
        push hl
        sbc hl,de
        pop hl
        jr c,apw
        ld hl,path
apw:    ld (wpp),hl
        ret

setpa:  ld a,h
        and 3
        ld h,a
        ld (pa),hl
        ret

; D = dx, E = dy (signed, 1/256 cell)
getmv:  ld hl,(pa)
        srl h
        rr l
        srl h
        rr l            ; L = angle / 4
        ld h,sintab/256
        ld e,(hl)
        ld a,l
        add a,64
        ld l,a
        ld d,(hl)
        ret

; move by (D,E), each axis separately with a margin
move:   push de
        ld a,d
        or a
        jr z,mvy
        call sext       ; HL = dx
        ld bc,(px)
        add hl,bc
        push hl         ; new x
        ld bc,MARGIN
        bit 7,d
        jr z,mvx1
        ld bc,-MARGIN
mvx1:   add hl,bc
        ld a,(py+1)
        ld b,a
        ld c,h
        call mapat
        pop hl
        jr nz,mvy
        ld (px),hl
mvy:    pop de
        ld a,e
        or a
        ret z
        ld d,a
        call sext       ; HL = dy
        ld bc,(py)
        add hl,bc
        push hl
        ld bc,MARGIN
        bit 7,d
        jr z,mvy1
        ld bc,-MARGIN
mvy1:   add hl,bc
        ld b,h
        ld a,(px+1)
        ld c,a
        call mapat
        pop hl
        ret nz
        ld (py),hl
        ret
sext:   ld l,d
        ld a,d
        rla
        sbc a,a
        ld h,a
        ret
; B = y, C = x  ->  A = map cell, Z if empty, HL = address
mapat:  ld a,b
        add a,a
        add a,a
        add a,a
        add a,a
        add a,c
        ld l,a
        ld h,map/256
        ld a,(hl)
        or a
        ret

; open any door next to the player
doors:  ld a,(py+1)
        ld b,a
        ld a,(px+1)
        ld c,a
        call mapat      ; HL = player's cell
        ld de,-16
        call door1
        ld de,32
        call door1
        ld de,-17
        call door1
        ld de,2
door1:  add hl,de
        ld a,(hl)
        cp 4
        ret nz
        ld (hl),0
        ret

; ---------------- raycasting ----------------
render: xor a
        ld (col),a
rloop:  ld a,(col)
        add a,a
        ld l,a
        ld h,0
        ld de,coloff
        add hl,de
        ld e,(hl)
        inc hl
        ld d,(hl)
        ld hl,(pa)
        add hl,de
        ld a,h
        and 3
        ld h,a
        call cast       ; D = top row (0..22), E = colour
        ld a,(col)
        ld c,a
        ld b,0
        ld hl,tops
        add hl,bc
        ld (hl),d
        ld hl,cols
        add hl,bc
        ld (hl),e
        ld hl,(idxv)    ; z-buffer (1/16 cell) for the sprites
        srl h
        rr l
        ld a,l
        ld hl,zb
        add hl,bc
        ld (hl),a
        ld a,(col)
        inc a
        ld (col),a
        cp 80
        jp c,rloop
        jp compose

; HL = ray angle (0..1023)
cast:   ld (ang),hl
        ; --- x axis : 1/|cos| ---
        add hl,hl
        ld de,invtab
        add hl,de
        ld e,(hl)
        inc hl
        ld d,(hl)       ; DE = delta x
        ld (dxl+1),de
        ld hl,(ang)
        inc h           ; +256
        bit 1,h
        jr z,xpos
        ld a,0FFh       ; going left
        ld (stx+1),a
        ld a,(px)
        call mulhi      ; HL = frac * delta
        jr xdone
xpos:   ld a,1
        ld (stx+1),a
        ld a,(px)
        neg             ; 256 - frac
        jr nz,xpos1
        ex de,hl        ; frac = 0 : one full step
        jr xdone
xpos1:  call mulhi
xdone:  ld (tx),hl
        ; --- y axis : 1/|sin| ---
        ld hl,(ang)
        dec h           ; -256
        ld a,h
        and 3
        ld h,a
        add hl,hl
        ld de,invtab
        add hl,de
        ld e,(hl)
        inc hl
        ld d,(hl)
        ld (dyl+1),de
        ld a,(ang+1)
        bit 1,a
        jr z,ypos
        ld a,-16
        ld (sty+1),a
        ld a,(py)
        call mulhi
        jr ydone
ypos:   ld a,16
        ld (sty+1),a
        ld a,(py)
        neg
        jr nz,ypos1
        ex de,hl
        jr ydone
ypos1:  call mulhi
ydone:  ex de,hl        ; DE = ty
        ld a,(py+1)
        add a,a
        add a,a
        add a,a
        add a,a
        ld c,a
        ld a,(px+1)
        add a,c
        ld c,a
        ld b,map/256    ; BC = map pointer
        ld hl,(tx)      ; HL = tx
dda:    ld a,l
        sub e
        ld a,h
        sbc a,d
        jr nc,ystep     ; tx >= ty
        ld a,c
stx:    add a,1         ; patched : +1 / -1
        ld c,a
        ld a,(bc)
        or a
        jr nz,hitx
        push de
dxl:    ld de,0         ; patched : delta x
        add hl,de
        pop de
        jr dda
ystep:  ld a,c
sty:    add a,16        ; patched : +16 / -16
        ld c,a
        ld a,(bc)
        or a
        jr nz,hity
        ex de,hl
        push de
dyl:    ld de,0         ; patched : delta y
        add hl,de
        pop de
        ex de,hl
        jr dda
hitx:   add a,a         ; A = wall type
        ex de,hl        ; DE = distance
        jr hit
hity:   add a,a
        inc a
hit:    ld l,a
        ld h,0
        ld bc,coltab-2
        add hl,bc
        ld a,(hl)
        ld (hcol),a
        ; perpendicular distance = t * cos(column offset)
        ld a,(col)
        ld l,a
        ld h,0
        ld bc,costab
        add hl,bc
        ld a,(hl)
        call mulhi
        ; index = distance / 8 (1/32 cell), max 511
        srl h
        rr l
        srl h
        rr l
        srl h
        rr l
        ld a,h
        cp 2
        jr c,idxok
        ld hl,511
idxok:  ld (idxv),hl
        ld bc,htab
        add hl,bc
        ld d,(hl)       ; top row = 23 - half height
        ld a,(hcol)
        ld e,a
        ret

; HL = (A * DE) >> 8      (DE is preserved)
mulhi:  ld hl,0
        ld b,8
mh1:    add hl,hl
        adc a,a
        jr nc,mh2
        add hl,de
        adc a,0
mh2:    djnz mh1
        ld l,h
        ld h,a
        ret

; ---------------- compose 80x46 dots into 40x23 cells ----------------
compose:
        xor a
        ld (col),a      ; cell column 0..39
cloop:  ld a,(col)
        add a,a
        ld c,a
        ld b,0
        ld hl,tops
        add hl,bc
        ld a,(hl)
        ld (tl),a
        inc hl
        ld a,(hl)
        ld (tr),a
        ld hl,cols
        add hl,bc
        ld a,(hl)
        ld (cl),a
        inc hl
        ld a,(hl)
        ld (cr),a
        ld a,(cl)       ; two wall colours in one cell : snap both wall tops to an
        ld b,a          ; even dot row, so that no cell ever needs three colours
        ld a,(cr)
        cp b
        jr z,nosn
        ld a,(tl)
        and 0FEh
        ld (tl),a
        ld a,(tr)
        and 0FEh
        ld (tr),a
nosn:   ld a,(col)      ; upper pointer = row 0, lower pointer = row 22
        ld l,a
        ld h,BCH/256
        ld (upp),hl
        ld de,22*40
        add hl,de
        ld (lowp),hl
        ; rows above rmin are empty, rows below rmax are solid wall,
        ; only rmin..rmax need the per-cell logic
        ld a,(tl)
        srl a
        ld b,a          ; row holding the left wall top
        ld a,(tr)
        srl a           ; row holding the right wall top
        cp b
        jr c,cm1
        ld c,a
        ld a,b
        ld (rmin),a
        ld a,c
        ld (rmax),a
        jr cm2
cm1:    ld (rmin),a
        ld a,b
        ld (rmax),a
cm2:    ; --- A : empty rows ---
        ld a,(rmin)
        or a
        jr z,cmB
        ld b,a
        ld de,40
        ld hl,(upp)
        ld a,0F0h
        ld c,0
        call fill
        ld (upp),hl
        ld a,(rmin)
        ld b,a
        ld de,-40
        ld hl,(lowp)
        ld a,0F0h
        ld c,0
        call fill
        ld (lowp),hl
cmB:    ; --- B : boundary rows ---
        ld a,(rmin)
        add a,a
        ld (drow),a
        ld a,(rmax)
        ld b,a
        ld a,(rmin)
        ld c,a
        ld a,b
        sub c
        inc a
        ld (bcnt),a
cmb1:   ld a,(drow)
        ld c,a
        call cellpat    ; E = pattern, B = attribute
        ld a,e
        add a,0F0h
        ld hl,(upp)
        ld (hl),a
        set 2,h
        ld (hl),b
        ld d,0
        ld hl,mirror
        add hl,de
        ld a,(hl)
        ld hl,(lowp)
        ld (hl),a
        set 2,h
        ld (hl),b
        ld de,40
        ld hl,(upp)
        add hl,de
        ld (upp),hl
        ld hl,(lowp)
        or a
        sbc hl,de
        ld (lowp),hl
        ld hl,drow
        inc (hl)
        inc (hl)
        ld hl,bcnt
        dec (hl)
        jr nz,cmb1
        ; --- C : solid rows ---
        ld a,11
        ld hl,rmax
        sub (hl)
        jr z,cmend      ; boundary reached the middle row
        ld (ccnt),a
        ld a,(cl)
        ld b,a
        ld a,(cr)
        cp b
        jr z,cms
        ld c,a          ; two colours : left half = left colour, right half = background
        ld a,b
        add a,a
        add a,a
        add a,a
        add a,a
        or c
        ld c,a
        ld a,0F5h
        jr cmf
cms:    ld a,b
        add a,a
        add a,a
        add a,a
        add a,a
        ld c,a
        ld a,0FFh
cmf:    ld (fchr),a
        ld a,c
        ld (fatr),a
        ld a,(ccnt)
        ld b,a
        ld de,40
        ld hl,(upp)
        ld a,(fatr)
        ld c,a
        ld a,(fchr)
        call fill
        ld a,(ccnt)
        dec a
        jr z,cmend      ; the middle row belongs to the upper half only
        ld b,a
        ld de,-40
        ld hl,(lowp)
        ld a,(fatr)
        ld c,a
        ld a,(fchr)
        call fill
cmend:  ld a,(col)
        inc a
        ld (col),a
        cp 40
        jp c,cloop
        ret

; A = character, C = attribute, B = rows, DE = +-40, HL = first cell
fill:   ld (hl),a
        set 2,h
        ld (hl),c
        res 2,h
        add hl,de
        djnz fill
        ret

; C = dot row of the cell's upper half  ->  E = pattern, B = attribute
cellpat:
        ld e,0
        ld a,(tl)
        ld b,a
        ld a,c
        cp b
        jr c,cp1
        ld e,5
        jr cp2
cp1:    inc a
        cp b
        jr c,cp2
        ld e,4
cp2:    ld d,0
        ld a,(tr)
        ld b,a
        ld a,c
        cp b
        jr c,cp3
        ld d,10
        jr cp4
cp3:    inc a
        cp b
        jr c,cp4
        ld d,8
cp4:    ld a,d
        or e
        ld b,0
        ret z
        ld a,e
        or a
        jr z,cqR
        ld a,d
        or a
        jr z,cqL
        add a,e
        cp 15
        jr nz,cqM
        ld a,(cr)
        ld b,a
        ld a,(cl)
        cp b
        jr z,cqL
        add a,a
        add a,a
        add a,a
        add a,a
        or b
        ld b,a
        ld e,5
        ret
cqM:    ld a,e
        cp 5
        jr z,cqL
        ld a,d
        cp 8
        jr z,cqL
cqR:    ld a,(cr)
        jr cqC
cqL:    ld a,(cl)
cqC:    add a,a
        add a,a
        add a,a
        add a,a
        ld b,a
        ld a,d
        or e
        ld e,a
        ret

; ---------------- transfer changed cells only ----------------
present:
        ld hl,BCH
        ld de,SCH
        ld bc,CELLS
ploop:  ld a,(de)
        cp (hl)
        jr nz,upd
        set 2,h
        set 2,d
        ld a,(de)
        cp (hl)
        res 2,h
        res 2,d
        jr z,pnext
upd:    push de
        push hl
        ld a,(hl)
        ld (de),a       ; shadow
        ld a,h
        add a,(VCH-BCH)/256
        ld h,a
        ld a,(de)
        ld (hl),a       ; VRAM character
        pop hl
        push hl
        set 2,h
        set 2,d
        ld a,(hl)
        ld (de),a
        ld a,h
        add a,(VAT-BAT)/256
        ld h,a
        ld a,(de)
        ld (hl),a       ; VRAM attribute
        pop hl
        pop de
pnext:  inc hl
        inc de
        dec bc
        ld a,b
        or c
        jr nz,ploop
        ret

; ---------------- frame time -> FPS ----------------
readtm: ld a,40h        ; latch counter 1
        ld (0E007h),a
        ld a,(0E005h)
        ld l,a
        ld a,(0E005h)
        ld h,a
        ret
timing: call readtm
        ex de,hl        ; DE = now
        ld hl,(tlast)
        ld (tlast),de
        or a
        sbc hl,de       ; last - now (the counter counts down)
        jr nc,tm1
        ld bc,NCOUNT    ; reloaded in between
        add hl,bc
tm1:    ld (tick),hl
        call tacc
        call status
        ld a,(state)
        cp 3
        ret z           ; title : status line stays blank
        ld hl,(tick)
        ld a,h
        or a
        jr nz,tm2
        ld a,l
        cp 64
        jr c,nofps      ; counter not moving : show ----
tm2:    ex de,hl        ; DE = ticks
        ; fps*10 = 156110 / ticks   (156110 = 261CEh)
        ld bc,0
        ld hl,61CEh
        ld a,2
div1:   or a
        sbc hl,de
        sbc a,0
        jr c,div2
        inc bc
        jr div1
div2:   ld h,b
        ld l,c          ; HL = fps * 10
        ld ix,VCH+24*40+4
        ld de,100
        call digit
        ld de,10
        call digit
        ld (ix+0),2Eh   ; "."
        inc ix
        ld de,1
        jp digit
nofps:  ld hl,VCH+24*40+4
        ld b,4
nf1:    ld (hl),2Ah     ; "-"
        inc hl
        djnz nf1
        ret

; game clock : counts 15.6kHz ticks, 1561 ticks = 0.1 s
tacc:   ld a,(state)
        cp 3
        ret z           ; title : stopped
        or a
        jr z,ta1
        ld a,(shown)    ; the frame that ends the game still counts
        or a
        ret nz
ta1:    ld hl,(tsub)
        ld de,(tick)
        add hl,de
        ld de,1561
ta2:    or a
        sbc hl,de
        jr c,ta3
        push hl
        ld hl,(tenths)
        inc hl
        ld (tenths),hl
        pop hl
        jr ta2
ta3:    add hl,de
        ld (tsub),hl
        ret

; HL = tenths of a second -> "xxx.x" at IX
puttime:
        push hl
        ld de,10000
        or a
        sbc hl,de
        pop hl
        jr c,pt1
        ld hl,9999
pt1:    ld de,1000
        call digit
        ld de,100
        call digit
        ld de,10
        call digit
        ld (ix+0),2Eh
        inc ix
        ld de,1
        jp digit
digit:  ld a,1Fh        ; display code of '0' is 20h
dg1:    inc a
        or a
        sbc hl,de
        jr nc,dg1
        add hl,de
        ld (ix+0),a
        inc ix
        ret

; "FPS xx.x   CELLS nnn" in display codes
; "FPS xx.x TIME xxx.x   HP xxx ENEMY n"
msg:    db 06h,10h,13h,00h, 00h,00h,00h,00h, 00h, 14h,09h,0Dh,05h, 00h, 00h,00h,00h,00h,00h, 00h,00h
        db 08h,10h, 00h, 00h,00h,00h, 00h, 05h,0Eh,05h,0Dh,19h, 00h, 00h
msglen  equ $-msg

px:     dw 2*256+128
py:     dw 2*256+128
pa:     dw 57
keys:   db 0
col:    db 0
ang:    dw 0
tx:     dw 0
hcol:   db 0
tl:     db 0
rmin:   db 0
rmax:   db 0
drow:   db 0
bcnt:   db 0
ccnt:   db 0
fchr:   db 0
fatr:   db 0
tr:     db 0
cl:     db 0
cr:     db 0
upp:    dw 0
lowp:   dw 0
chg:    dw 0
tlast:  dw 0
tops:   ds 80
cols:   ds 80

tick:   dw 0
tsub:   dw 0
tenths: dw 0
skey:   db 0
sedge:  db 0
qkey:   db 0
wpp:    dw 0
hd:     dw 0
rki:    db 0
rkl:    db 0
myrk:   db 5

        include "game.inc"
        include "tables.inc"
        end start
