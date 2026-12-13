/* SPDX-License-Identifier: GPL-3.0-only */
/* 6 Snowflake 7: a snowflake-growth synthesizer and song machine for the M-VAVE FM-1.
 * Built on the Dinghy / Felucca / SLOOP platform (Leo Kuroshita, isod89, zvenson) and GAZE-1's FM-1 Live support.
 *
 * Every sound grows like a crystal (sf_dsp.h); every song grows a real snowflake and plays it as its score
 * (sf_grow.h, sf_song.h); the screen is the microscope slide where you watch it grow (sf_ui.h).
 *
 * Rules of the road: integers only, no float, no 64-bit division (docs/RULES.md). */

#define APP_NAME "6 SNOWFLAKE 7"
static void app_idle(void);
#define LCD_IDLE app_idle
#define CV_MAX (240u * 60u)
#include "platform.c"
#if BOARD_SMK37
#include "smk_wheel.h"
#endif

#if defined(DINGHY_WASM) || defined(DINGHY_HOST)
#define SF_POOL
#else
#define SF_POOL __attribute__((section(".pool")))
#endif
#include "sf_dsp.h"
#include "sf_grow.h"
#include "sf_song.h"
#include "sf_presets.h"
#include "sf_ui.h"

/* ------------------------------------------------------------------------------------------------ state */

enum { PG_HOME, PG_HABIT, PG_W1, PG_W2, PG_VOICE, PG_ENV, PG_SHIM, PG_SONG, PG_MIX, PG_DRUMS, PG_GALLERY, PG_ARP, PG_GLOBAL, PG_CODE, PG_COUNT };
static const char *const SF_PAGE_NAMES[PG_COUNT] = {
    "FLAKE", "HABIT PAD", "WEATHER I", "WEATHER II", "VOICE", "ENVELOPE", "SHIMMER", "SONG", "MIX", "DRUMS", "GALLERY", "DRIFT ARP",
    "GLOBAL", "CODE"};

#define SF_NGAL 8u
typedef struct {
    uint8_t version, preset, midi_ch, form;
    int8_t oct;
    uint8_t key_over, bpm_over, kit_over;
    uint8_t choir, evolve, motion, gal_sel;
    uint8_t arp_on, arp_rate, arp_shape, arp_oct;
    uint8_t scale, volume;                       /* the scale now (as the form), the master level */
    uint8_t start_quiet;                         /* 0: a start plays its flake (in what was padding: v5 saves read 0) */
    sf_code_t code;
    sf_code_t gallery[SF_NGAL];
    sf_patch_t patch;
} sf_store_t;
#define SF_STORE_VERSION 5u                     /* 4: 64-bit codes (form x scale); 5: scale, volume */
#define SF_DICE_BLOB 7u                         /* the start-up dice (blob 7 of NBLOB) */

static sf_store_t g;                            /* what survives a power-off */
static sf_patch_t *const gp = &g.patch;
static uint8_t g_page, g_dirty, g_touched = 255, g_save_pending, g_growing, g_grow_play, g_grow_draw;
static sf_code_t g_grow_code;
static uint32_t g_toast_ms, g_flash_dirty_ms, g_sel_tap_ms;
static uint32_t g_toast_len = 1600u;              /* how long the toast stays (the form at a start: longer) */
static uint8_t g_was_playing;
static sf_code_t g_edit;                        /* the CODE page: the code being typed, and the place at the cursor */
static uint8_t g_edit_place;
static uint8_t g_empty_n;                       /* GALLERY knob 4: clicks towards emptying the slot (4 empty it) */
static uint32_t g_empty_ms;
/* the audio interrupt's load, in % of its time (the FM-1 only; shown by a second tap of SEL) */
static volatile uint32_t sf_cpu_now, sf_cpu_peak, sf_cpu_over;
static char g_toast[40];
static uint32_t g_rng = 0x2545F491u;
static uint32_t g_idle_ok;
static int32_t g_drawn_arm = -2, g_drawn_rad = -2;
static uint32_t g_drawn_played;
enum { D_BAR = 1, D_MAIN = 2, D_KNOBS = 4, D_ALL = 7 };

static uint32_t sf_rand_m(void)
{
    uint32_t x = g_rng;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    g_rng = x;
    return x;
}

static void sf_toast(const char *s)
{
    g_toast[0] = 0;
    sf_cat(g_toast, s, sizeof g_toast);
    g_toast_ms = fm1_ms ? fm1_ms : 1u;
    g_toast_len = 1600u;
    g_dirty |= D_BAR;
#ifdef FM1_LIVE_SUPPORT
    fm1_live_sr_say(1u, s);
#endif
}

/* ------------------------------------------------------------------------------------------------ knobs */

enum { K_PCT, K_TEMP, K_HABIT, K_FORM, K_BPM, K_KEY, K_KIT, K_ONOFF, K_MIDI, K_RATE, K_SHAPE, K_OCTS, K_SLOT, K_NONE, K_SCALE, K_START };
typedef struct { const char *lbl; uint8_t kind; uint8_t *p; } sf_knob_t;
static const sf_knob_t SF_KNOBS[PG_COUNT][4] = {
    {{"TEMP", K_TEMP, &g.patch.temp}, {"HUMID", K_PCT, &g.patch.humid}, {"GROW", K_PCT, &g.patch.grow}, {"VOLUME", K_PCT, &g.volume}},
    {{"TEMP", K_TEMP, &g.patch.temp}, {"HUMID", K_PCT, &g.patch.humid}, {"GROW", K_PCT, &g.patch.grow}, {"VOLUME", K_PCT, &g.volume}},
    {{"RIME", K_PCT, &g.patch.rime}, {"HEXAD", K_PCT, &g.patch.hexad}, {"KOCH", K_PCT, &g.patch.koch}, {"LAKE", K_PCT, &g.patch.lake}},
    {{"SNOW", K_PCT, &g.patch.snow}, {"CAVE", K_PCT, &g.patch.cave}, {"WIND", K_PCT, &g.patch.wind}, {"DECAY", K_PCT, &g.patch.decay}},
    {{"LEAD", K_HABIT, &g.patch.hb_lead}, {"PAD", K_HABIT, &g.patch.hb_pad}, {"SPARK", K_HABIT, &g.patch.hb_spark}, {"BASS", K_HABIT, &g.patch.hb_bass}},
    {{"ATK", K_PCT, &g.patch.atk}, {"DEC", K_PCT, &g.patch.dec}, {"SUS", K_PCT, &g.patch.sus}, {"REL", K_PCT, &g.patch.rel}},
    {{"VIB", K_PCT, &g.patch.vib}, {"RATE", K_PCT, &g.patch.vib_rate}, {"SPIN", K_PCT, &g.patch.spin}, {"TWINKLE", K_PCT, &g.patch.twinkle}},
    {{"FORM", K_FORM, &g.form}, {"SCALE", K_SCALE, &g.scale}, {"KEY", K_KEY, &g.key_over}, {"BPM", K_BPM, &g.bpm_over}},
    {{"LEAD", K_PCT, &g.patch.lvl_lead}, {"PAD", K_PCT, &g.patch.lvl_pad}, {"BASS", K_PCT, &g.patch.lvl_bass}, {"CHOIR", K_PCT, &g.choir}},
    {{"KIT", K_KIT, &g.kit_over}, {"DRUMS", K_PCT, &g.patch.lvl_drum}, {"", K_NONE, 0}, {"", K_NONE, 0}},
    {{"SLOT", K_SLOT, &g.gal_sel}, {"", K_NONE, 0}, {"", K_NONE, 0}, {"", K_NONE, 0}},
    {{"ARP", K_ONOFF, &g.arp_on}, {"RATE", K_RATE, &g.arp_rate}, {"SHAPE", K_SHAPE, &g.arp_shape}, {"OCTS", K_OCTS, &g.arp_oct}},
    {{"MIDI", K_MIDI, &g.midi_ch}, {"EVOLVE", K_ONOFF, &g.evolve}, {"MOTION", K_ONOFF, &g.motion}, {"START", K_START, &g.start_quiet}},
    {{"PLACE", K_NONE, 0}, {"CHAR", K_NONE, 0}, {"", K_NONE, 0}, {"", K_NONE, 0}},   /* CODE: drawn by sf_draw_bottom */
};

static uint32_t sf_kind_max(uint32_t kind)
{
    switch (kind) {
    case K_HABIT: return HB_COUNT - 1u;
    case K_FORM: return FM_COUNT - 1u;
    case K_SCALE: return SF_NSCALES - 1u;
    case K_BPM: return 160u;
    case K_KEY: return 12u;
    case K_KIT: return KIT_COUNT;
    case K_ONOFF: return 1u;
    case K_START: return 1u;
    case K_MIDI: return 16u;
    case K_RATE: return 3u;
    case K_SHAPE: return 2u;
    case K_OCTS: return 2u;
    case K_SLOT: return SF_NGAL - 1u;
    case K_NONE: return 0u;
    default: return 127u;
    }
}

