# Kid-mode pixel sprites: 24 x 24 grids, palette letters. Drawn with PIL in 'P' mode (no anti-aliasing),
# then a 1-pixel K outline is added around everything. Writes a preview sheet and the C table.
from PIL import Image, ImageDraw
import math, sys
N = 24
IDX = {'.':0,'K':1,'W':2,'D':3,'S':4,'L':5,'G':6,'Y':7,'B':8}
CH = {v:k for k,v in IDX.items()}
def new(): return Image.new('P', (N, N), 0)
def ell(im, cx, cy, rx, ry, c):
    px = im.load()
    for y in range(N):
        for x in range(N):
            if ((x + .5 - cx) / rx) ** 2 + ((y + .5 - cy) / ry) ** 2 <= 1: px[x, y] = IDX[c]
def rect(im, x0, y0, x1, y1, c): ImageDraw.Draw(im).rectangle([x0, y0, x1, y1], fill=IDX[c])
def line(im, a, b, c, w=1): ImageDraw.Draw(im).line([a, b], fill=IDX[c], width=w)
def poly(im, pts, c): ImageDraw.Draw(im).polygon(pts, fill=IDX[c])
def pix(im, pts, c):
    px = im.load()
    for x, y in pts: px[x, y] = IDX[c]
def outline(im, keep=()):
    px = im.load(); add = []
    for y in range(N):
        for x in range(N):
            if px[x, y] != 0: continue
            for dx, dy in ((1,0),(-1,0),(0,1),(0,-1)):
                X, Y = x + dx, y + dy
                if 0 <= X < N and 0 <= Y < N and px[X, Y] not in (0, IDX['K']) and px[X, Y] not in [IDX[k] for k in keep]:
                    add.append((x, y)); break
    for x, y in add: px[x, y] = IDX['K']
    return im
S = {}
# 1 KICK: the bass drum's front, a ring with lugs and a big head
im = new(); ell(im, 12, 12, 11, 11, 'D'); ell(im, 12, 12, 8.6, 8.6, 'W'); ell(im, 12, 12, 3.2, 3.2, 'L')
pix(im, [(12,1),(11,1),(12,22),(11,22),(1,12),(1,11),(22,12),(22,11)], 'G'); pix(im, [(9,8),(8,9)], 'L')
S['kick'] = outline(im)
# 2 LOW TOM: a tall drum on legs
im = new(); ell(im, 12, 18.5, 7.5, 2.6, 'D'); rect(im, 5, 7, 18, 18, 'D'); rect(im, 5, 11, 18, 12, 'S')
rect(im, 6, 8, 6, 17, 'S'); rect(im, 17, 8, 17, 17, 'S'); ell(im, 12, 7, 7.5, 2.6, 'W')
line(im, (6, 20), (4, 23), 'G'); line(im, (17, 20), (19, 23), 'G')
S['lowtom'] = outline(im)
# 3 SNARE: a wide drum and two sticks
im = new(); ell(im, 12, 17.5, 9.5, 2.6, 'D'); rect(im, 3, 11, 20, 17, 'D')
for x in range(4, 20, 3): line(im, (x, 12), (x + 1, 16), 'G')
ell(im, 12, 11, 9.5, 2.6, 'W')
line(im, (4, 1), (10, 9), 'Y', 2); line(im, (19, 1), (13, 9), 'Y', 2); pix(im, [(10,9),(13,9)], 'W')
S['snare'] = outline(im)
# 4 CLAP: one big open hand (a high five), motion lines on both sides
im = new()
rect(im, 6, 11, 17, 20, 'W')                                     # palm
rect(im, 6, 4, 8, 12, 'W'); rect(im, 10, 2, 12, 12, 'W'); rect(im, 14, 3, 16, 12, 'W'); rect(im, 18, 6, 19, 12, 'W')
poly(im, [(2, 11), (4, 10), (7, 14), (7, 17), (5, 17)], 'W')     # thumb
rect(im, 7, 21, 16, 22, 'W')                                     # wrist
line(im, (9, 16), (14, 15), 'L'); outline(im)
pix(im, [(1,3),(2,4),(0,6),(1,7),(22,3),(21,4),(23,6),(22,7),(22,10),(23,11)], 'B')
S['clap'] = im
# 5 RIM: a drum, a stick across its rim, a click
im = new(); ell(im, 11.5, 20, 9, 2.6, 'D'); rect(im, 3, 12, 20, 20, 'D'); rect(im, 3, 15, 20, 16, 'S')
ell(im, 11.5, 12, 9, 2.6, 'W'); line(im, (0, 14), (22, 6), 'Y', 2); outline(im)
pix(im, [(20,1),(21,2),(22,3),(18,0),(23,4),(19,4),(22,0)], 'B')
S['rim'] = im
# 6 HAT CLOSED: two cymbals shut tight on a stand, one tick
im = new(); line(im, (12, 4), (12, 22), 'G', 2); line(im, (12, 22), (6, 23), 'G'); line(im, (13, 22), (18, 23), 'G')
ell(im, 12.5, 9, 11, 2.2, 'Y'); ell(im, 12.5, 11, 11, 2.2, 'Y'); line(im, (3, 9), (21, 9), 'L'); outline(im)
pix(im, [(12,0),(13,0),(12,1),(13,1)], 'B')
S['hat_closed'] = im
# 7 HAT OPEN: the cymbals apart, ringing out
im = new(); line(im, (12, 2), (12, 22), 'G', 2); line(im, (12, 22), (6, 23), 'G'); line(im, (13, 22), (18, 23), 'G')
ell(im, 12.5, 5, 9.5, 2.0, 'Y'); ell(im, 12.5, 12, 9.5, 2.0, 'Y'); line(im, (5, 5), (19, 5), 'L'); line(im, (5, 12), (19, 12), 'L')
outline(im)
pix(im, [(0,6),(1,7),(0,10),(1,9),(23,6),(22,7),(23,10),(22,9)], 'B')
S['hat_open'] = im
# 8 CRASH: a big tilted cymbal, sparks
im = new(); line(im, (12, 10), (12, 22), 'G', 2); line(im, (12, 22), (6, 23), 'G'); line(im, (13, 22), (18, 23), 'G')
a = math.radians(-14); pts = [(12 + 11.5 * math.cos(t) * math.cos(a) - 3.2 * math.sin(t) * math.sin(a),
                               9 + 11.5 * math.cos(t) * math.sin(a) + 3.2 * math.sin(t) * math.cos(a)) for t in [i * math.pi / 24 for i in range(48)]]
