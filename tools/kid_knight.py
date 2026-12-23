# The robot knight: a 32 x 32 pixel character, built from parts so every pose is the same knight.
# Letters: K outline, M metal, m metal shade, V visor, E eye glow, P plume, p plume shade, G gold, S shield, s shield shade,
# W blade, w blade shade, B handle, D dust/spark (white)
from PIL import Image, ImageDraw
import json, sys
N = 32
L = '.KMmVEPpGSsWwBD'
IDX = {c: i for i, c in enumerate(L)}
def new(): return Image.new('P', (N, N), 0)
def R(im, x0, y0, x1, y1, c): ImageDraw.Draw(im).rectangle([x0, y0, x1, y1], fill=IDX[c])
def P(im, pts, c):
    px = im.load()
    for x, y in pts:
        if 0 <= x < N and 0 <= y < N: px[x, y] = IDX[c]
def poly(im, pts, c): ImageDraw.Draw(im).polygon(pts, fill=IDX[c])
def outline(im):
    px = im.load(); add = []
    for y in range(N):
        for x in range(N):
            if px[x, y]: continue
            for dx, dy in ((1,0),(-1,0),(0,1),(0,-1)):
                X, Y = x + dx, y + dy
                if 0 <= X < N and 0 <= Y < N and px[X, Y] not in (0, IDX['K'], IDX['D']):
                    add.append((x, y)); break
    for x, y in add: px[x, y] = IDX['K']
    return im