static void sf_knob_text(uint32_t kind, uint32_t v, char *s)
{
    static const char *const RATE[4] = {"1/4", "1/8", "1/16", "3/16"};
    static const char *const SHAPE[3] = {"UP", "DOWN", "KOCH"};
    s[0] = 0;
    switch (kind) {
    case K_TEMP: { uint32_t c = (v / 4u) * 30u / 31u; s[0] = '-'; sf_utoa(s + 1, c); sf_cat(s, "C", 12); if (!c) { s[0] = '0'; s[1] = 'C'; s[2] = 0; } break; }
    case K_HABIT: sf_cat(s, SF_HABITS[v % HB_COUNT].abbr, 12); break;
    case K_FORM: sf_cat(s, SF_FORMS[v % FM_COUNT].abbr, 12); break;
    case K_SCALE: sf_cat(s, SF_SCALE_NAMES[v % SF_NSCALES], 12); break;
    case K_BPM: if (v < 40u) sf_cat(s, "AUTO", 12); else sf_utoa(s, v); break;
    case K_KEY: if (!v) sf_cat(s, "AUTO", 12); else sf_cat(s, SF_NOTE_NAMES[(v - 1u) % 12u], 12); break;
    case K_KIT: if (!v) sf_cat(s, "AUTO", 12); else sf_cat(s, SF_KITS[(v - 1u) % KIT_COUNT].abbr, 12); break;
    case K_ONOFF: sf_cat(s, v ? "ON" : "OFF", 12); break;
    case K_START: sf_cat(s, v ? "QUIET" : "PLAY", 12); break;
    case K_MIDI: if (!v) sf_cat(s, "OMNI", 12); else sf_utoa(s, v); break;
    case K_RATE: sf_cat(s, RATE[v & 3u], 12); break;
    case K_SHAPE: sf_cat(s, SHAPE[v % 3u], 12); break;
    case K_OCTS: sf_utoa(s, v + 1u); break;
    case K_SLOT: sf_utoa(s, v + 1u); break;
    case K_NONE: break;
    default: sf_utoa(s, (v * 100u + 63u) / 127u); break;
    }
}

/* ------------------------------------------------------------------------------------------------ songs */

static uint32_t sf_t32(void) { return gp->temp >> 2; }
static uint32_t sf_h32(void) { return gp->humid >> 2; }

/* grow a flake for a code; when it is grown, compose and (maybe) play */
static void sf_grow_code(sf_code_t code, uint32_t play)
{
    int32_t a, b, c;
    sf_growth_params(SF_CODE_TEMP(code), SF_CODE_HUMID(code), SF_CODE_SEED(code), &a, &b, &c);
    sf_grow_begin(a, b, c);
    g_growing = 1;
    g_grow_play = (uint8_t)play;
    g_grow_code = code;
    g_dirty |= D_MAIN | D_BAR;
}

/* a new flake: everything in its code is a surprise (form, key, weather, seed), and so are the sound preset and
 * the lead voice (the ALGORITHM encoder's), whatever was dialled before; the form and the Habit Pad follow the
 * code, so what you see is what grew. A key set with SEL + C4..B4 is kept. */
static void sf_load_preset(uint32_t i);
static const uint8_t SF_LEADS[5] = {HB_PLATE, HB_STELLAR, HB_NEEDLE, HB_COLUMN, HB_CHOIR};   /* (not pad or bass) */
static void sf_new_flake(uint32_t play)
{
    uint32_t form = sf_rand_m() % FM_COUNT;
    uint32_t key = g.key_over ? (uint32_t)g.key_over - 1u : sf_rand_m() % 12u;
    uint32_t t = (sf_rand_m() >> 7) & 31u, h = (sf_rand_m() >> 11) & 31u;
    uint32_t scale = (sf_rand_m() >> 9) % SF_NSCALES;
    sf_code_t code = sf_code_make(form, scale, key, t, h, sf_rand_m() & 0x7FFFu);
    sf_load_preset((sf_rand_m() >> 8) % SF_NPRESETS);
    gp->hb_lead = SF_LEADS[(sf_rand_m() >> 8) % 5u];
    g.form = (uint8_t)form;
    g.scale = (uint8_t)scale;
    gp->temp = (uint8_t)(t * 4u + 2u);
    gp->humid = (uint8_t)(h * 4u + 2u);
    g_dirty |= D_KNOBS;
    sf_grow_code(code, play);
}

/* the same flake, another form or key: compose again, no growing */
static void sf_recompose(sf_code_t code, int32_t play)
{
    if (sf_seq_req) return;                      /* (the audio has not taken the last one yet) */
    sf_compose(&sf_scores[sf_seq_cur ^ 1u], code, &sf_flake);
    g.code = code;
    sf_seq_req = play ? 1u : 4u;
    g_dirty |= D_ALL;
}

static void sf_apply_params(void)
{
    sf_params_t *p = (sf_params_t *)&sf_p;
    p->temp = gp->temp; p->humid = gp->humid; p->grow = gp->grow;
    p->rime = gp->rime; p->hexad = gp->hexad; p->koch = gp->koch; p->lake = gp->lake;
    p->snow = gp->snow; p->cave = gp->cave; p->wind = gp->wind; p->decay = gp->decay;
    p->atk = gp->atk; p->dec = gp->dec; p->sus = gp->sus; p->rel = gp->rel;
    p->vib = gp->vib; p->vib_rate = gp->vib_rate; p->spin = gp->spin; p->twinkle = gp->twinkle;
    p->lvl_lead = gp->lvl_lead; p->lvl_pad = gp->lvl_pad; p->lvl_bass = gp->lvl_bass; p->lvl_drum = gp->lvl_drum;
    p->lvl_choir = g.choir;
    p->volume = g.volume;
    p->live_habit = gp->hb_lead;
    sf_hb[0] = gp->hb_lead; sf_hb[1] = gp->hb_pad; sf_hb[2] = gp->hb_spark; sf_hb[3] = gp->hb_bass;
    sf_bpm_over = g.bpm_over >= 40u ? g.bpm_over : 0u;
    sf_kit_over = g.kit_over;
    sf_arp_on = g.arp_on; sf_arp_rate = g.arp_rate; sf_arp_shape = g.arp_shape; sf_arp_oct = g.arp_oct;
}

static void sf_load_preset(uint32_t i)
{
    g.preset = (uint8_t)(i % SF_NPRESETS);
    g.patch = SF_PRESETS[g.preset];
    g_dirty |= D_ALL;
}

static void sf_defaults(void)
{
    uint32_t i;
    g.version = SF_STORE_VERSION;
    g.midi_ch = 0;
    g.oct = 0;
    g.form = FM_LULLABY;
    g.key_over = g.bpm_over = g.kit_over = 0;
    g.choir = 80;
    g.evolve = 1;
    g.motion = 1;
    g.gal_sel = 0;
    g.arp_on = 0; g.arp_rate = 2; g.arp_shape = 0; g.arp_oct = 1;
    g.scale = 0; g.volume = 127; g.start_quiet = 0;
    g.code = 0;
    for (i = 0; i < SF_NGAL; i++) g.gallery[i] = 0;
    sf_load_preset(0);
}

static void sf_save_flash(void)
{
    g.version = SF_STORE_VERSION;
    settings_save(&g, sizeof g);
    g_save_pending = 0;
    sf_toast("SAVED TO FLASH");
}

/* ------------------------------------------------------------------------------------------------ drawing */

