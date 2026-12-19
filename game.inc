; ================= game logic, enemies, sprites =================

; ---- trigger (SPACE = strobe 6, bit 4) ----
fire:   ld hl,reload
        ld a,(hl)
        or a
        jr z,fr1
        dec (hl)
fr1:    ld hl,flash
        ld a,(hl)
        or a
        jr z,fr2
        dec (hl)
fr2:    ld a,0F2h       ; S key (start / next) and Q key (cancel) : strobe 2
        ld (0E000h),a
        ld a,(0E001h)
        cpl
        ld c,a
        and 80h
        ld (qkey),a
        ld a,c
        and 20h
        ld b,a          ; S level now
        ld a,(skey)
        cpl
        and b           ; rising edge only
        ld (sedge),a
        ld a,b
        ld (skey),a
        ld a,(state)
        or a
        ret nz          ; the trigger works only while playing
        ld a,0F6h       ; SPACE
        ld (0E000h),a
        ld a,(0E001h)
        cpl
        bit 4,a
        ret z
        ld a,(reload)
        or a
        ret nz
        ld a,2
        ld (reload),a
        ld (flash),a
        ld a,1
        ld (firing),a
        ret

; ---- new game ----
restart:
        call resmap
        ld a,5
        ld (myrk),a
        ld hl,msg       ; status line labels
        ld de,VCH+24*40
        ld bc,msglen
        ldir
        ld hl,foeinit
        ld de,foes
        ld bc,NF*6
        ldir
        ld hl,2*256+128
        ld (px),hl
        ld (py),hl
        ld hl,57
        ld (pa),hl
        ld a,100
        ld (php),a
        xor a
        ld (state),a
        ld (shown),a
        ld (firing),a
        ld (reload),a
        ld (flash),a
        ld a,NF
        ld (nleft),a
        ld hl,0         ; clock back to 0.0
        ld (tenths),hl
        ld (tsub),hl
        call readtm
        ld (tlast),hl
        jp forcedraw

; shadow = impossible values : every cell is transferred in the next frame
forcedraw:
        ld hl,SCH
        ld de,SCH+1
        ld bc,7FFh
        ld (hl),0FFh
        ldir
        ret

resmap: ld hl,map0      ; doors closed again
        ld de,map
        ld bc,256
        ldir
        ret

; ---- title : demo from the first waypoint, no enemies ----
totitle:
        ld a,3
        ld (state),a
        xor a
        ld (shown),a
        ld (firing),a
        ld (reload),a
        ld (flash),a
        ld (hurt),a
        call resmap
        ld hl,foes+4
        ld de,6
        ld b,NF
tt1:    ld (hl),0
        add hl,de
        djnz tt1
        ld a,(path)
        ld h,a
        ld l,128
        ld (px),hl
        ld a,(path+1)
        ld h,a
        ld (py),hl
        ld a,(path+2)
        ld h,a
        ld l,0
        ld (hd),hl
        ld (pa),hl
        ld hl,path+3
        ld (wpp),hl
        ld hl,VCH+24*40 ; blank status line
        ld de,VCH+24*40+1
        ld bc,39
        ld (hl),0
        ldir
        jp forcedraw

; ---- once per frame while playing ----
logic:  call chase
        ld a,(php)
        or a
        jr nz,lg3
        ld a,2
        ld (state),a
        ret
lg3:    ld a,(nleft)
        or a
        ret nz
        ld a,1
        ld (state),a
        ret

; HL signed -> C = +1/-1, HL = |HL|
sgnabs: ld c,1
        bit 7,h
        ret z
        ld c,0FFh
        ld a,l
        cpl
        ld l,a
        ld a,h
        cpl
        ld h,a
        inc hl
        ret

; enemies walk toward the player, bite when close
chase:  xor a
        ld (nleft),a
        ld ix,foes
        ld b,NF
ch1:    push bc
        ld a,(ix+4)
        or a
        jp z,chn
        ld hl,nleft
        inc (hl)
        ld a,(ix+5)
        or a
        jr z,ch0
        dec (ix+5)