def knight(dy=0, tilt=0, lleg=0, rleg=0, crouch=0, sword='rest', shield='rest', fx=None):
    """dy: whole body down; tilt: helmet shift (+ forward/down); lleg/rleg: lift a foot; crouch: knees bend;
    sword: rest | up | tap | clang | wide; shield: rest | clang | wide"""
    im = new(); b = dy + crouch            # body offset
    # legs (drawn first)
    for x0, lift in ((12, lleg), (17, rleg)):
        top = 22 + b
        R(im, x0, top, x0 + 2, 27 - lift, 'm')
        R(im, x0 - 1, 28 - lift, x0 + 3, 29 - lift, 'M')       # foot
    # torso
    R(im, 11, 13 + b, 20, 21 + b, 'M'); R(im, 11, 19 + b, 20, 21 + b, 'm')
    P(im, [(15, 15 + b), (16, 15 + b), (14, 16 + b), (17, 16 + b), (15, 17 + b), (16, 17 + b)], 'G')
    P(im, [(15, 16 + b), (16, 16 + b)], 'E')                   # chest light
    # helmet
    hy = 3 + b + tilt
    R(im, 11, hy + 2, 20, hy + 9, 'M'); R(im, 12, hy + 1, 19, hy + 1, 'M'); R(im, 13, hy, 18, hy, 'M')
    R(im, 12, hy + 5, 19, hy + 6, 'V'); P(im, [(14, hy + 5), (17, hy + 5)], 'E')
    R(im, 11, hy + 8, 20, hy + 9, 'm'); P(im, [(10, hy + 5), (21, hy + 5)], 'G')   # bolts
    # plume (sways opposite the tilt)
    px0 = 15 - (1 if tilt > 0 else 0)
    P(im, [(px0, hy - 1), (px0 + 1, hy - 1), (px0 + 1, hy - 2), (px0 + 2, hy - 2), (px0 + 2, hy - 3), (px0 + 3, hy - 3)], 'P')
    P(im, [(px0, hy - 2), (px0 + 1, hy - 3)], 'p')
    # shield arm (viewer's left)
    sh = {'rest': (2, 14), 'clang': (1, 1), 'wide': (0, 11)}[shield]
    sx, sy = sh[0], sh[1] + b
    if shield == 'clang': R(im, 7, 9 + b, 10, 15 + b, 'm')    # arm raised
    else: R(im, 8, 14 + b, 10, 18 + b, 'm')                    # upper arm
    poly(im, [(sx, sy), (sx + 6, sy), (sx + 6, sy + 7), (sx + 3, sy + 10), (sx, sy + 7)], 'S')
    R(im, sx + 1, sy + 7, sx + 5, sy + 7, 's')
    R(im, sx + 3, sy + 1, sx + 3, sy + 7, 'G'); R(im, sx + 1, sy + 3, sx + 5, sy + 3, 'G')
    # sword arm (viewer's right)
    R(im, 21, 14 + b, 23, 18 + b, 'm')
    if sword == 'rest':          # held upright beside the body
        hx, hy2 = 24, 19 + b
        R(im, hx, hy2 - 13, hx + 1, hy2 - 2, 'W'); R(im, hx + 1, hy2 - 13, hx + 1, hy2 - 2, 'w')
        R(im, hx - 2, hy2 - 1, hx + 3, hy2 - 1, 'G'); R(im, hx, hy2, hx + 1, hy2 + 2, 'B')
    elif sword == 'up':          # raised high over the head
        R(im, 22, 6 + b, 24, 13 + b, 'm')
        R(im, 23, -6 + b + 6, 24, 4 + b, 'W'); R(im, 24, b, 24, 4 + b, 'w')
        R(im, 21, 5 + b, 26, 5 + b, 'G'); R(im, 23, 6 + b, 24, 7 + b, 'B')
    elif sword == 'tap':         # pointing down-forward, tip on the ground
        R(im, 24, 18 + b, 25, 19 + b, 'B'); R(im, 23, 20 + b, 26, 20 + b, 'G')
        for i in range(8): P(im, [(25 + i // 3, 21 + b + i)], 'W')
    elif sword == 'clang':       # raised over the head, striking the raised shield's corner
        R(im, 21, 8 + b, 23, 14 + b, 'm')
        for i in range(14): P(im, [(22 - i, 4 + b - (i * 4) // 13), (22 - i, 5 + b - (i * 4) // 13)], 'W')
        R(im, 22, 3 + b, 22, 7 + b, 'G'); R(im, 23, 5 + b, 24, 6 + b, 'B')
    elif sword == 'wide':        # held out to the side
        R(im, 22, 14 + b, 27, 15 + b, 'm')
        R(im, 28, 3 + b, 29, 15 + b, 'W'); R(im, 29, 3 + b, 29, 15 + b, 'w')
        R(im, 26, 16 + b, 31, 16 + b, 'G'); R(im, 28, 17 + b, 29, 18 + b, 'B')
    outline(im)
    if fx == 'dust':   P(im, [(9, 30), (8, 29), (22, 30), (23, 29), (7, 31), (24, 31)], 'D')
    if fx == 'clang':  P(im, [(7, 0), (9, 1), (10, 0), (6, 2), (11, 2), (9, 3)], 'D')
    if fx == 'spark':  P(im, [(20, 0), (27, 0), (19, 2), (28, 2), (21, 1), (26, 1)], 'D')
    if fx == 'ring':   P(im, [(0, 12), (1, 11), (0, 16), (1, 17), (31, 12), (30, 11), (31, 16), (30, 17)], 'D')
    if fx == 'tick':   P(im, [(20, 31), (21, 30), (22, 31)], 'D')
    if fx == 'tink':   P(im, [(28, 27), (29, 26), (30, 27), (29, 28)], 'D')
    return im

POSES = {
    'dance_a':  dict(),
    'idle_b':   dict(dy=1),                                           # idle: a slow breath
    'dance_b':  dict(dy=1, crouch=1, tilt=1),                          # down on the beat
    'dance_c':  dict(dy=0, rleg=3, tilt=-1),                           # foot up, head back
    'kick':     dict(dy=1, crouch=1, fx='dust'),                       # stomp
    'lowtom':   dict(crouch=3),                                       # deep crouch
    'snare':    dict(tilt=2, dy=1),                                   # head bob
    'clap':     dict(sword='clang', shield='clang', tilt=2, fx='clang'),      # sword clangs shield
    'rim':      dict(sword='tap', fx='tink'),                         # sword taps the ground/rim
    'hat_closed': dict(rleg=3, fx='tick'),                            # foot tap
    'hat_open': dict(sword='wide', shield='wide', fx='ring'),          # arms wide
    'crash':    dict(sword='up', fx='spark'),                         # sword up high
}
PAL = {'K': (43,33,64), 'M': (214,218,232), 'm': (150,156,184), 'V': (30,28,52), 'E': (110,240,255), 'P': (255,77,77),
       'p': (190,40,60), 'G': (255,201,60), 'S': (79,140,247), 's': (50,95,190), 'W': (245,248,255), 'w': (170,180,205),
       'B': (140,90,50), 'D': (255,255,255)}
if __name__ == '__main__':
    # writes the C header the firmware draws from (firmware/src/kid_knight.h) and a preview sheet
    out_h = sys.argv[1] if len(sys.argv) > 1 else 'firmware/src/kid_knight.h'
    prev = sys.argv[2] if len(sys.argv) > 2 else None
    names = list(POSES)
    lines = ['/* SPDX-License-Identifier: GPL-3.0-only */',
             '/* generated by tools/kid_knight.py: the robot knight, 32 x 32, one letter a pixel (kid.c kid_kpal) */',
             '#define KID_KN_N %d' % len(names)]
    lines += ['#define KID_KN_%s %d' % (n.upper(), i) for i, n in enumerate(names)]
    lines.append('static const char KID_KN[KID_KN_N][32][33] = {')
    sheet = Image.new('RGB', (len(names) * 200, 210), (27, 31, 59)) if prev else None
    for i, n in enumerate(names):
        im = knight(**POSES[n]); px = im.load()
        lines.append('    { /* %s */' % n)
        for y in range(N):
            row = ''.join(L[px[x, y]] for x in range(N))
            lines.append('        "%s",' % row)
            if sheet:
                for x in range(N):
                    if px[x, y]: sheet.paste(PAL[L[px[x, y]]], (i * 200 + 4 + x * 6, 8 + y * 6, i * 200 + 10 + x * 6, 14 + y * 6))
        lines.append('    },')
    lines.append('};')
    open(out_h, 'w').write('\n'.join(lines) + '\n')
    if sheet: sheet.save(prev)
    print('ok', len(names), names)