/* the CODE page: what the place at the cursor means, in words (also for the screen reader) */
static void sf_code_place_text(sf_code_t c, uint32_t place, char *s, uint32_t cap)
{
    char n[8];
    s[0] = 0;
    switch (place) {
    case 0:
        sf_cat(s, SF_FORMS[SF_CODE_FORM(c)].name, cap); sf_cat(s, " ", cap); sf_cat(s, SF_SCALE_NAMES[SF_CODE_SCALE(c)], cap);
        break;
    case 1: sf_cat(s, "KEY ", cap); sf_cat(s, SF_NOTE_NAMES[SF_CODE_KEY(c)], cap); break;
    case 2:
        sf_cat(s, "-", cap); sf_utoa(n, SF_CODE_TEMP(c) * 30u / 31u); sf_cat(s, n, cap); sf_cat(s, "C ", cap);
        sf_cat(s, SF_NAKAYA_NAMES[sf_nakaya(SF_CODE_TEMP(c), SF_CODE_HUMID(c))], cap);
        break;
    case 3:
        sf_cat(s, "HUMID ", cap); sf_utoa(n, SF_CODE_HUMID(c) * 100u / 31u); sf_cat(s, n, cap); sf_cat(s, "% ", cap);
        sf_cat(s, SF_NAKAYA_NAMES[sf_nakaya(SF_CODE_TEMP(c), SF_CODE_HUMID(c))], cap);
        break;
    default: sf_cat(s, "SEED ", cap); sf_utoa(n, SF_CODE_SEED(c)); sf_cat(s, n, cap); break;
    }
}
static const char *const SF_PLACE_NAMES[7] = {"FORM, SCALE", "KEY", "TEMPERATURE", "HUMIDITY", "SEED", "SEED", "SEED"};
static void sf_draw_code_page(void)
{
    char t[12], m[40];
    uint32_t i, k;
    int32_t x0, w = 0, xs[8];
    sf_code_text(g_edit, t);
    for (k = 0; k < 8u; k++) { char ch[2] = {t[k], 0}; xs[k] = w; w += text_w(&FONT_L, ch) + 2; }
    x0 = 120 - w / 2;
    sf_code_place_text(g_edit, g_edit_place, m, sizeof m);
    for (i = 0; i < 3u; i++) {
        uint32_t y0 = SF_FY0 + i * 60u, cur = g_edit_place < 3u ? g_edit_place : g_edit_place + 1u;
        int32_t oy = -(int32_t)(i * 60u);
        cv_begin(240, i == 2u ? 58u : 60u, C_BG);
        cv_text(120 - text_w(&FONT_S, "TYPE A FLAKE CODE") / 2, 10 + oy, &FONT_S, "TYPE A FLAKE CODE", C_MUTED);
        for (k = 0; k < 8u; k++) {
            char ch[2] = {t[k], 0};
            cv_text(x0 + xs[k], 40 + oy, &FONT_L, ch, k == cur ? C_AMBER : k == 3u ? C_SLATE : C_ICE);
        }
        {
            char ch[2] = {t[cur], 0};
            cv_rect(x0 + xs[cur], 76 + oy, text_w(&FONT_L, ch), 3, C_AMBER);
        }
        cv_text(120 - text_w(&FONT_S, SF_PLACE_NAMES[g_edit_place]) / 2, 96 + oy, &FONT_S, SF_PLACE_NAMES[g_edit_place], C_CYAN);
        cv_text(120 - text_w(&FONT_S, m) / 2, 118 + oy, &FONT_S, m, C_ICE);
        cv_text(120 - text_w(&FONT_S, "PLAY GROWS IT") / 2, 152 + oy, &FONT_S, "PLAY GROWS IT", C_SLATE);
        cv_blit(0, y0);
    }
}
/* the CODE page: move the cursor (d places), or change the character there (d steps) */
static void sf_code_edit(int32_t move, int32_t step)
{
    char m[40];
    if (move) g_edit_place = (uint8_t)((uint32_t)((int32_t)g_edit_place + move + 7 * 8) % 7u);
    if (step) {
        uint32_t n = SF_CODE_PLACES[g_edit_place];
        uint32_t v = (uint32_t)((int32_t)sf_code_digit(g_edit, g_edit_place) + step + (int32_t)n * 8) % n;
        g_edit = sf_code_set_digit(g_edit, g_edit_place, v);
    }
    g_dirty |= D_MAIN | D_KNOBS;
#ifdef FM1_LIVE_SUPPORT
    sf_code_place_text(g_edit, g_edit_place, m, sizeof m);
    fm1_live_sr_say(1u, m);
#else
    (void)m;
#endif
}

static void sf_draw_main(void)
{
    if (g_page == PG_HABIT) {
        sf_draw_habit(sf_t32(), sf_h32());
        return;
    }
    if (g_page == PG_CODE) {
        sf_draw_code_page();
        return;
    }
    if (g_page == PG_GALLERY) {
        uint32_t i;
        for (i = 0; i < 3u; i++) {
            uint32_t y0 = SF_FY0 + i * 60u, j;
            cv_begin(240, i == 2u ? 58u : 60u, C_BG);
            for (j = 0; j < SF_NGAL; j++) {
                int32_t y = 4 + (int32_t)j * 22 - (int32_t)i * 60;
                char s[32] = "", t[12];
                uint16_t c = j == g.gal_sel ? C_AMBER : C_ICE;
                if (y < -18 || y > 60) continue;
                sf_utoa(s, j + 1u);
                sf_cat(s, "  ", sizeof s);
                if (g.gallery[j]) {
                    sf_cat(s, SF_FORMS[SF_CODE_FORM(g.gallery[j])].abbr, sizeof s);
                    sf_cat(s, "  ", sizeof s);
                    sf_code_text(g.gallery[j], t);
                    sf_cat(s, t, sizeof s);
                } else {
                    sf_cat(s, "- empty -", sizeof s);
                    c = j == g.gal_sel ? C_AMBER : C_SLATE;
                }
                cv_text(24, y, &FONT_S, s, c);
            }
            cv_blit(0, y0);
        }
        return;
    }
    if (g_growing) {
        sf_draw_flake(sf_flake.step, -1, 0, 0);
        return;
    }
    if (sf_seq_playing) {
        const sf_score_t *sc = &sf_scores[sf_seq_cur];
        uint32_t st = sf_seq_step, spsec = (uint32_t)sc->bars * 16u, sec = st / spsec, in = st % spsec, played = 0, k;
        int32_t rad = (int32_t)((in * (sf_flake.maxd + 1u)) / spsec);
        if (!g.motion) rad = SF_GR;
        for (k = 0; k < sec; k++) played |= 1u << k;
        sf_draw_flake(0xFFFFu, (int32_t)sec, rad, played);
        g_drawn_arm = (int32_t)sec;
        g_drawn_rad = rad;
        g_drawn_played = played;
    } else {
        sf_draw_flake(0xFFFFu, -1, 0, 0);
        g_drawn_arm = -1;
    }
}

/* the top bar: the flake's code is always at the right (the one growing, while it grows), so it can be read off
 * and shared at any moment; the left says the page, or on FLAKE what the song is doing */
static void sf_draw_top(void)
{
    char left[32] = "", right[24] = "";
    sf_code_t code = g_growing ? g_grow_code : g.code;
    uint32_t sec = 0;
    if (code) sf_code_text(code, right);
    if (sf_seq_playing && !g_growing) {
        const sf_score_t *sc = &sf_scores[sf_seq_cur];
        sec = sf_seq_step / ((uint32_t)sc->bars * 16u);
        if (sec > 5u) sec = 5u;
    }
    if (g_toast_ms) {                            /* a toast: the code stays if both fit */
        if (text_w(&FONT_S, g_toast) + text_w(&FONT_S, right) + 12 > 228 - (sf_batt >= 0 ? SF_BATT_W : 0)) right[0] = 0;
        sf_draw_bar(g_toast, right, C_AMBER);
        return;
    }
    if (g_page == PG_HOME) {
        if (g_growing) sf_cat(left, "GROWING...", sizeof left);
        else if (sf_seq_playing) {
            char n[4];
            sf_cat(left, SF_SEC_NAMES[sec], sizeof left);
            sf_cat(left, " ", sizeof left);
            sf_utoa(n, sec + 1u);
            sf_cat(left, n, sizeof left);
            sf_cat(left, "/6", sizeof left);
        } else sf_cat(left, SF_FORMS[g.form].name, sizeof left);
    } else {
        sf_cat(left, SF_PAGE_NAMES[g_page], sizeof left);
        if (g_growing) sf_cat(right, " ...", sizeof right);
        else if (sf_seq_playing) {
            char n[4];
            sf_cat(right, " ", sizeof right);
            sf_utoa(n, sec + 1u);
            sf_cat(right, n, sizeof right);
            sf_cat(right, "/6", sizeof right);
        }
    }
    sf_draw_bar(left, right, C_ICE);
}

