/* SPDX-License-Identifier: GPL-3.0-only */
/* KID MODE: a drum toy for a young child, on top of Felucca, with a robot knight on the screen.
 *
 * Three rules for the screen: one big thing on it at a time; it shows what is happening right now; it reacts, it
 * does not keep a history. So no words and no map: the knight stands in the middle of a dark screen, nothing around
 * it. While nothing plays it idles (a slow breath, as the sprites of old games do); while the loop plays it dances to
 * it. A hit flashes that drum's picture on its colour (KID_FLASH_MS), then the knight does that drum's move with its
 * eyes in the drum's colour (KID_MOVE_MS), then it goes back to dancing. While the loop plays, each of its drums
 * as it comes round makes the knight do that drum's move (KID_BEAT_MS), so it dances the beat it was given. The newest hit wins, but each flash stays at
 * least KID_MIN_MS (no strobe while a child mashes).
 *
 * Keys: the 16 white keys go through the 8 drums in turn, then round again from the 9th (kick, low tom, snare, clap,
 * rim, closed hat, open hat, crash: the DRUM engine's STD kit, GM notes, seq.c KID_DRUM_NOTE), on track 1 (KID_TRK),
 * which kid mode sets to DRUM. The 11 black keys, in their groups of 3 2 3 2 1, are the five silly sounds: silent and
 * not shown until stage 2. A zone's keys light while it sounds.
 *
 * The loop (seq.c kid_loop_*): the first hit starts it; every hit is kept in it, 32 at most (then the oldest goes).
 * PLAY stops it and starts it again; EDIT held KID_CLEAR_MS on its own lets every hit go.
 *
 * In and out: kid mode is on at power-on (KID_DEFAULT). OCT- and REC held together for 3 s, nothing else touched,
 * leave it for the full Felucca, and the same hold comes back. While it is on, kid_input has the panel: the normal
 * UI sees no button, knob or key edge (the keys still play through seq.c keyboard_block, which kid mode steers).
 *
 * Drawing: pixel pictures (the knight 32 x 32 in 6 x 6 blocks, kid_knight.h; the drums 24 x 24 in 7 x 7 or 8 x 8
 * blocks, kid_sprites.h) on the full screen, in two 240 x 120 strips (gfx.c CV_MAX), only when the picture changes. */

#ifndef KID_DEFAULT
#define KID_DEFAULT 1u
#endif
#define KID_HOLD_MS 3000u
#define KID_LIT_MS 140u          /* a zone's keys stay lit */
#define KID_MIN_MS 250u          /* a picture stays at least this long (the newest hit waits, then wins) */
#define KID_POP_MS 90u           /* the flash's pop: drawn larger, then settled */
#define KID_FLASH_MS 320u        /* a hit: its drum's picture this long, */
#define KID_MOVE_MS 450u         /* then the knight's move this long */
#define KID_IDLE_MS 700u         /* the idle breath's frames */
#define KID_CLEAR_MS 1500u       /* EDIT held this long: the loop is cleared */
#define KID_BEAT_MS 190u         /* the loop's drums: the knight does a drum's move this long as it comes round */
#define KID_SILLY_ON 0u          /* stage 2: the silly sounds play and show */

static uint8_t kid_booted;
static int8_t kid_cur = -1, kid_pend = -1;      /* the hit shown (-1: none, the knight dances), the newest waiting */
static uint32_t kid_cur_t;
static uint32_t kid_scene_key = 0xFFFFFFFFu;    /* what is on the screen (kid_paint) */
static int8_t kid_lp = -1;                      /* the loop's drum the knight plays now (-1: none), since kid_lp_t */
static uint32_t kid_lp_t;
static uint8_t kid_lp_seen;                     /* seq.c kid_fired_n as last seen */
static uint32_t kid_lit_ms[KID_NZONE];
static uint32_t kid_hold_t, kid_clear_t;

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
#include "kid_knight.h"    /* KID_KN: the knight, 32 x 32, one letter a pixel (tools/kid_knight.py) */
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

/* the knight's colours: letter ch, its eyes (and chest light) eye */
static uint16_t kid_kpal(char ch, uint16_t eye)
{
    switch (ch) {
    case 'K': return KID_INK;
    case 'M': return RGB(214, 218, 232);
    case 'm': return RGB(150, 156, 184);
    case 'V': return RGB(30, 28, 52);
    case 'E': return eye;
    case 'P': return RGB(255, 77, 77);
    case 'p': return RGB(190, 40, 60);
    case 'G': return RGB(255, 201, 60);
    case 'S': return RGB(79, 140, 247);
    case 's': return RGB(50, 95, 190);
    case 'W': return RGB(245, 248, 255);
    case 'w': return RGB(170, 180, 205);
    case 'B': return RGB(140, 90, 50);
    default: return KID_WHITE;                       /* D: dust, sparks */
    }
}

/* knight pose i, 6 x 6 blocks, in the middle of the screen (192 px); a row's runs of one colour as one block each */
static void kid_knight(uint32_t i, uint16_t eye)
{
    int32_t x, y, x1;
    for (y = 0; y < 32; y++)
        for (x = 0; x < 32; x = x1) {
            char ch = KID_KN[i][y][x];
            for (x1 = x + 1; x1 < 32 && KID_KN[i][y][x1] == ch; x1++)
                ;
            if (ch != '.')
                cv_rect(24 + x * 6, 24 + y * 6, (x1 - x) * 6, 6, kid_kpal(ch, eye));
        }
}

