/* SPDX-License-Identifier: GPL-3.0-only */
/* KID MODE (stage 1): a drum toy for a young child, on top of Felucca.
 *
 * Three rules for the screen: one big thing on it at a time; it shows what is happening right now; it reacts, it
 * does not keep a history. So no words and no map: at rest the kit's picture, big; each hit fills the screen with
 * that sound's colour and its picture, which pops in a little larger and settles. The newest hit wins, but a picture
 * stays at least KID_MIN_MS (no strobe while a child mashes); after KID_REST_MS of quiet the kit comes back.
 *
 * Keys: the 16 white keys go through the 8 drums in turn, then round again from the 9th (kick, low tom, snare, clap,
 * rim, closed hat, open hat, crash: the DRUM engine's STD kit, GM notes, seq.c KID_DRUM_NOTE), on track 1 (KID_TRK),
 * which kid mode sets to DRUM. The 11 black keys, in their groups of 3 2 3 2 1, are the five silly sounds: silent and
 * not shown until stage 2. A zone's keys light while it sounds.
 *
 * In and out: kid mode is on at power-on (KID_DEFAULT). OCT- and REC held together for 3 s, nothing else touched,
 * leave it for the full Felucca, and the same hold comes back. While it is on, kid_input has the panel: the normal
 * UI sees no button, knob or key edge (the keys still play through seq.c keyboard_block, which kid mode steers).
 *
 * Drawing: pixel pictures (24 x 24, each pixel a 7 x 7 block; kid_sprites.h) on the full screen, in two 240 x 120
 * strips (gfx.c CV_MAX), only when the picture changes. */

#ifndef KID_DEFAULT
#define KID_DEFAULT 1u
#endif
#define KID_HOLD_MS 3000u
#define KID_LIT_MS 140u          /* a zone's keys stay lit */
#define KID_MIN_MS 100u          /* a picture stays at least this long (the newest hit waits, then wins) */
#define KID_POP_MS 70u           /* the picture's pop: drawn larger, then settled */
#define KID_REST_MS 900u         /* quiet this long: the kit's picture again */
#define KID_SILLY_ON 0u          /* stage 2: the silly sounds play and show */

static uint8_t kid_dirty = 1, kid_booted, kid_pop;
static int8_t kid_cur = -1, kid_pend = -1;      /* the zone shown (-1: the kit, at rest), the newest hit waiting */
static uint32_t kid_cur_t;
static uint32_t kid_lit_ms[KID_NZONE];
static uint32_t kid_hold_t;

#define KID_BG RGB(27, 31, 59)
#define KID_INK RGB(43, 33, 64)
#define KID_WHITE RGB(255, 255, 255)

static const uint16_t KID_COL[KID_NZONE] = {
    RGB(255, 107, 154), RGB(255, 159, 67), RGB(255, 201, 60), RGB(79, 163, 247), RGB(195, 199, 214),
    RGB(60, 199, 180), RGB(91, 216, 107), RGB(179, 155, 255),                            /* the 8 drums */
    RGB(255, 179, 209), RGB(255, 217, 138), RGB(166, 240, 228), RGB(184, 216, 255), RGB(224, 208, 255),   /* silly */
};

/* ---------------------------------------------------------- pictures --- */
#include "kid_sprites.h"   /* KID_SPR: 24 x 24 pixel pictures, one letter a pixel (tools/kid_sprites.py) */
#define KID_SPR_KIT 8u

/* a + (b - a) * pct / 100 in full colour (gfx.c ux_mix turns grey in Felucca's mono themes; kid mode is always colour) */
static uint16_t kid_mix(uint16_t a, uint16_t b, int32_t pct)
{
    static const uint8_t SH[3] = {11, 5, 0}, MK[3] = {31, 63, 31};
    uint32_t out = 0, k;
    for (k = 0; k < 3u; k++) {
        int32_t x = (a >> SH[k]) & MK[k], d = (((b >> SH[k]) & MK[k]) - x) * pct;
        out |= (uint32_t)(x + (d + (d >= 0 ? 50 : -50)) / 100) << SH[k];
    }
    return (uint16_t)out;
}