/* what a knob shows on a page: its label and value (the screen's bottom row and the studio's knobs read the same) */
static const char *sf_knob_disp(uint32_t pg, uint32_t k, char *val)
{
    const sf_knob_t *kn = &SF_KNOBS[pg % PG_COUNT][k & 3u];
    const char *lbl = kn->lbl;
    val[0] = 0;
    if (kn->p) sf_knob_text(kn->kind, *kn->p, val);
    if (pg == PG_CODE) {
        char t[12];
        if (k == 0u) { sf_utoa(val, g_edit_place + 1u); sf_cat(val, "/7", 12); }
        else if (k == 1u) { sf_code_text(g_edit, t); val[0] = t[g_edit_place < 3u ? g_edit_place : g_edit_place + 1u]; val[1] = 0; }
        else if (k == 2u) { lbl = "PLAY"; sf_cat(val, "GROW", 12); }
    } else if (pg == PG_GALLERY) {
        if (k == 1u) { lbl = "PLAY"; sf_cat(val, "GROW", 12); }
        else if (k == 2u) { lbl = "REC"; sf_cat(val, "KEEP", 12); }
        else if (k == 3u) {
            lbl = "EMPTY";
            if (!g_empty_n) sf_cat(val, "TURN", 12);
            else { sf_utoa(val, g_empty_n); sf_cat(val, "/4", 12); }
        }
    }
    return lbl;
}

static void sf_draw_bottom(void)
{
    const char *lbl[4];
    char val[4][12];
    uint32_t k;
    for (k = 0; k < 4u; k++) lbl[k] = sf_knob_disp(g_page, k, val[k]);
    sf_draw_knobs(lbl, val, (int32_t)(g_touched < 4u ? g_touched : 255u));
}

/* a sentence for the screen reader and the browser's live caption */
static void sf_describe(char *s, uint32_t cap)
{
    const sf_score_t *sc = &sf_scores[sf_seq_cur];
    s[0] = 0;
    sf_cat(s, SF_FORMS[sc->form].name, cap);
    if (sf_seq_playing) {
        uint32_t sec = sf_seq_step / ((uint32_t)sc->bars * 16u);
        char n[4];
        if (sec > 5u) sec = 5u;
        sf_cat(s, ", arm ", cap);
        sf_utoa(n, sec + 1u);
        sf_cat(s, n, cap);
        sf_cat(s, " of 6, ", cap);
        sf_cat(s, SF_SEC_NAMES[sec], cap);
    } else {
        sf_cat(s, ", stopped", cap);
    }
    sf_cat(s, ", ", cap);
    sf_cat(s, SF_HABITS[gp->hb_lead % HB_COUNT].name, cap);
    sf_cat(s, ", ", cap);
    sf_cat(s, SF_NOTE_NAMES[sc->key % 12u], cap);
    sf_cat(s, " ", cap);
    sf_cat(s, SF_MODE_NAMES[sc->mode % MD_COUNT], cap);
}

/* ------------------------------------------------------------------------------------------------ MIDI */

static void sf_midi_in(void)
{
    uint8_t st, d1, d2;
    while (midi_get(&st, &d1, &d2)) {
        uint32_t ty = st & 0xF0u;
        if (st >= 0xF8u) continue;
        if (g.midi_ch && (st & 15u) != (uint32_t)g.midi_ch - 1u) continue;
        if (ty == 0x90u && d2) sf_live_note(1, d1, d2);
        else if (ty == 0x80u || ty == 0x90u) sf_live_note(0, d1, 0);
        else if (ty == 0xB0u) {
            if (d1 == 1u) { gp->humid = d2; g_dirty |= D_KNOBS; }
            else if (d1 == 74u) { gp->temp = d2; g_dirty |= D_KNOBS; }
            else if (d1 == 71u) { gp->snow = d2; g_dirty |= D_KNOBS; }
            else if (d1 == 66u) ((sf_params_t *)&sf_p)->freeze = d2 >= 64u;
            else if (d1 == 123u) sf_release_layer(LY_LIVE);
        }
    }
}
static void app_idle(void)
{
    if (g_idle_ok) sf_midi_in();
}

/* ------------------------------------------------------------------------------------------------ the loop */

static uint8_t g_held[27];
static uint32_t g_prev_keys, g_sel_used, g_oct_up_ms;
static uint8_t g_oct_up_held, g_oct_up_fired;

static void sf_app_init(void)
{
    uint32_t i;
    sf_grow_init();
    sf_ui_layout();
    sf_fx_init();
    for (i = 0; i < SF_NV; i++) sf_v[i].stage = ST_OFF;
    if (settings_load(&g, sizeof g) != 0 || g.version != SF_STORE_VERSION || g.form >= FM_COUNT)
        sf_defaults();
    if (g.oct < -2 || g.oct > 2) g.oct = 0;
    g.scale &= 3u; g.start_quiet &= 1u;
    sf_apply_params();
#if !defined(DINGHY_WASM) && !defined(DINGHY_HOST)
    g_rng ^= fm1_ticks();
#endif
#if BOARD_SMK37
    smk_pad_events = 1;
#endif
#if !defined(DINGHY_WASM)
    {   /* the splash: a crystal nucleates (any key or button skips it) */
        uint32_t f;
        for (f = 0; f < 16u; f++) {
            uint32_t t0 = fm1_ms;
            sf_draw_splash_frame(f);
            while (fm1_ms - t0 < 70u) {
                platform_poll();
                if (fm1_in.notes || fm1_in.buttons) break;
            }
            if (fm1_in.notes || fm1_in.buttons) break;
        }
        if (f == 16u) {                          /* then it rests, so the version can be read */
            uint32_t t0 = fm1_ms;
            while (fm1_ms - t0 < 1600u) {
                platform_poll();
                if (fm1_in.notes || fm1_in.buttons) break;
            }
        }
    }
#endif
    lcd_fill(0, 0, 240, 240, C_BG);
    /* every start, a surprise flake (not played); the ones worth keeping are in the gallery */
    g_rng ^= SF_CODE_LO(g.code) * 2654435761u + SF_CODE_LO(g.gallery[0]) + (uint32_t)(g.code >> 32);
#if !defined(DINGHY_WASM) && !defined(DINGHY_HOST)
    {   /* the FM-1 boots the same way every time (same clock, same saved settings), so the dice need a memory:
         * the last start's, kept in a blob of their own, so every start goes on to a new flake */
        uint32_t last = 0;
        if (blob_load(SF_DICE_BLOB, &last, sizeof last) == 0) g_rng ^= last * 0x9E3779B9u + 0x7F4A7C15u;
        g_rng ^= fm1_ticks() + fm1_ms * 2654435761u;
    }
#endif
    if (!g_rng) g_rng = 0x2545F491u;
#if !defined(DINGHY_WASM) && !defined(DINGHY_HOST)
    sf_new_flake(g.start_quiet ? 0u : 1u);           /* START on GLOBAL: play it as soon as it has grown */
#else
    sf_new_flake(0);                                 /* (the studio plays it from its Start button) */
#endif
#if !defined(DINGHY_WASM) && !defined(DINGHY_HOST)
    {   uint32_t next = sf_rand_m(); blob_save(SF_DICE_BLOB, &next, sizeof next); }   /* (one small write a start) */
#endif
    g_dirty = D_ALL;
}

static void sf_turn_knob(uint32_t k, int32_t d)
{
    const sf_knob_t *kn = &SF_KNOBS[g_page][k];
    int32_t v, mx;
    if (!kn->p) return;
    mx = (int32_t)sf_kind_max(kn->kind);
    v = (int32_t)*kn->p;
    if (kn->kind == K_BPM && v < 40) v = 39;
    v += d * (mx == 127 ? 3 : 1);
    if (kn->kind == K_BPM) { if (v < 40) v = 0; else if (v > 160) v = 160; }
    else v = sf_clamp(v, 0, mx);
    if ((uint8_t)v == *kn->p) return;
    *kn->p = (uint8_t)v;
    g_touched = (uint8_t)k;
    g_dirty |= D_KNOBS;
    g_flash_dirty_ms = fm1_ms;
    if (g_page == PG_HABIT && k < 2u) g_dirty |= D_MAIN;
    if (g_page == PG_GALLERY) g_dirty |= D_MAIN;
    if (kn->kind == K_FORM || kn->kind == K_KEY || kn->kind == K_SCALE) {   /* the same flake, recomposed */
        sf_code_t code = g.code;
        uint32_t key = g.key_over ? (uint32_t)g.key_over - 1u : SF_CODE_KEY(code);
        code = sf_code_make(g.form, g.scale, key, SF_CODE_TEMP(code), SF_CODE_HUMID(code), SF_CODE_SEED(code));
        if (!g_growing) sf_recompose(code, sf_seq_playing);
    }
#ifdef FM1_LIVE_SUPPORT
    {
        char val[12];
        sf_knob_text(kn->kind, *kn->p, val);
        fm1_live_sr_knob(kn->lbl, val, fm1_ms);
    }
#endif
}