ch0:    ld e,(ix+0)
        ld d,(ix+1)
        ld hl,(px)
        or a
        sbc hl,de
        call sgnabs
        ld a,h
        cp 7
        jp nc,chn
        ld (adx),hl
        ld a,c
        ld (sdx),a
        ld e,(ix+2)
        ld d,(ix+3)
        ld hl,(py)
        or a
        sbc hl,de
        call sgnabs
        ld a,h
        cp 7
        jp nc,chn
        ld (ady),hl
        ld a,c
        ld (sdy),a
        ld de,200       ; closer than 0.78 cell on both axes : bite
        or a
        sbc hl,de
        jr nc,ch2
        ld hl,(adx)
        or a
        sbc hl,de
        jr nc,ch2
        ld a,(php)
        sub 3
        jr nc,ch3
        xor a
ch3:    ld (php),a
        ld a,1          ; bitten : flash request
        ld (hurt),a
        jp chn
ch2:    ld hl,(adx)
        ld de,30
        or a
        sbc hl,de
        jr c,ch5
        ld l,(ix+0)
        ld h,(ix+1)
        ld de,30
        ld a,(sdx)
        or a
        jp m,ch4n
        add hl,de
        jr ch4
ch4n:   or a
        sbc hl,de
ch4:    push hl         ; the body (not only the centre) must stay out of the walls
        ld de,FMARG
        ld a,(sdx)
        or a
        jp m,ch4m
        add hl,de
        jr ch4c
ch4m:   or a
        sbc hl,de
ch4c:   ld b,(ix+3)
        ld c,h
        call mapat
        pop hl
        jr nz,ch5
        ld (ix+0),l
        ld (ix+1),h
ch5:    ld hl,(ady)
        ld de,30
        or a
        sbc hl,de
        jr c,chn
        ld l,(ix+2)
        ld h,(ix+3)
        ld de,30
        ld a,(sdy)
        or a
        jp m,ch6n
        add hl,de
        jr ch6
ch6n:   or a
        sbc hl,de
ch6:    push hl
        ld de,FMARG
        ld a,(sdy)
        or a
        jp m,ch6m
        add hl,de
        jr ch6c
ch6m:   or a
        sbc hl,de
ch6c:   ld b,h
        ld c,(ix+1)
        call mapat
        pop hl
        jr nz,chn
        ld (ix+2),l
        ld (ix+3),h
chn:    pop bc
        ld de,6
        add ix,de
        dec b
        jp nz,ch1
        ret

; ---- bitten : whole screen yellow, at most once per 0.5 s ----
yflash: ld a,(tenths)
        ld c,a
        ld a,(state)
        or a
        jr nz,fl0
        ld a,(hurt)
        or a
        jr z,fl0
        xor a
        ld (hurt),a
        ld a,(php)
        or a
        ret z
        ld a,c
        ld hl,fllast
        sub (hl)
        cp 5
        ret c
        ld a,c
        ld (hl),a
        ld hl,VCH       ; blank characters ...
        ld de,VCH+1
        ld bc,CELLS-1
        ld (hl),0
        ldir
        ld hl,VAT       ; ... on a yellow background
        ld de,VAT+1
        ld bc,CELLS-1
        ld (hl),6
        ldir
        ld hl,SAT       ; shadow attributes impossible -> next frame redraws every cell
        ld de,SAT+1
        ld bc,CELLS-1
        ld (hl),8
        ldir
        ret
fl0:    ld a,c
        sub 5
        ld (fllast),a
        ret


; ---- ranking : insert (tenths, life) ; faster first, more life wins a tie ----
rkins:  ld ix,rank
        ld b,0
rk1:    ld hl,(tenths)
        ld e,(ix+0)
        ld d,(ix+1)
        or a
        sbc hl,de
        jr c,rk2        ; faster : insert here
        jr nz,rk3
        ld a,(php)      ; same time : more life ranks higher
        cp (ix+2)
        jr z,rk3
        jr nc,rk2