/* the colour of letter ch in picture i on screen colour bg (zones: shades of their own colour; the kit: on navy) */
static uint16_t kid_pal(char ch, uint32_t i, uint16_t bg)
{
    const int kit = i == KID_SPR_KIT;
    switch (ch) {
    case 'K': return kit ? RGB(200, 205, 235) : KID_INK;
    case 'W': case 'B': return KID_WHITE;
    case 'D': return kit ? RGB(70, 60, 110) : kid_mix(KID_INK, bg, 28);
    case 'S': return kit ? RGB(90, 80, 140) : kid_mix(bg, KID_INK, 35);
    case 'L': return kit ? RGB(255, 217, 138) : kid_mix(bg, KID_WHITE, 50);
    case 'G': return RGB(176, 180, 198);
    case 'Y': return RGB(255, 214, 90);
    default: return bg;
    }
}

/* picture i, each of its pixels an sc x sc block, centred on (cx, cy), on screen colour bg */
static void kid_sprite(uint32_t i, int32_t cx, int32_t cy, int32_t sc, uint16_t bg)
{
    const int32_t x0 = cx - 12 * sc, y0 = cy - 12 * sc;
    int32_t x, y;
    for (y = 0; y < 24; y++)
        for (x = 0; x < 24; x++) {
            char ch = KID_SPR[i][y][x];
            if (ch != '.')
                cv_rect(x0 + x * sc, y0 + y * sc, sc, sc, kid_pal(ch, i, bg));
        }
}

/* ------------------------------------------------------------ screen --- */
/* the picture: the kit at rest (cur < 0), else zone cur filling the screen, popped (larger) or settled */
static void kid_scene(int32_t cur, int pop)
{
    int32_t i;
    if (cur < 0) {
        kid_sprite(KID_SPR_KIT, 120, 108, 7, KID_BG);                  /* the kit (stage 1: one), and its dots */
        for (i = 0; i < 4; i++)
            cv_rect(96 + i * 14 - (i == 0), 219 - (i == 0), i == 0 ? 8 : 6, i == 0 ? 8 : 6,
                    i == 0 ? KID_WHITE : kid_mix(KID_BG, KID_WHITE, 35));
        return;
    }
    kid_sprite((uint32_t)cur, 120, 120, pop ? 8 : 7, KID_COL[cur]);    /* 192 px popped, 168 settled */
}

static void kid_paint(void)
{
    uint32_t s;
    uint16_t bg = kid_cur < 0 ? KID_BG : KID_COL[kid_cur];
    for (s = 0; s < 2u; s++) {
        cv_begin(240, 120, bg);
        cv_oy = -(int32_t)(s * 120u);
        kid_scene(kid_cur, kid_pop);
        cv_oy = 0;
        cv_blit(0, s * 120u);
    }
}

/* the zones struck since the last look (seq.c, the audio ISR) -> their lit time (the keys' LEDs) */
static uint32_t kid_poll(void)
{
    uint32_t now = fm1_ms, z, lit = 0;
    uint16_t h = kid_hit;
    if (h) {
        kid_hit &= (uint16_t)~h;
        for (z = 0; z < KID_NZONE; z++)
            if ((h >> z) & 1u)
                kid_lit_ms[z] = now | 1u;
    }
    for (z = 0; z < KID_NZONE; z++) {
        if (kid_lit_ms[z] && (int32_t)(now - kid_lit_ms[z]) < (int32_t)KID_LIT_MS)   /* (signed: now | 1 may be ahead) */
            lit |= 1u << z;
        else
            kid_lit_ms[z] = 0;
    }
    return lit;
}