static void sf_perf_key(uint32_t k, uint32_t down)
{
    sf_params_t *p = (sf_params_t *)&sf_p;
    switch (k) {
    case 0: if (down) { p->freeze ^= 1u; sf_toast(p->freeze ? "PERMAFROST: FROZEN" : "PERMAFROST: THAWED"); } break;
    case 1: p->thaw = (uint8_t)down; if (down) sf_toast("THAW"); break;
    case 2: sf_flurry_hold = (uint8_t)down; if (down) sf_toast("ICEFALL"); break;
    case 3: if (down) { sf_aval_req = 1; sf_toast("AVALANCHE!"); } break;
    case 4: p->gust = (uint8_t)down; if (down) sf_toast("WHITEOUT GUST"); break;
    case 5: p->hush = (uint8_t)down; if (down) sf_toast("HUSH: DRUMS OUT"); break;
    default: break;
    }
}

static void sf_app_step(void)
{
    uint32_t keys, down, up, b, rel, k, now = fm1_ms;
    uint32_t out_ch = g.midi_ch ? (uint32_t)g.midi_ch - 1u : 0u;
    uint32_t base = (uint32_t)(53 + 12 * (int32_t)g.oct);
    uint32_t sel = 0;
    int32_t e;

#if !defined(DINGHY_WASM) && !defined(DINGHY_HOST)
    {   /* 0) the battery, once a second: its divider (ADC ch3) slowly averaged, against the stock firmware's
         * thresholds (0-3 bars, as other FM-1 firmwares use them; a level moves 4 past its threshold). There is
         * no charging line, so a USB host counts as power. */
        static uint32_t last_ms;
        static int32_t avg;                      /* x 16 */
        if (now - last_ms >= 1000u || !last_ms) {
            static const int16_t AT[3] = {531, 561, 591};
            int32_t a = fm1_adc_read(FM1_ADC_BATT), lvl, r;
            int8_t was = sf_batt;
            last_ms = now | 1u;
            if (a > 0) avg = avg ? avg + (a * 16 - avg) / 32 : a * 16;
            r = avg / 16;
            if (usb.config && !usb.suspended) lvl = 4;
            else if (!avg) lvl = -1;
            else {
                lvl = sf_batt >= 0 && sf_batt <= 3 ? sf_batt : (r >= AT[2] ? 3 : r >= AT[1] ? 2 : r >= AT[0] ? 1 : 0);
                while (lvl < 3 && r >= AT[lvl] + 4) lvl++;
                while (lvl > 0 && r < AT[lvl - 1] - 4) lvl--;
            }
            sf_batt = (int8_t)lvl;
            if (sf_batt != was) g_dirty |= D_BAR;
        }
    }
#endif

    /* 1) the keys: notes, or with SEL held the six moves and the key */
    keys = fm1_in.notes;
#ifdef FM1_LIVE_SUPPORT
    keys |= g_live.rem_keys;
    sel = ((fm1_in.buttons | g_live.rem_btns) >> BTN_SEL) & 1u;
#else
    sel = (fm1_in.buttons >> BTN_SEL) & 1u;
#endif
    down = (keys & ~g_prev_keys) | fm1_input_note_edges();
    up = (g_prev_keys & ~keys) | (down & ~keys);
    g_prev_keys = keys;
    for (k = 0; k < 27u; k++) {
#if BOARD_SMK37
        uint32_t vel = fm1_in.key_vel[SMK_KEY_F3 + k];
#else
        uint32_t vel = 100u;
#endif
        if (down >> k & 1u) {
            if (sel) {
                g_sel_used = 1;
                if (k < 6u) sf_perf_key(k, 1);
                else if (k >= 7u && k < 19u) {
                    g.key_over = (uint8_t)((53u + k) % 12u + 1u);
                    if (!g_growing)
                        sf_recompose(SF_CODE_WITH(g.code, g.form, g.key_over - 1u, SF_CODE_SEED(g.code)), sf_seq_playing);
                    sf_toast("KEY CHANGED");
                }
                g_held[k] = 0;
            } else if (g_page == PG_CODE) {   /* the CODE page: a key types the key place */
                g_edit = sf_code_set_digit(g_edit, 1u, (base + k) % 12u);
                g_edit_place = 1;
                sf_code_edit(0, 0);
                g_held[k] = 0;
            } else {
                g_held[k] = (uint8_t)(base + k);
                sf_live_note(1, g_held[k], vel);
                midi_send(0x90u | out_ch, g_held[k], vel);
            }
        }
        if (up >> k & 1u) {
            if (k < 6u) sf_perf_key(k, 0);
            if (g_held[k]) {
                sf_live_note(0, g_held[k], 0);
                midi_send(0x80u | out_ch, g_held[k], 0);
                g_held[k] = 0;
            }
        }
    }

    /* 2) the buttons */
    b = fm1_input_edges(&rel);
#ifdef FM1_LIVE_SUPPORT
    {
        uint16_t rr = 0;
        b |= fm1_live_take_btn_edges(&rr);
        rel |= rr;
    }
#endif
    if (b & (1u << BTN_SEL)) g_sel_used = 0;
    if ((rel & (1u << BTN_SEL)) && !g_sel_used && g_toast_ms && now - g_sel_tap_ms < 2500u) {
        /* tapped again while the note shows: the sound's load (CPU now / its peak, the voices allowed, dropouts) */
        char s[40] = "CPU ", n[8];
        sf_utoa(n, sf_cpu_now); sf_cat(s, n, sizeof s); sf_cat(s, "% PK ", sizeof s);
        sf_utoa(n, sf_cpu_peak); sf_cat(s, n, sizeof s); sf_cat(s, "% V", sizeof s);
        sf_utoa(n, sf_nv_cap); sf_cat(s, n, sizeof s);
        if (sf_cpu_over) { sf_cat(s, " X", sizeof s); sf_utoa(n, sf_cpu_over > 999u ? 999u : sf_cpu_over); sf_cat(s, n, sizeof s); }
        sf_cpu_peak = 0;
        g_sel_tap_ms = 0;
        sf_toast(s);
    } else if ((rel & (1u << BTN_SEL)) && !g_sel_used) {   /* SEL tapped: a lab note about the flake */
        char s[40] = "";
        char n[8];
        g_sel_tap_ms = now | 1u;
        sf_cat(s, SF_NAKAYA_NAMES[sf_nakaya(SF_CODE_TEMP(g.code), SF_CODE_HUMID(g.code))], sizeof s);
        sf_cat(s, " -", sizeof s);
        sf_utoa(n, SF_CODE_TEMP(g.code) * 30u / 31u);
        sf_cat(s, n, sizeof s);
        sf_cat(s, "C ", sizeof s);
        sf_utoa(n, sf_flake.density);
        sf_cat(s, n, sizeof s);
        sf_cat(s, "% ICE", sizeof s);
        sf_toast(s);
    }
    if (b & (1u << BTN_OCT_DOWN)) { if (g.oct > -2) g.oct--; sf_toast(g.oct < 0 ? "OCTAVE DOWN" : "OCTAVE"); }
    if (b & (1u << BTN_OCT_UP)) { g_oct_up_ms = now; g_oct_up_held = 1; g_oct_up_fired = 0; }
    if (g_oct_up_held && ((fm1_in.buttons >> BTN_OCT_UP) & 1u) && !g_oct_up_fired && now - g_oct_up_ms >= 450u) {
        g_oct_up_fired = 1;
        sf_new_flake(1);
        sf_toast("A NEW FLAKE GROWS");
    }
    if (rel & (1u << BTN_OCT_UP)) {
        if (!g_oct_up_fired && g.oct < 2) { g.oct++; sf_toast(g.oct > 0 ? "OCTAVE UP" : "OCTAVE"); }
        g_oct_up_held = 0;
    }
    {
        uint32_t pg = g_page;
        if (b & (1u << BTN_HOME)) pg = g_page == PG_HOME ? PG_HABIT : PG_HOME;
        if (b & (1u << BTN_FX)) pg = g_page == PG_W1 ? PG_W2 : PG_W1;
        if (b & (1u << BTN_EDIT)) pg = PG_VOICE;
        if (b & (1u << BTN_ENV)) pg = PG_ENV;
        if (b & (1u << BTN_LFO)) pg = PG_SHIM;
        if (b & (1u << BTN_SEQ)) pg = g_page == PG_SONG ? PG_MIX : g_page == PG_MIX ? PG_DRUMS : g_page == PG_DRUMS ? PG_GALLERY : g_page == PG_GALLERY ? PG_CODE : PG_SONG;
        if (b & (1u << BTN_ARP)) pg = PG_ARP;
        if (b & (1u << BTN_GLO)) pg = PG_GLOBAL;
        if (pg != g_page) {
            uint32_t was_main = g_page == PG_HABIT || g_page == PG_GALLERY || g_page == PG_CODE;
            uint32_t is_main = pg == PG_HABIT || pg == PG_GALLERY || pg == PG_CODE;
            if (pg == PG_CODE) {                 /* it starts from the flake you have: change only what differs */
                g_edit = g_growing ? g_grow_code : g.code;
                if (!g_edit) g_edit = sf_code_make(0, 0, 0, 16, 16, 0);
                g_edit_place = 0;
            }
            g_page = (uint8_t)pg;
            g_touched = 255;
            g_dirty |= D_BAR | D_KNOBS | ((was_main || is_main) ? D_MAIN : 0u);
#ifdef FM1_LIVE_SUPPORT
            fm1_live_sr_say(1u, SF_PAGE_NAMES[g_page]);
#endif
        }
    }
    if (b & (1u << BTN_PLAY)) {
        if (g_page == PG_CODE) {
            char s[32] = "GROWING ", t[12];
            sf_grow_code(g_edit, 1);
            sf_code_text(g_edit, t);
            sf_cat(s, t, sizeof s);
            g_page = PG_HOME;                    /* to watch it grow */
            g_touched = 255;
            sf_toast(s);
        } else if (g_page == PG_GALLERY && g.gallery[g.gal_sel]) {
            sf_grow_code(g.gallery[g.gal_sel], 1);
            sf_toast("GROWING FROM THE GALLERY");
        } else if (sf_seq_playing) {
            sf_seq_req = 2;
        } else if (!g_growing && !sf_seq_req) {
            sf_seq_req = 3;
        }
        g_dirty |= D_ALL;
    }
    if (b & (1u << BTN_REC)) {
        uint32_t slot = g.gal_sel;
        if (g_page != PG_GALLERY) {
            for (slot = 0; slot < SF_NGAL && g.gallery[slot]; slot++) {}
            if (slot == SF_NGAL) slot = g.gal_sel;
        }
        if (g.code) {
            char s[32] = "KEPT AS FLAKE ";
            char n[4];
            g.gallery[slot] = g.code;
            g.gal_sel = (uint8_t)slot;
            sf_utoa(n, slot + 1u);
            sf_cat(s, n, sizeof s);
            sf_toast(s);
            g_flash_dirty_ms = now;
            if (g_page == PG_GALLERY) g_dirty |= D_MAIN;
        }
    }
    if (b & (1u << BTN_SAVE)) {
        if (sf_seq_playing) { g_save_pending = 1; sf_toast("WILL SAVE ON STOP"); }
        else sf_save_flash();
    }

    /* 3) the encoders */
    if ((e = fm1_enc_take(ENC_PRESETS)
#ifdef FM1_LIVE_SUPPORT
                + fm1_live_take_enc(6u)
#endif
         ) != 0) {
        sf_load_preset((uint32_t)((int32_t)g.preset + e + (int32_t)SF_NPRESETS * 4) % SF_NPRESETS);
        sf_toast(gp->name);
    }
    if ((e = fm1_enc_take(ENC_SELECT)
#ifdef FM1_LIVE_SUPPORT
                + fm1_live_take_enc(0u)
#endif
         ) != 0 && g_page == PG_CODE) {
        sf_code_edit(e, 0);
    } else if (e != 0 && g_page == PG_GALLERY) {    /* SELECT picks the slot, as it picks the place on CODE */
        g_empty_n = 0;
        sf_turn_knob(0u, e);
        g_dirty |= D_KNOBS;
    } else if (e != 0) {
        g.form = (uint8_t)((uint32_t)((int32_t)g.form + e + FM_COUNT * 4) % FM_COUNT);
        if (!g_growing)
            sf_recompose(SF_CODE_WITH(g.code, g.form, SF_CODE_KEY(g.code), SF_CODE_SEED(g.code)), sf_seq_playing);
        sf_toast(SF_FORMS[g.form].name);
    }
    if ((e = fm1_enc_take(ENC_ALGORITHM)
#ifdef FM1_LIVE_SUPPORT
                + fm1_live_take_enc(1u)
#endif
         ) != 0 && g_page == PG_CODE) {
        sf_code_edit(0, e);
    } else if (e != 0) {
        gp->hb_lead = (uint8_t)((uint32_t)((int32_t)gp->hb_lead + e + HB_COUNT * 4) % HB_COUNT);
        sf_toast(SF_HABITS[gp->hb_lead].name);
        g_dirty |= D_KNOBS;
    }
    for (k = 0; k < 4u; k++)
        if ((e = fm1_enc_take(ENC_KNOB1 + k)
#ifdef FM1_LIVE_SUPPORT
                    + fm1_live_take_enc((uint8_t)(2u + k))
#endif
             ) != 0) {
            if (g_page == PG_CODE) { if (k < 2u) sf_code_edit(k == 0u ? e : 0, k == 1u ? e : 0); }
            else if (g_page == PG_GALLERY && k == 3u) {   /* EMPTY: four clicks clockwise, on purpose */
                g_empty_n = e < 0 ? 0u : (uint8_t)(g_empty_n + (uint32_t)e);
                g_empty_ms = now;
                g_touched = 3;
                if (g_empty_n >= 4u) {
                    char t[32] = "FLAKE ", n[4];
                    g_empty_n = 0;
                    sf_utoa(n, g.gal_sel + 1u);
                    sf_cat(t, n, sizeof t);
                    if (g.gallery[g.gal_sel]) {
                        g.gallery[g.gal_sel] = 0;
                        sf_cat(t, " EMPTIED", sizeof t);
                        g_flash_dirty_ms = now;
                        g_dirty |= D_MAIN;
                    } else sf_cat(t, " IS EMPTY", sizeof t);
                    sf_toast(t);
                }
                g_dirty |= D_KNOBS;
            } else {
                if (g_page == PG_GALLERY && g_empty_n) { g_empty_n = 0; g_dirty |= D_KNOBS; }   /* (another slot: start again) */
                sf_turn_knob(k, e);
            }
        }

    if (g_empty_n && (now - g_empty_ms > 2000u || g_page != PG_GALLERY)) { g_empty_n = 0; g_dirty |= D_KNOBS; }   /* a pause: no */

    sf_midi_in();
    sf_apply_params();

    /* 4) growing, composing, the song's end */
    if (g_growing) {
        uint32_t done = (uint32_t)sf_grow_steps(g.motion ? 6u : 60u);
        if (done) {
            if (!sf_seq_req) {
                g_growing = 0;
                sf_compose(&sf_scores[sf_seq_cur ^ 1u], g_grow_code, &sf_flake);
                g.code = g_grow_code;
                g.form = (uint8_t)SF_CODE_FORM(g.code);
                g.scale = (uint8_t)SF_CODE_SCALE(g.code);
                sf_seq_req = g_grow_play ? 1u : 4u;
                g_dirty |= D_ALL;
            }
        } else if (g.motion && ++g_grow_draw >= 4u) {
            g_grow_draw = 0;
            g_dirty |= D_MAIN;
        }
    }
    if (sf_seq_ended) {
        sf_seq_ended = 0;
        if (g.evolve) {                         /* a sibling: the same weather, the next seed */
            sf_code_t c = g.code;
            sf_grow_code(SF_CODE_WITH(c, SF_CODE_FORM(c), SF_CODE_KEY(c), SF_CODE_SEED(c) + 1u), 1);
        }
        g_dirty |= D_ALL;
    }
    if (g_save_pending && !sf_seq_playing) sf_save_flash();

    /* 5) the screen: only what changed */
    if (sf_seq_playing && !g_was_playing) {     /* every start of a song: its form for a few seconds, then the arm */
        sf_toast(SF_FORMS[sf_scores[sf_seq_cur].form % FM_COUNT].name);
        g_toast_len = 2600u;
    }
    g_was_playing = sf_seq_playing;
    if (g_toast_ms && now - g_toast_ms > g_toast_len) { g_toast_ms = 0; g_dirty |= D_BAR; }
    if (sf_seq_playing && !g_growing && g_page != PG_HABIT && g_page != PG_GALLERY && g_page != PG_CODE) {
        const sf_score_t *sc = &sf_scores[sf_seq_cur];
        uint32_t st = sf_seq_step, spsec = (uint32_t)sc->bars * 16u, sec = st / spsec;
        int32_t rad = g.motion ? (int32_t)(((st % spsec) * (sf_flake.maxd + 1u)) / spsec) : SF_GR;
        if ((int32_t)sec != g_drawn_arm) g_dirty |= D_MAIN | D_BAR;
        else if (rad != g_drawn_rad) g_dirty |= D_MAIN;
    } else if (g_drawn_arm >= 0 && !sf_seq_playing && !g_growing && g_page != PG_HABIT && g_page != PG_GALLERY && g_page != PG_CODE) {
        g_dirty |= D_MAIN | D_BAR;
    }
    g_idle_ok = 1;
    if (g_dirty & D_BAR) { g_dirty &= (uint8_t)~D_BAR; sf_draw_top(); }
    if (g_dirty & D_KNOBS) { g_dirty &= (uint8_t)~D_KNOBS; sf_draw_bottom(); }
    if (g_dirty & D_MAIN) { g_dirty &= (uint8_t)~D_MAIN; sf_draw_main(); }
    g_idle_ok = 0;

    /* 6) the lights: what you play lit, the song's notes dim, the page's button, PLAY on the beat */
    {
        uint32_t lit = 0, glow = 0, i;
        for (i = 0; i < SF_NV; i++) {
            const sf_voice_t *v = &sf_v[i];
            if (v->stage == ST_OFF || v->stage == ST_REL || v->note < base || v->note >= base + 27u) continue;
            if (v->layer == LY_LIVE) lit |= 1u << (v->note - base);
            else if (v->layer == LY_LEAD) glow |= 1u << (v->note - base);
        }
        for (k = 0; k < 27u; k++) {
            fm1_led_key(KEY_LED(k), lit >> k & 1u);
            fm1_led_key_glow(KEY_LED(k), glow >> k & 1u);
        }
        {
            uint32_t beat = sf_seq_step / 4u, on_beat = sf_seq_playing && (sf_seq_step & 3u) < 2u;
            (void)beat;
            fm1_led_key(BTN_PLAY, on_beat);
            fm1_led_key_glow(BTN_PLAY, sf_seq_playing);
        }
        fm1_led_key(BTN_HOME, g_page == PG_HOME || g_page == PG_HABIT);
        fm1_led_key(BTN_FX, g_page == PG_W1 || g_page == PG_W2);
        fm1_led_key(BTN_EDIT, g_page == PG_VOICE);
        fm1_led_key(BTN_ENV, g_page == PG_ENV);
        fm1_led_key(BTN_LFO, g_page == PG_SHIM);
        fm1_led_key(BTN_SEQ, g_page == PG_SONG || g_page == PG_MIX || g_page == PG_DRUMS || g_page == PG_GALLERY || g_page == PG_CODE);
        fm1_led_key(BTN_ARP, g_page == PG_ARP || g.arp_on);
        fm1_led_key(BTN_GLO, g_page == PG_GLOBAL);
        fm1_led_key(BTN_REC, g_page == PG_GALLERY);
        fm1_led_key(BTN_SEL, sf_p.freeze);
        fm1_led_key(BTN_OCT_DOWN, g.oct < 0);
        fm1_led_key(BTN_OCT_UP, g.oct > 0);
        fm1_led_key(BTN_SAVE, g_save_pending);
#if !BOARD_SMK37 && defined(FM1_LIVE_SUPPORT)
        {
            uint8_t want_full = 0, want_where = 0;
            uint16_t bl = 0, bg = 0;
            if (g_page == PG_HOME || g_page == PG_HABIT) bl |= 1u << BTN_HOME;
            if (sf_seq_playing) bg |= 1u << BTN_PLAY;
            fm1_live_tick(now, (uint16_t)fm1_in.buttons, fm1_in.notes, g.oct, g_master_7bit, lit, glow, bl, bg,
                          &want_full, &want_where);
            if (want_full) g_dirty = D_ALL;
            if (want_where) {
                char s[120];
                sf_describe(s, sizeof s);
                fm1_live_sr_say(1u, s);
            }
        }
#endif
        (void)i;
    }
    if (g_flash_dirty_ms && now - g_flash_dirty_ms > 100u) g_flash_dirty_ms = 0;
}