#define KID_EYE RGB(110, 240, 255)
/* the scene as one number: bits 0..7 the knight's pose or the drum, 8..11 the drum whose colour (+ 1, 0 none),
 * 12 a drum's flash (else the knight), 13 the flash popped */
static uint32_t kid_scene_now(uint32_t now)
{
    int32_t age = (int32_t)(now - kid_cur_t);
    if (kid_cur >= 0 && age < (int32_t)KID_FLASH_MS)
        return 1u << 12 | (age < (int32_t)KID_POP_MS ? 1u << 13 : 0u) | (uint32_t)(kid_cur + 1) << 8 | (uint32_t)kid_cur;
    if (kid_cur >= 0 && age < (int32_t)(KID_FLASH_MS + KID_MOVE_MS))
        return (uint32_t)(kid_cur + 1) << 8 | (KID_KN_KICK + (uint32_t)kid_cur);
    kid_cur = -1;
    if (kid_run && kid_lp >= 0 && (int32_t)(now - kid_lp_t) < (int32_t)KID_BEAT_MS)   /* the loop's drum: its move */
        return (uint32_t)(kid_lp + 1) << 8 | (KID_KN_KICK + (uint32_t)kid_lp);
    if (kid_run) {                                   /* the dance, by the loop's 1/8s: down, up, foot tap, up */
        static const uint8_t D[4] = {KID_KN_DANCE_B, KID_KN_DANCE_A, KID_KN_DANCE_C, KID_KN_DANCE_A};
        return D[(kid_step >> 1) & 3u];
    }
    return (now / KID_IDLE_MS) & 1u ? KID_KN_IDLE_B : KID_KN_DANCE_A;   /* idle: breathing */
}

static void kid_paint(uint32_t sc)
{
    uint32_t s, zone = (sc >> 8) & 15u;
    uint16_t bg = (sc >> 12) & 1u ? KID_COL[zone - 1u] : KID_BG;
    for (s = 0; s < 2u; s++) {
        cv_begin(240, 120, bg);
        cv_oy = -(int32_t)(s * 120u);
        if ((sc >> 12) & 1u)
            kid_sprite(sc & 0xFFu, 120, 120, (sc >> 13) & 1u ? 8 : 7, bg);   /* the drum: 192 px popped, 168 */
        else
            kid_knight(sc & 0xFFu, zone ? KID_COL[zone - 1u] : KID_EYE);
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

/* what to show now: the newest hit (after KID_MIN_MS of the one before), else the knight; drawn when it changes */
static void kid_draw(void)
{
    uint32_t now = fm1_ms, last = kid_last, sc;
    int32_t age = (int32_t)(now - kid_cur_t);
    (void)kid_poll();
    if (last) {
        kid_last = 0;
        if (last - 1u < 8u || KID_SILLY_ON)
            kid_pend = (int8_t)(last - 1u);
    }
    if (kid_fired_n != kid_lp_seen) {                    /* the loop sounded drums: the knight plays the first */
        uint32_t m = kid_fired, z;
        kid_lp_seen = kid_fired_n;
        for (z = 0; z < 8u && !((m >> z) & 1u); z++)
            ;
        if (z < 8u) {
            kid_lp = (int8_t)z;
            kid_lp_t = now;
        }
    }
    if (kid_pend >= 0 && (kid_cur < 0 || age >= (int32_t)KID_MIN_MS)) {
        kid_cur = kid_pend;
        kid_pend = -1;
        kid_cur_t = now;
    }
    sc = kid_scene_now(now);
    if (sc == kid_scene_key)
        return;
    kid_scene_key = sc;
    kid_paint(sc);
}

/* the keys glow; a zone's keys light while it sounds; PLAY glows, and blinks on the beat while the loop plays */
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
    if (kid_run && (kid_step & 3u) < 2u)
        led_put(nl, panel.btn[B_PLAY], 1);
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
    kid_scene_key = 0xFFFFFFFFu;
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
    {                                                   /* PLAY pressed: the loop stops, or starts again (from */
        static uint32_t prev;                           /* the buttons themselves: ui_input took the edges already) */
        const uint32_t play = 1u << panel.btn[B_PLAY];
        if (fm1_in.buttons & play & ~prev)
            kid_req = KID_REQ_PLAY;
        prev = fm1_in.buttons;
    }
    (void)fm1_input_edges(0);                           /* the normal UI sees nothing that happens in kid mode */
    if (fm1_in.buttons == 1u << panel.btn[B_EDIT]) {    /* EDIT held on its own: the loop is cleared */
        if (!kid_clear_t)
            kid_clear_t = fm1_ms | 1u;
        else if (kid_clear_t != 0xFFFFFFFFu && (int32_t)(fm1_ms - kid_clear_t) >= (int32_t)KID_CLEAR_MS) {
            kid_req = KID_REQ_CLEAR;
            kid_clear_t = 0xFFFFFFFFu;                  /* once a hold */
        }
    } else
        kid_clear_t = 0;
    (void)fm1_input_note_edges();
    midi_take();
    return 1;
}