rk3:    inc b
        ld de,3
        add ix,de
        ld a,b
        cp 5
        jr nz,rk1
        ld a,5          ; out of the ranking
        ld (myrk),a
        ret
rk2:    ld a,b
        ld (myrk),a
        ld a,4
        sub b
        jr z,rk4
        ld c,a          ; (4-b) entries move one place down
        add a,a
        add a,c
        ld c,a
        ld b,0
        ld hl,rank+11
        ld de,rank+14
        lddr
rk4:    ld hl,(tenths)
        ld (ix+0),l
        ld (ix+1),h
        ld a,(php)
        ld (ix+2),a
        ret

; ---- game screen : gun ; title screen : logo and ranking ----
overlay:
        ld a,(state)
        cp 3
        jp nz,gun

title:  ld hl,logo      ; 36 x 6 cells of block characters, yellow
        ld de,BCH+40+2
        ld b,6
tl1:    push bc
        ld b,36
tl2:    ld a,(hl)
        inc hl
        or a
        jr z,tl3
        ld (de),a
        set 2,d
        ld a,60h
        ld (de),a
        res 2,d
tl3:    inc de
        djnz tl2
        ex de,hl
        ld bc,4
        add hl,bc
        ex de,hl
        pop bc
        djnz tl1
        ld hl,txtgo
        ld de,BCH+11*40+12
        ld c,60h
        call bput
        ld hl,txtbst
        ld de,BCH+13*40+15
        ld c,70h
        call bput
        xor a
        ld (rki),a
        ld ix,rank
        ld iy,BCH+15*40+12
rkl1:   push iy
        pop de
        ld hl,txtem
        ld c,70h
        call bput
        push iy
        pop de
        ld a,(rki)
        add a,21h       ; rank number
        ld (de),a
        ld a,(ix+0)
        and (ix+1)
        cp 0FFh
        jr z,rkn1       ; empty entry : keep "---.-"
        ld a,(ix+2)
        ld (rkl),a
        ld l,(ix+0)
        ld h,(ix+1)
        push ix
        push iy
        pop ix
        inc ix
        inc ix
        inc ix
        call puttime
        ld a,(rkl)
        ld l,a
        ld h,0
        push iy
        pop ix
        ld de,13
        add ix,de
        ld de,100
        call digit
        ld de,10
        call digit
        ld de,1
        call digit
        pop ix
rkn1:   ld de,3
        add ix,de
        ld de,40
        add iy,de
        ld hl,rki
        inc (hl)
        ld a,(hl)
        cp 5
        jp nz,rkl1
        ret

; HL = length-prefixed text, DE = BCH address, C = attribute
bput:   ld b,(hl)
        inc hl
bp1:    ld a,(hl)
        ld (de),a
        inc hl
        set 2,d
        ld a,c
        ld (de),a
        res 2,d
        inc de
        djnz bp1
        ret

; ---- shot result : the nearest enemy under the sight takes the hit ----
hitres: ld a,(firing)
        or a
        ret z
        xor a
        ld (firing),a
        ld hl,(bestp)
        ld a,h
        or l
        ret z
        push hl
        pop ix
        dec (ix+4)
        ld (ix+5),2
        ld ix,foes      ; anybody left ?
        ld b,NF
ha1:    ld a,(ix+4)
        or a
        ret nz
        ld de,6
        add ix,de
        djnz ha1
        xor a
        ld (nleft),a
        ld a,1
        ld (state),a
        ret

; ---- arithmetic ----
; HL = A * E  (signed 8 bit)
smul:   ld c,a
        xor e
        push af
        ld a,c
        or a
        jp p,sm1
        neg
sm1:    ld c,a
        ld a,e
        or a
        jp p,sm2
        neg
sm2:    ld e,a
        ld d,0
        ld hl,0
        ld b,8
sm3:    add hl,hl
        rlc c
        jr nc,sm4
        add hl,de