/* ------------------------------------------------------------------------------------------------ audio */

static void sf_perf_block(void)
{
    /* THAW: the whole instrument droops and darkens, then refreezes quickly */
    int32_t target = sf_p.thaw ? 55050 : 65536;
    int32_t b = (int32_t)sf_bend_q16;
    b += (target - b) / (sf_p.thaw ? 1400 : 90);
    if (b > 65500 && !sf_p.thaw) b = 65536;
    sf_bend_q16 = (uint32_t)b;
    if (!sf_aval_step) {
        int32_t lt = sf_p.thaw ? 5200 : 32767;
        sf_master_lpf += (lt - sf_master_lpf) / (sf_p.thaw ? 600 : 40);
        if (sf_master_lpf > 32000) sf_master_lpf = 32767;
    }
}

static void app_audio(int32_t *out, uint32_t n)
{
    uint32_t b, i, v;
    static uint32_t vib_inc;
#if !defined(DINGHY_WASM) && !defined(DINGHY_HOST)
    uint32_t t0 = fm1_ticks();
#endif
    vib_inc = (uint32_t)(sf_p.vib_rate + 24u) * 48700u;   /* ~0.75 .. 4.7 Hz (a step per 16-frame block) */
    for (b = 0; b + SF_BLK <= n; b += SF_BLK) {
        for (i = 0; i < SF_BLK; i++) { sf_bus_dry[0][i] = 0; sf_bus_dry[1][i] = 0; sf_bus_send[i] = 0; }
        sf_live_block();
        sf_seq_block();
        sf_perf_block();
        for (v = 0; v < SF_NV; v++)
            if (sf_v[v].stage != ST_OFF) sf_voice_render(&sf_v[v], vib_inc);
        sf_drums_render();
        sf_fx_render(out + 2u * b);
        sf_master_render(out + 2u * b);
    }
#if !defined(DINGHY_WASM) && !defined(DINGHY_HOST)
    {   /* a block late is a dropout, and dropouts every block are a buzz: keep well inside the time. Over 3/4 of it,
         * one voice fewer may sound (never under 8); under half for a second, one more again */
        static uint32_t calm;
        uint32_t budget = n * (FM1_TICKS_PER_US * 1000000u / 44100u), pct = (fm1_ticks() - t0) * 100u / (budget ? budget : 1u);
        sf_cpu_now = pct;
        if (pct > sf_cpu_peak) sf_cpu_peak = pct;
        if (pct >= 100u) sf_cpu_over++;
        if (pct > 75u) { calm = 0; if (sf_nv_cap > 8u) sf_nv_cap--; }
        else if (pct < 50u) { if (++calm >= 172u && sf_nv_cap < SF_NV) { sf_nv_cap++; calm = 0; } }
        else calm = 0;
    }
#endif
}

