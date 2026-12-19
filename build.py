import math, struct, subprocess
def rows(name, vals, op='db'):
    s = name + ':\n'
    for i in range(0, len(vals), 16):
        s += f'        {op} ' + ','.join(str(v) for v in vals[i:i+16]) + '\n'
    return s
def align(): return '        ds (($+255)/256)*256-$\n'

MAP = """1111111111111111
1.....1........1
1.....1........1
1.....4....22..1
1.....1....22..1
111411111......1
1.......1......1
1.......11141111
1..3....1......1
1..3....4......1
1.......1..33..1
1111.1111......1
1......11......1
1.22...........1
1......11......1
1111111111111111""".split()
assert len(MAP) == 16 and all(len(r) == 16 for r in MAP)

plane = math.tan(math.pi/6)
off = [math.atan(((x+.5)/80*2-1)*plane) for x in range(80)]
inv = [min(0x3F00, round(256/max(1e-9, abs(math.cos(a*math.pi/512))))) for a in range(1024)]
half = [max(1, min(23, round(20.7/max(i+.5, 1)*32))) for i in range(512)]

t = 'TURN    equ 24\nMARGIN  equ 48\n'
t += align() + rows('map', [0 if c == '.' else int(c) for r in MAP for c in r])
t += rows('sintab', [round(48*math.sin(i*math.pi/128)) & 255 for i in range(256)])
t += rows('sc256', [round(127*math.sin(i*math.pi/128)) & 255 for i in range(256)])
def blk(p):
    up=(0xF0 if p&1 else 0)|(0x0F if p&2 else 0); lo=(0xF0 if p&4 else 0)|(0x0F if p&8 else 0)
    return [up]*4+[lo]*4
t += rows('pcgtab', [v for p in range(16) for v in blk(p)])
t += rows('sprbody', [0x3C,0x7E,0xFF,0xFF,0xFF,0x7E,0x5A,0x81])
t += rows('spreye', [0,0,0x24,0x24,0,0,0,0])
t += rows('msk', [0x80>>i for i in range(8)])
t += rows('row40', [40*r for r in range(23)], 'dw')
t += rows('stp', [2048]+[round(2048/h) for h in range(1,24)], 'dw')
t += rows('foeinit', [v for (x,y) in [(4,4),(12,2),(13,8),(2,9),(11,13),(3,12)] for v in (128,x,128,y,2,0)])
t += rows('mirror', [0xF0 + (((p & 3) << 2) | (p >> 2)) for p in range(16)])
t += rows('coltab', [5,1, 2,3, 4,6, 6,2])          # type 1..4 x side 0/1
t += rows('coloff', [round(a*512/math.pi) & 1023 for a in off], 'dw')
t += rows('costab', [min(255, round(256*math.cos(a))) for a in off])
t += rows('htab', [23-h for h in half])
t += rows('invtab', inv, 'dw')
t += rows('map0', [0 if c == '.' else int(c) for r in MAP for c in r])
WP = [(2,7,0),(4,7,1),(4,13,0),(13,13,3),(13,9,2),(10,9,1),(10,13,2),(4,13,3),(4,7,2)]   # x, y, heading leaving it (0 E, 1 S, 2 W, 3 N)
DX = [(1,0),(0,1),(-1,0),(0,-1)]
for i,(x,y,h) in enumerate(WP):       # every leg must run through open cells and end on the next waypoint
    nx,ny,_ = WP[(i+1) % len(WP)]
    cx,cy = x,y
    while (cx,cy) != (nx,ny):
        cx += DX[h][0]; cy += DX[h][1]
        assert MAP[cy][cx] == '.', (i,cx,cy)
t += rows('path', [v for w in WP for v in w]) + 'pathend:\n'
# ---- logo : BLITZ ATTACK, 12 letter slots of 6x12 dots -> 36 x 6 cells ----
def rect(s,x,y,w,h):
    for yy in range(y,y+h):
        for xx in range(x,x+w): s.add((xx,yy))
def glyph(c):
    s=set()
    if c=='B': rect(s,0,0,2,12); rect(s,0,0,4,2); rect(s,0,5,4,2); rect(s,0,10,4,2); rect(s,3,1,2,4); rect(s,3,7,2,3)
    if c=='L': rect(s,0,0,2,12); rect(s,0,10,5,2)
    if c=='I': rect(s,0,0,5,2); rect(s,0,10,5,2); rect(s,1,0,3,12)
    if c=='T': rect(s,0,0,5,2); rect(s,1,0,3,12)
    if c=='Z':
        rect(s,0,0,5,2); rect(s,0,10,5,2)
        for y in range(2,10): rect(s,round(3-(y-2)*3/7),y,2,1)
    if c=='A': rect(s,1,0,3,2); rect(s,0,2,2,10); rect(s,3,2,2,10); rect(s,0,6,5,2)
    if c=='C': rect(s,0,1,2,10); rect(s,1,0,4,2); rect(s,1,10,4,2); rect(s,3,2,2,2); rect(s,3,8,2,2)
    if c=='K':
        rect(s,0,0,2,12)
        for y in range(0,6): rect(s,round(3-y*2/5),y,2,1)
        for y in range(6,12): rect(s,round(1+(y-6)*2/5),y,2,1)
    return s
dots=set()
for i,c in enumerate('BLITZ ATTACK'):
    for (x,y) in glyph(c): dots.add((i*6+x,y))
logo=[]
for cy in range(6):
    for cx in range(36):
        p=sum(bit for bit,(dx,dy) in ((1,(0,0)),(2,(1,0)),(4,(0,1)),(8,(1,1))) if (2*cx+dx,2*cy+dy) in dots)
        logo.append(0xF0+p if p else 0)
t += rows('logo', logo)
for cy in range(12): print(''.join('#' if (x,cy) in dots else '.' for x in range(72)))
open('tables.inc', 'w').write(t)
subprocess.run(['pasmo', '--bin', 'main.asm', 'main.bin', 'main.sym'], check=True)
code = open('main.bin', 'rb').read()
head = bytearray(128)
head[0] = 1
name = b'BLITZ ATTACK\r'
head[1:1+len(name)] = name
struct.pack_into('<HHH', head, 0x12, len(code), 0x1200, 0x1200)
open('blitz_attack.mzf', 'wb').write(bytes(head) + code)
print('code bytes', len(code), 'end %04X' % (0x1200+len(code)))
assert 0x1200 + len(code) < 0x4000