sm4:    djnz sm3
        pop af
        ret p
        ld a,l
        cpl
        ld l,a
        ld a,h
        cpl
        ld h,a
        inc hl
        ret

; HL = HL / E   (E < 128)
div16:  xor a
        ld b,16
dvl:    add hl,hl
        rla
        cp e
        jr c,dvn
        sub e
        inc l
dvn:    djnz dvl
        ret

; HL = signed 8.8 difference -> A = signed byte in 1/16 cell, carry = too far
tos8:   sra h
        rr l
        sra h
        rr l
        sra h
        rr l
        sra h
        rr l
        ld a,l
        rla
        sbc a,a
        cp h
        jr nz,tofar
        ld a,l
        or a
        ret
tofar:  scf
        ret

; ---- sprites ----
sprites:
        ld hl,zb        ; z-buffer per cell column = nearer of its two dot columns
        ld de,zs
        ld b,40
zi1:    ld a,(hl)
        inc hl
        cp (hl)
        jr c,zi2
        ld a,(hl)
zi2:    inc hl
        ld (de),a
        inc de
        djnz zi1
        ld a,0FFh
        ld (bestd),a
        ld hl,0
        ld (bestp),hl
        ld ix,foes
        ld b,NF
sp1:    push bc
        ld a,(ix+4)
        or a
        call nz,project
        pop bc
        ld de,6
        add ix,de
        djnz sp1
        ret

; IX = enemy
project:
        ld e,(ix+0)
        ld d,(ix+1)
        ld hl,(px)
        ex de,hl
        or a
        sbc hl,de
        call tos8
        ret c
        ld (rx8),a
        ld e,(ix+2)
        ld d,(ix+3)
        ld hl,(py)
        ex de,hl
        or a
        sbc hl,de
        call tos8
        ret c
        ld (ry8),a
        ld hl,(pa)
        srl h
        rr l
        srl h
        rr l
        ld h,sc256/256
        ld a,(hl)
        ld (sinv),a
        ld a,l
        add a,64
        ld l,a
        ld a,(hl)
        ld (cosv),a
        ld a,(rx8)      ; depth = rx*cos + ry*sin
        ld e,a
        ld a,(cosv)
        call smul
        push hl
        ld a,(ry8)
        ld e,a
        ld a,(sinv)
        call smul
        pop de
        add hl,de
        bit 7,h
        ret nz
        add hl,hl
        ld a,h
        cp 6
        ret c
        cp 128
        ret nc
        ld (d8),a
        ld a,(ry8)      ; side = ry*cos - rx*sin
        ld e,a
        ld a,(cosv)
        call smul
        push hl
        ld a,(rx8)
        ld e,a
        ld a,(sinv)
        call smul
        pop de
        ex de,hl
        or a
        sbc hl,de
        xor a
        bit 7,h
        jr z,pp1
        ld a,l
        cpl
        ld l,a
        ld a,h
        cpl
        ld h,a
        inc hl
        ld a,1
pp1:    ld (sneg),a
        ld de,64        ; round
        add hl,de
        add hl,hl       ; |side| / 128
        ld l,h
        ld h,0
        ld b,h
        ld c,l
        add hl,hl
        add hl,hl
        add hl,hl
        add hl,hl
        add hl,hl
        add hl,bc
        add hl,bc
        add hl,bc       ; x 35
        ld a,(d8)
        ld e,a
        srl a
        ld c,a
        ld b,0
        add hl,bc       ; round
        call div16      ; HL = column offset in cells
        ld a,h
        or a
        ret nz
        ld a,l
        cp 44
        ret nc
        ld c,a
        ld a,(sneg)
        or a
        ld a,20
        jr nz,pp2
        add a,c
        jr pp3
pp2:    sub c
pp3:    ld (cxc),a
        ld a,(d8)       ; size in cells from the wall-height table
        ld l,a
        ld h,0
        add hl,hl
        ld de,htab
        add hl,de
        ld a,(hl)
        ld b,a
        ld a,23
        sub b
        cp 15
        jr c,pp4
        ld a,14