poly(im, pts, 'Y'); line(im, (4, 11), (20, 7), 'L'); outline(im)
pix(im, [(1,2),(2,3),(3,4),(22,1),(21,2),(20,3),(0,6),(23,0)], 'B')
S['crash'] = im
# KIT (rest): a little drum kit
im = new()
line(im, (20, 9), (20, 22), 'G'); ell(im, 19.5, 6, 4.6, 1.5, 'Y')              # cymbal
ell(im, 12, 15, 7, 7, 'D'); ell(im, 12, 15, 5.2, 5.2, 'W'); ell(im, 12, 15, 1.8, 1.8, 'L')   # kick
rect(im, 1, 11, 6, 15, 'D'); ell(im, 3.5, 11, 3.4, 1.3, 'W')                    # snare
rect(im, 9, 3, 15, 7, 'D'); ell(im, 12, 3, 3.6, 1.3, 'W')                       # tom
S['kit'] = outline(im)
ORDER = ['kick', 'lowtom', 'snare', 'clap', 'rim', 'hat_closed', 'hat_open', 'crash', 'kit']
# preview with the zone colours
ZC = [(255,107,154),(255,159,67),(255,201,60),(79,163,247),(195,199,214),(60,199,180),(91,216,107),(179,155,255),(27,31,59)]
INK = (43,33,64)
mix = lambda a, b, t: tuple(int(a[i] + (b[i] - a[i]) * t) for i in range(3))
def pal(z):
    c = ZC[z]
    if z == 8:   # the kit at rest, on navy
        return {1:(200,205,235),2:(255,255,255),3:(70,60,110),4:(90,80,140),5:(255,217,138),6:(170,175,200),7:(255,214,90),8:(255,255,255)}
    return {1:INK,2:(255,255,255),3:mix(INK,c,.28),4:mix(c,INK,.35),5:mix(c,(255,255,255),.5),6:(176,180,198),7:(255,214,90),8:(255,255,255)}
sc = 7; sheet = Image.new('RGB', (5 * 250, 2 * 250), (40,40,40))
for i, n in enumerate(ORDER):
    z = i if n != 'kit' else 8
    tile = Image.new('RGB', (240, 240), ZC[z]); P = pal(z); px = S[n].load()
    for y in range(N):
        for x in range(N):
            if px[x, y]: tile.paste(P[px[x, y]], (36 + x * sc, 36 + y * sc, 36 + x * sc + sc, 36 + y * sc + sc))
    sheet.paste(tile, ((i % 5) * 250 + 5, (i // 5) * 250 + 5))
sheet.save(sys.argv[2] if len(sys.argv) > 2 else 'kid_sprites_preview.png')
with open(sys.argv[1] if len(sys.argv) > 1 else 'firmware/src/kid_sprites.h', 'w') as f:
    f.write('/* kid-mode pixel pictures: 24 x 24, one letter a pixel (kid.c kid_sprite: . none, K outline, W white,\n * D dark body, S shade, L light, G metal, Y brass, B white spark). Made by tools/kid_sprites.py */\n')
    f.write('static const char KID_SPR[9][24][25] = {\n')
    for n in ORDER:
        px = S[n].load()
        f.write('    { /* %s */\n' % n)
        for y in range(N): f.write('        "%s",\n' % ''.join(CH[px[x, y]] for x in range(N)))
        f.write('    },\n')
    f.write('};\n')
print('ok')