/* what to show now: the newest hit (after KID_MIN_MS of the one before), the pop settling, the rest */
static void kid_draw(void)
{
    uint32_t now = fm1_ms, last = kid_last;
    int32_t age = (int32_t)(now - kid_cur_t);
    (void)kid_poll();
    if (last) {
        kid_last = 0;
        if (last - 1u < 8u || KID_SILLY_ON)
            kid_pend = (int8_t)(last - 1u);
    }
    if (kid_pend >= 0 && (kid_cur < 0 || age >= (int32_t)KID_MIN_MS)) {
        kid_cur = kid_pend;
        kid_pend = -1;
        kid_cur_t = now;
        kid_pop = 1;
        kid_dirty = 1;
    } else if (kid_cur >= 0 && kid_pop && age >= (int32_t)KID_POP_MS) {
        kid_pop = 0;
        kid_dirty = 1;
    } else if (kid_cur >= 0 && kid_pend < 0 && age >= (int32_t)KID_REST_MS) {
        kid_cur = -1;
        kid_dirty = 1;
    }
    if (!kid_dirty)
        return;
    kid_dirty = 0;
    kid_paint();
}

/* the keys glow; a zone's keys light while it sounds; PLAY glows (stage 3: the loop) */
static void kid_leds(void)
{
    uint8_t nl[FM1_NCOL] = {0}, nd[FM1_NCOL] = {0};
    uint32_t k, c, lit = kid_poll();
    for (k = 0; k < 27u; k++) {
        led_put(nd, 14u + k, 1);
        if ((lit >> kid_zone(k)) & 1u)
            led_put(nl, 14u + k, 1);
    }
    led_put(nd, panel.btn[B_PLAY], 1);
    fm1_led_dim_level(0);
    for (c = 0; c < FM1_NCOL; c++) {
        fm1_led_dim[c] = nd[c];
        fm1_led_breath[c] = 0;
        fm1_led_mid[c] = 0;
        fm1_led[c] = nl[c];
    }
}

/* ------------------------------------------------------------- in / out --- */
static void kid_enter(void)
{
    track_t *t = &trk[KID_TRK];
    if (ENGINES[eng_idx(t->eng_req)] != &ENG_DRUM)
        set_engine_of(t, ENGI_DRUM);                    /* DRUM, its first preset: DRUM KIT (STD) */
    song.sel = (uint8_t)KID_TRK;
    led_pos_init();
    kid_hit = 0;
    kid_last = 0;
    kid_cur = kid_pend = -1;
    kid_on = 1;
    kid_dirty = 1;
}
static void kid_leave(void)
{
    kid_on = 0;
    scr_wake_now();                                     /* the full UI: awake, not idle (kid mode's input was its own) */
    lcd_fill(0, 0, 240, 240, T_BG);
    ui.force = 1;
}

/* the grown-up hold: OCT- and REC, nothing else, KID_HOLD_MS; 1 when it has just completed */
static int kid_hold(void)
{
    const uint32_t want = (1u << panel.btn[B_OCTDN]) | (1u << panel.btn[B_REC]);   /* (labels -> the matrix's ids) */
    if (fm1_in.buttons == want && !fm1_in.notes) {
        if (!kid_hold_t)
            kid_hold_t = fm1_ms | 1u;
        else if ((int32_t)(fm1_ms - kid_hold_t) >= (int32_t)KID_HOLD_MS) {
            kid_hold_t = 0xFFFFFFFFu;                   /* done: wait for the buttons to be let go */
            return 1;
        }
    } else if (fm1_in.buttons != want || fm1_in.notes)
        kid_hold_t = 0;
    return 0;
}

/* ui_input's first look (ui_input.c): 1 = kid mode has the panel this frame */
static int kid_input(void)
{
    if (!kid_booted) {
        kid_booted = 1;
        if (KID_DEFAULT)
            kid_enter();
    }
    if (kid_hold_t != 0xFFFFFFFFu && kid_hold()) {
        if (kid_on)
            kid_leave();
        else
            kid_enter();
    } else if (kid_hold_t == 0xFFFFFFFFu && !fm1_in.buttons)
        kid_hold_t = 0;
    if (!kid_on)
        return 0;
    if (fm1_in.notes | fm1_in.buttons)
        scrn.idle = fm1_ms;                             /* (what SCREEN OFF and ANIM IDLE count as use) */
    (void)fm1_input_edges(0);                           /* the normal UI sees nothing that happens in kid mode */
    (void)fm1_input_note_edges();
    midi_take();
    return 1;
}