pp4:    ld (hc),a
        srl a
        ld c,a
        ld a,(cxc)
        sub c
        ld (spl),a
        ld a,11
        sub c
        ld (spt),a
        ld a,(ix+5)
        or a
        ld a,3
        jr z,pp5
        ld a,7
pp5:    ld (bcol),a

; draw one enemy as hc x hc cells
        ld a,(hc)
        ld l,a
        ld h,0
        add hl,hl
        ld de,stp
        add hl,de
        ld e,(hl)
        inc hl
        ld d,(hl)
        ld (step),de
        ld h,d
        ld l,e
        srl h
        rr l
        ld iy,ucol
        ld a,(hc)
        ld b,a
uc1:    ld a,h
        ld (iy+0),a
        inc iy
        add hl,de
        djnz uc1
        ld hl,(step)
        srl h
        rr l
        ld (vacc),hl
        ld a,(hc)
        ld (rcnt),a
        ld a,(spt)
        ld (ycur),a
rowlp2: ld a,(ycur)
        cp 23
        jp nc,rnext
        ld l,a
        ld h,0
        add hl,hl
        ld de,row40
        add hl,de
        ld e,(hl)
        inc hl
        ld d,(hl)
        ld hl,BCH
        add hl,de
        ld (rbase),hl
        ld a,(vacc+1)
        ld e,a
        ld d,0
        ld hl,sprbody
        add hl,de
        ld a,(hl)
        ld (bbits),a
        ld hl,spreye
        add hl,de
        ld a,(hl)
        ld (ebits),a
        ld a,(hc)
        ld b,a
        ld iy,ucol
        ld a,(spl)
        ld c,a
colp:   ld a,c
        cp 40
        jp nc,cnext
        ld e,(iy+0)
        ld d,0
        ld hl,msk
        add hl,de
        ld d,(hl)
        ld a,(ebits)
        and d
        jr z,cbody
        ld a,6
        jr cdraw
cbody:  ld a,(bbits)
        and d
        jp z,cnext
        ld a,(bcol)
cdraw:  ld (tcol),a
        ld l,c
        ld h,0
        ld de,zs
        add hl,de
        ld a,(d8)
        cp (hl)
        jr z,zok        ; same depth : a cell of this sprite
        jp nc,cnext     ; behind
zok:    ld (hl),a
        ld hl,(rbase)
        ld e,c
        ld d,0
        add hl,de
        ld (hl),0FFh
        set 2,h
        ld a,(tcol)
        add a,a
        add a,a
        add a,a
        add a,a
        ld (hl),a
        ld a,(firing)
        or a
        jr z,cnext
        ld a,c
        sub 19
        cp 2
        jr nc,cnext
        ld a,(ycur)
        sub 10
        cp 3
        jr nc,cnext
        ld a,(d8)
        ld hl,bestd
        cp (hl)
        jr nc,cnext
        ld (hl),a
        ld (bestp),ix
cnext:  inc c
        inc iy
        dec b
        jp nz,colp
rnext:  ld hl,(vacc)
        ld de,(step)
        add hl,de
        ld (vacc),hl
        ld hl,ycur
        inc (hl)
        ld hl,rcnt
        dec (hl)
        jp nz,rowlp2
        ret

; ---- gun at the bottom, flash when firing ----
gun:    ld hl,BCH+22*40+18
        ld b,4
        ld c,70h
        call fillc
        ld hl,BCH+21*40+19
        ld b,2
        ld c,70h
        call fillc
        ld a,(flash)
        or a
        ret z
        ld hl,BCH+20*40+19
        ld b,2
        ld c,60h
fillc:  ld (hl),0FFh
        set 2,h
        ld (hl),c
        res 2,h
        inc hl
        djnz fillc
        ret