static void app_main(void)
{
    sf_app_init();
    for (;;) {
        platform_poll();
        sf_app_step();
    }
}

/* ------------------------------------------------------------------------------------------------ the browser */
#ifdef DINGHY_WASM
WASM_EXPORT uint32_t wasm_get(uint32_t id)
{
    const sf_score_t *sc = &sf_scores[sf_seq_cur];
    switch (id) {
    case 0: return sf_seq_playing;
    case 1: return sf_seq_step;
    case 2: return sc->nsteps;
    case 3: return sc->bars;
    case 4: return sf_bpm_over ? sf_bpm_over : sc->bpm;
    case 5: return g.code != 0;                  /* (the code itself: wasm_code) */
    case 6: return g_growing;
    case 7: return sf_flake.step;
    case 8: return sf_flake.maxd;
    case 9: return g_page;
    case 10: return g.form;
    case 11: return g.preset;
    case 12: return sc->key;
    case 13: return sc->mode;
    case 14: return sf_flake.density;
    case 15: return sf_flake.plate;
    case 16: return sf_wn;
    case 17: return SF_GR;
    case 18: return sf_peak_meter;
    case 19: { uint32_t p = sf_peak_meter; sf_peak_meter = 0; return p; }
    case 20: return sf_p.freeze;
    case 21: return (uint32_t)(int32_t)g.oct;
    case 22: return g.evolve;
    case 23: return g.motion;
    case 24: return sf_nakaya(SF_CODE_TEMP(g.code), SF_CODE_HUMID(g.code));
    case 25: return sf_aval_step;
    case 26: return SF_NGAL;
    case 27: return sc->form;
    case 28: return g.arp_on;
    case 29: return g.start_quiet;
    default:
        if (id >= 100u && id < 100u + SF_NGAL) return g.gallery[id - 100u] != 0;   /* (the codes: wasm_code) */
        return 0;
    }
}
/* a field of the patch / settings by page and knob */
WASM_EXPORT uint32_t wasm_knob_get(uint32_t page, uint32_t k)
{
    const sf_knob_t *kn = &SF_KNOBS[page % PG_COUNT][k & 3u];
    return kn->p ? *kn->p : 0u;
}
WASM_EXPORT void wasm_knob_set(uint32_t page, uint32_t k, uint32_t v)
{
    const sf_knob_t *kn = &SF_KNOBS[page % PG_COUNT][k & 3u];
    int32_t now;
    if (!kn->p) return;
    now = (int32_t)*kn->p;
    if (kn->kind == K_BPM && now < 40) now = 39;
    if ((int32_t)v == now) return;
    {   /* through the same path as a knob turn (recompose, the screen) */
        uint32_t pg = g_page;
        g_page = (uint8_t)(page % PG_COUNT);
        if (kn->kind == K_BPM) { *kn->p = (uint8_t)(v < 40u ? 0u : v > 160u ? 160u : v); g_dirty |= D_KNOBS; }
        else if (kn->kind == K_FORM || kn->kind == K_SCALE || kn->kind == K_KEY) { *kn->p = (uint8_t)(v + 1u); sf_turn_knob(k & 3u, -1); }
        else { *kn->p = (uint8_t)(v > sf_kind_max(kn->kind) ? sf_kind_max(kn->kind) : v); g_dirty |= D_KNOBS | D_MAIN; }
        g_page = (uint8_t)pg;
    }
}
WASM_EXPORT const char *wasm_knob_label(uint32_t page, uint32_t k) { char v[12]; return sf_knob_disp(page, k, v); }
WASM_EXPORT uint32_t wasm_knob_kind(uint32_t page, uint32_t k) { return SF_KNOBS[page % PG_COUNT][k & 3u].kind; }
WASM_EXPORT uint32_t wasm_knob_max(uint32_t page, uint32_t k) { return sf_kind_max(SF_KNOBS[page % PG_COUNT][k & 3u].kind); }
static char g_wtxt[160];
WASM_EXPORT const char *wasm_knob_text(uint32_t page, uint32_t k)
{
    char v[12];
    g_wtxt[0] = 0;
    sf_knob_disp(page, k, v);
    sf_cat(g_wtxt, v, sizeof g_wtxt);
    return g_wtxt;
}
WASM_EXPORT const char *wasm_text(uint32_t id, uint32_t arg)
{
    g_wtxt[0] = 0;
    switch (id) {
    case 0: sf_code_text(g.code, g_wtxt); break;   /* (any code: wasm_code_text) */
    case 1: sf_cat(g_wtxt, SF_FORMS[arg % FM_COUNT].name, sizeof g_wtxt); break;
    case 2: sf_cat(g_wtxt, SF_SEC_NAMES[arg % 6u], sizeof g_wtxt); break;
    case 3: sf_cat(g_wtxt, SF_HABITS[arg % HB_COUNT].name, sizeof g_wtxt); break;
    case 4: sf_cat(g_wtxt, SF_NAKAYA_NAMES[arg % NK_COUNT], sizeof g_wtxt); break;
    case 5: sf_cat(g_wtxt, SF_NOTE_NAMES[arg % 12u], sizeof g_wtxt); break;
    case 6: sf_cat(g_wtxt, SF_MODE_NAMES[arg % MD_COUNT], sizeof g_wtxt); break;
    case 7: sf_cat(g_wtxt, SF_KITS[arg % KIT_COUNT].name, sizeof g_wtxt); break;
    case 8: sf_cat(g_wtxt, SF_PRESETS[arg % SF_NPRESETS].name, sizeof g_wtxt); break;
    case 9: sf_cat(g_wtxt, SF_PAGE_NAMES[arg % PG_COUNT], sizeof g_wtxt); break;
    case 10: sf_describe(g_wtxt, sizeof g_wtxt); break;
    case 11: sf_cat(g_wtxt, g_toast_ms ? g_toast : "", sizeof g_wtxt); break;
    default: break;
    }
    return g_wtxt;
}
/* codes cross to JavaScript as doubles (34 bits: exact in a double, and a plain number there) */
WASM_EXPORT double wasm_parse_code(const char *s)
{
    sf_code_t c = 0;
    return sf_code_parse(s, &c) == 0 ? (double)c : 0.0;
}
WASM_EXPORT double wasm_code(uint32_t which) { return (double)(which ? g.gallery[(which - 1u) % SF_NGAL] : g.code); }   /* 0 now, 1.. gallery */
WASM_EXPORT const char *wasm_code_text(double c) { g_wtxt[0] = 0; if (c > 0) sf_code_text((sf_code_t)c, g_wtxt); return g_wtxt; }
static char g_wbuf[32];
WASM_EXPORT char *wasm_buf(void) { return g_wbuf; }
WASM_EXPORT void wasm_load_code(double cd, uint32_t play)
{
    sf_code_t code = cd > 0 ? (sf_code_t)cd : 0u;
    if (!code) return;
    g.form = (uint8_t)SF_CODE_FORM(code);
    g.scale = (uint8_t)SF_CODE_SCALE(code);
    gp->temp = (uint8_t)(SF_CODE_TEMP(code) * 4u + 2u);
    gp->humid = (uint8_t)(SF_CODE_HUMID(code) * 4u + 2u);
    sf_grow_code(code, play);
}
WASM_EXPORT void wasm_new_flake(uint32_t seed, uint32_t play)
{
    g_rng ^= seed * 2654435761u;
    if (!g_rng) g_rng = 1u;
    sf_new_flake(play);
}
WASM_EXPORT void wasm_play(uint32_t on)
{
    if (on && !sf_seq_playing && !g_growing && !sf_seq_req) sf_seq_req = 3;
    if (!on && sf_seq_playing) sf_seq_req = 2;
    g_dirty |= D_ALL;
}
WASM_EXPORT void wasm_perf(uint32_t move, uint32_t down) { sf_perf_key(move, down); }
WASM_EXPORT void wasm_select_preset(uint32_t i) { sf_load_preset(i); sf_toast(gp->name); }
WASM_EXPORT void wasm_set_page(uint32_t p) { g_page = (uint8_t)(p % PG_COUNT); g_dirty = D_ALL; }
WASM_EXPORT void wasm_gallery_keep(uint32_t slot) { if (g.code) { g.gallery[slot % SF_NGAL] = g.code; g.gal_sel = (uint8_t)(slot % SF_NGAL); g_dirty |= D_MAIN; } }
WASM_EXPORT void wasm_gallery_set(uint32_t slot, double code) { g.gallery[slot % SF_NGAL] = code > 0 ? (sf_code_t)code : 0u; g_dirty |= D_MAIN; }
WASM_EXPORT const uint16_t *wasm_flake_frz(void) { return sf_flake.frz; }
WASM_EXPORT const uint16_t *wasm_flake_canon(void) { return sf_canon; }
WASM_EXPORT const int8_t *wasm_flake_wx(void) { return sf_wx; }
WASM_EXPORT const uint8_t *wasm_flake_prof(void) { return sf_flake.prof; }
/* the whole flake as an axial (q, r) grid, SF_GD x SF_GD: the step each cell froze at (SF_NOFREEZE: vapour) */
static uint16_t g_wmap[SF_GD * SF_GD];
WASM_EXPORT const uint16_t *wasm_flake_map(void)
{
    int32_t q, r;
    for (r = -SF_GR; r <= SF_GR; r++)
        for (q = -SF_GR; q <= SF_GR; q++)
            g_wmap[(uint32_t)((r + SF_GR) * SF_GD + (q + SF_GR))] = sf_cell_frz(q, r);
    return g_wmap;
}
WASM_EXPORT uint32_t wasm_nakaya(uint32_t t32, uint32_t h32) { return sf_nakaya(t32 & 31u, h32 & 31u); }
WASM_EXPORT uint32_t wasm_flake_dim(void) { return SF_GD; }
WASM_EXPORT uint32_t wasm_nofreeze(void) { return SF_NOFREEZE; }
WASM_EXPORT void wasm_note(uint32_t on, uint32_t note, uint32_t vel) { sf_live_note(on, note, vel); }
/* the settings as bytes (the browser keeps them in localStorage) */
WASM_EXPORT uint8_t *wasm_store_ptr(void) { return (uint8_t *)&g; }
WASM_EXPORT uint32_t wasm_store_size(void) { return sizeof g; }
WASM_EXPORT void wasm_store_loaded(void)
{
    if (g.version != SF_STORE_VERSION || g.form >= FM_COUNT) sf_defaults();
    if (g.oct < -2 || g.oct > 2) g.oct = 0;
    g.scale &= 3u; g.start_quiet &= 1u;
    g_dirty = D_ALL;
    g_rng ^= SF_CODE_LO(g.code) * 2654435761u + fm1_ms;
    if (!g_rng) g_rng = 0x2545F491u;
    sf_new_flake(0);
}
#endif