; ---- status line : HP, enemies left, end message ----
status: ld a,(state)
        cp 3
        ret z
        ld a,(php)
        ld l,a
        ld h,0
        ld ix,VCH+24*40+24
        ld de,100
        call digit
        ld de,10
        call digit
        ld de,1
        call digit
        ld a,(nleft)
        add a,20h
        ld (VCH+24*40+34),a
        ld hl,(tenths)
        ld ix,VCH+24*40+14
        call puttime
        ld a,(state)
        or a
        ret z
        ld a,(shown)
        or a
        jr nz,st0
        inc a
        ld (shown),a    ; this frame : the clock stops, the text follows next frame
        ret
st0:    cp 1
        ret nz
        inc a
        ld (shown),a
        ld a,(state)
        cp 1
        jr z,stC
        ld hl,txtovr    ; game over
        ld de,VCH+10*40+15
        call putmsg
        jr stR
stC:    call rkins
        ld hl,txtclr    ; cleared : the clock is the score
        ld de,VCH+10*40+17
        call putmsg
        ld hl,txtscr
        ld de,VCH+12*40+14
        call putmsg
        ld hl,(tenths)
        ld ix,VCH+12*40+20
        call puttime
        ld hl,VAT+12*40+20
        ld b,5
stA:    ld (hl),70h
        inc hl
        djnz stA
        ld a,(myrk)
        cp 5
        ld hl,txtnrk
        ld de,VCH+13*40+16
        jr nc,stB
        ld hl,txtrnk
        call putmsg
        ld a,(myrk)
        add a,21h
        ld (VCH+13*40+21),a
        jr stR
stB:    call putmsg
stR:    ld hl,txtpsh
        ld de,VCH+15*40+15
putmsg: ld b,(hl)
        inc hl
pm1:    ld a,(hl)
        ld (de),a
        inc hl
        push hl
        ld hl,800h
        add hl,de
        ld (hl),70h
        pop hl
        inc de
        djnz pm1
        ret

txtclr: db 5, 03h,0Ch,05h,01h,12h                          ; CLEAR
txtovr: db 9, 07h,01h,0Dh,05h,00h,0Fh,16h,05h,12h         ; GAME OVER
txtrnk: db 6, 12h,01h,0Eh,0Bh,00h,20h                                    ; RANK n
txtnrk: db 7, 0Eh,0Fh,00h,12h,01h,0Eh,0Bh                              ; NO RANK
txtgo:  db 16, 13h,14h,01h,12h,14h,00h,10h,15h,13h,08h,00h,13h,00h,0Bh,05h,19h  ; START PUSH S KEY
txtbst: db 9, 02h,05h,13h,14h,00h,14h,09h,0Dh,05h                      ; BEST TIME
txtem:  db 16, 20h,00h,00h,2Ah,2Ah,2Ah,2Eh,2Ah,00h,00h,08h,10h,00h,2Ah,2Ah,2Ah
txtscr: db 6, 13h,03h,0Fh,12h,05h,00h                                  ; SCORE
txtpsh: db 10, 10h,15h,13h,08h,00h,13h,00h,0Bh,05h,19h                 ; PUSH S KEY

; ---- variables ----
foes:   ds NF*6
php:    db 100
rank:   db 0FFh,0FFh,0, 0FFh,0FFh,0, 0FFh,0FFh,0, 0FFh,0FFh,0, 0FFh,0FFh,0
hurt:   db 0
rkn:    db 0
fllast:    db 0
state:  db 0
reload: db 0
flash:  db 0
firing: db 0
shown:  db 0
nleft:  db 0
bestd:  db 0
bestp:  dw 0
adx:    dw 0
ady:    dw 0
sdx:    db 0
sdy:    db 0
rx8:    db 0
ry8:    db 0
sinv:   db 0
cosv:   db 0
d8:     db 0
sneg:   db 0
cxc:    db 0
hc:     db 0
spl:    db 0
spt:    db 0
bcol:   db 0
step:   dw 0
vacc:   dw 0
rcnt:   db 0
ycur:   db 0
rbase:  dw 0
bbits:  db 0
ebits:  db 0
tcol:   db 0
idxv:   dw 0
ucol:   ds 24
zb:     ds 80
zs:     ds 40
