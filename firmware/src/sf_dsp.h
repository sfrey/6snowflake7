/* SPDX-License-Identifier: GPL-3.0-only */
/* 6 Snowflake 7 sound engine: Dendrite voices, winter drum kits, the seven weather pedals and the master.
 * Integers only (Q15 levels, 32-bit phases), rendered in blocks of 16 frames inside app_audio().
 *
 *   voices   additive: six sine partials ("arms") per note. Each instrument (a "habit") sets the partials'
 *            ratios, levels and decays; the Habit Pad (TEMP, HUMID) stretches and brightens them and GROW makes
 *            the upper partials sprout one after the other while a note is held, like a crystal branching.
 *   drums    synthesized winter sounds: snow crunch, icicles, singing lake ice, frozen-pond cracks, avalanche toms
 *   pedals   RIME (frost glitter), HEXAD (octave and fifth shimmer), KOCH (self-similar echoes), LAKE (singing ice
 *            dispersion), SNOW / CAVE (one reverb room, dark or bright), WIND (a whiteout noise bed)
 *   master   a gentle high shelf (no piercing ice), a limiter, a soft clip
 */
#pragma once
#include <stdint.h>
#include "sf_tables.h"

#ifndef SF_POOL
#define SF_POOL                                  /* big buffers: the FM-1's .pool (6snowflake7.c) */
#endif

#define SF_BLK 16u                               /* frames per control block */
#define SF_NV 14u                                /* voices */
#define SF_NP 6u                                 /* partials per voice */
#define SF_ND 8u                                 /* drum voices */

static inline int32_t sf_clamp(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }
static inline int32_t sf_sin(uint32_t ph) { return SF_SINE[ph >> 22]; }
static inline int32_t sf_sini(uint32_t ph)       /* interpolated: clean enough for the voices (spurs < -90 dB) */
{
    uint32_t i = ph >> 22;
    int32_t a = SF_SINE[i], b = SF_SINE[(i + 1u) & 1023u];
    return a + (((b - a) * (int32_t)((ph >> 12) & 1023u)) >> 10);
}

static uint32_t sf_rng_audio = 0x9E3779B9u;      /* the audio thread's noise */
static inline uint32_t sf_rand_a(void)
{
    uint32_t x = sf_rng_audio;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    sf_rng_audio = x;
    return x;
}
static inline int32_t sf_noise(void) { return (int32_t)(sf_rand_a() >> 16) - 32768; }

/* ------------------------------------------------------------------------------------------------ habits */

enum { HB_PLATE, HB_STELLAR, HB_NEEDLE, HB_COLUMN, HB_FERN, HB_GLACIER, HB_CHOIR, HB_COUNT };

typedef struct {
    const char *name, *abbr;
    uint32_t ratio[SF_NP];                       /* partial frequency / fundamental, Q12 */
    uint16_t amp[SF_NP];                         /* partial level, Q15 */
    uint8_t pdec[SF_NP];                         /* partial decay while held (SF_DECAY index; 63 = holds) */
    uint8_t onset[SF_NP];                        /* sprouting order: 0 first; GROW spaces them out */
    uint8_t atk, dec, sus, rel;                  /* the song's envelope: SF_DECAY indexes, sus 0..127 */
    uint8_t breath;                              /* breath / bow noise 0..127 */
    uint8_t click;                               /* an attack tick 0..127 */
    uint16_t level;                              /* overall level, Q12 */
} sf_habit_t;

static const sf_habit_t SF_HABITS[HB_COUNT] = {
    /* MUSIC BOX PLATE: a plucked steel tine, slightly stretched overtones, a soft click */
    {"MUSIC BOX", "BOX", {4096, 8192, 12419, 17367, 22446, 28672}, {32767, 14000, 9500, 5600, 3200, 1700},
     {38, 34, 30, 27, 24, 21}, {0, 0, 1, 2, 3, 4}, 2, 40, 0, 34, 0, 34, 3500},
    /* STELLAR CHIME: the modes of a free bar (1, 2.76, 5.40, 8.93, ...), bright and ringing */
    {"STELLAR", "STAR", {4096, 11289, 22135, 36589, 54661, 76350}, {32767, 16000, 11000, 6400, 3600, 1900},
     {42, 37, 33, 29, 26, 23}, {0, 1, 2, 3, 4, 5}, 1, 44, 0, 38, 0, 16, 3300},
    /* GLASS NEEDLE: a rubbed glass, nearly pure, slow to speak, breathy */
    {"GLASS", "GLAS", {4096, 8192, 12288, 16384, 20480, 24576}, {32767, 6000, 3000, 1600, 900, 500},
     {63, 63, 60, 58, 56, 54}, {0, 2, 3, 4, 5, 5}, 34, 46, 100, 38, 26, 0, 2600},
    /* HOLLOW COLUMN: odd harmonics, a woody tube; quick and warm */
    {"COLUMN", "COL", {4096, 12288, 20480, 28672, 36864, 45056}, {32767, 10000, 5000, 2600, 1300, 650},
     {35, 31, 28, 25, 23, 21}, {0, 0, 1, 2, 3, 4}, 3, 33, 0, 30, 0, 20, 3900},
    /* FERNLIKE PAD: each partial with a faint, nearly-in-tune twin (a slow shimmer, never a wobble), blooming */
    {"FERN PAD", "FERN", {4096, 4103, 8192, 8206, 12288, 16429}, {30000, 9000, 12000, 3600, 4500, 2500},
     {63, 63, 63, 63, 62, 61}, {0, 1, 2, 3, 4, 5}, 42, 50, 110, 42, 14, 0, 1500},
    /* GLACIER BASS: a deep sine with a soft second partial and a sub */
    {"GLACIER", "GLAC", {4096, 8192, 2048, 12288, 16384, 4103}, {32767, 9000, 12000, 3000, 1200, 8000},
     {63, 52, 63, 46, 42, 63}, {0, 0, 0, 1, 2, 0}, 6, 40, 96, 33, 0, 0, 2600},
    /* BREATH CHOIR: wordless voices through snow (its partial levels move from "hoo" to "aah") */
    {"CHOIR", "VOX", {4096, 8192, 12288, 16384, 20480, 24576}, {32767, 16000, 6000, 2500, 1200, 600},
     {63, 63, 63, 63, 63, 63}, {0, 1, 1, 2, 2, 3}, 40, 48, 108, 42, 40, 0, 1900},
};
/* the choir's two vowels: "hoo" (above) and "aah" */
static const uint16_t SF_CHOIR_AH[SF_NP] = {26000, 30000, 22000, 12000, 6000, 2500};

/* ------------------------------------------------------------------------------------------------ parameters */

/* everything the main loop sets and the audio reads (one writer: the main loop) */
typedef struct {
    uint8_t temp, humid, grow;                  /* the Habit Pad and the growth time, 0..127 */
    uint8_t rime, hexad, koch, lake;            /* WEATHER I */
    uint8_t snow, cave, wind, decay;            /* WEATHER II */
    uint8_t atk, dec, sus, rel;                 /* the live envelope */
    uint8_t vib, vib_rate, spin, twinkle;       /* SHIMMER */
    uint8_t lvl_lead, lvl_pad, lvl_bass, lvl_drum, lvl_choir;
    uint8_t volume;                             /* the master level, 0..127 (127: as made) */
    uint8_t live_habit;
    uint8_t freeze;                             /* PERMAFROST latched */
    uint8_t thaw, gust, hush;                   /* momentary moves */
} sf_params_t;
static volatile sf_params_t sf_p;

/* layers: who plays a voice (sets its level knob and its reverb send) */
enum { LY_LIVE, LY_LEAD, LY_PAD, LY_BASS, LY_SPARK, LY_CHOIR, LY_COUNT };

/* ------------------------------------------------------------------------------------------------ voices */

typedef struct {
    uint32_t ph[SF_NP], inc[SF_NP];
    int32_t cur[SF_NP];                          /* partial level now, Q15 (x env) */
    int32_t base[SF_NP];                         /* partial level at full envelope, Q15 */
    int32_t pd[SF_NP];                           /* partial decay, Q16 */
    int32_t tw[SF_NP], twt[SF_NP];               /* twinkle gain now and where it glides to, Q15 */
    uint32_t note_inc;                           /* the fundamental's phase step, unbent */
    int32_t env, sus;                            /* Q15 */
    uint32_t atk_step;
    uint16_t dec_m, rel_m;                       /* Q16 per block */
    uint32_t age, gate_left;                     /* blocks; gate_left 0 = held until released */
    uint32_t grow_t;                             /* blocks between sprouts */
    int32_t click, nlp, nlp2, nlp3;              /* attack tick, noise filters */
    int32_t breath;                              /* Q15 */
    uint32_t vib_ph, spin_ph;
    int32_t gl, gr;                              /* the pan gains last block (ramped: no zipper) */
    uint8_t stage, note, habit, layer, vel, pan, id;
    uint32_t order;
} sf_voice_t;
enum { ST_OFF, ST_ATK, ST_DEC, ST_REL };

static sf_voice_t sf_v[SF_NV];
static int32_t sf_vowel_q15;                     /* the choir's vowel, 0 "hoo" .. 32767 "aah" (the song sets it) */
static uint32_t sf_v_order;
static uint32_t sf_bend_q16 = 65536;             /* the whole instrument's pitch (THAW) */

static int32_t sf_layer_gain(uint32_t layer)
{
    uint32_t k;
    switch (layer) {
    case LY_LIVE: k = sf_p.lvl_lead; break;
    case LY_LEAD: k = sf_p.lvl_lead; break;
    case LY_PAD: k = sf_p.lvl_pad; break;
    case LY_BASS: k = sf_p.lvl_bass; break;
    case LY_SPARK: k = (uint32_t)sf_p.lvl_lead * 3u / 4u; break;
    default: k = sf_p.lvl_choir; break;
    }
    {   /* 0..127 -> a squared (audio) taper, then the layer's place in the mix (Q12 trims, set by ear and by the
         * stems' loudness: the lead in front, the pad and the bass under it, the choir a breath behind) */
        static const uint16_t TRIM[LY_COUNT] = {7400, 7400, 2500, 2300, 3300, 1250};
        return (int32_t)((k * k * TRIM[layer < LY_COUNT ? layer : 0]) >> 11);
    }
}

/* the partial level after the Habit Pad: HUMID brightens the upper partials (more branches) */
static int32_t sf_branch_gain(uint32_t k)
{
    int32_t h = sf_p.humid;                      /* 0..127 */
    if (k < 1u) return 32767;
    if (k < 3u) return 9000 + h * 186;           /* 0.27 .. 1.0 */
    return 2000 + h * h * 1 + h * 116;           /* 0.06 .. ~1.0 */
}

/* TEMP: colder stretches the overtones (glassier); a ratio in Q12 -> stretched */
static uint32_t sf_stretch(uint32_t ratio_q12)
{
    int32_t t = sf_p.temp, r = (int32_t)ratio_q12;
    return (uint32_t)(r + (((r - 4096) * t) >> 12));  /* up to +3.1 % of (ratio - 1) at -30 C */
}

static void sf_voice_setup_partials(sf_voice_t *v)
{
    const sf_habit_t *h = &SF_HABITS[v->habit];
    uint32_t k;
    int32_t vel = 8000 + (int32_t)v->vel * 194;  /* 0.24 .. 1.0 */
    for (k = 0; k < SF_NP; k++) {
        int32_t a = (int32_t)h->amp[k];
        if (v->habit == HB_CHOIR) a = (int32_t)h->amp[k];
        a = (a * sf_branch_gain(k)) >> 15;
        if (k >= 2u) a = (a * vel) >> 15;        /* harder = brighter */
        a = (a * vel) >> 15;
        v->base[k] = (a * (int32_t)h->level) >> 12;
        v->pd[k] = 65536;
        v->tw[k] = v->twt[k] = 32767;
    }
}

/* how many voices may sound at once: SF_NV, or fewer while the FM-1's audio interrupt runs short of time
 * (6snowflake7.c lowers it when a block takes over 3/4 of its time, and raises it again when there is room) */
static volatile uint32_t sf_nv_cap = SF_NV;
static sf_voice_t *sf_voice_pick(uint32_t layer)
{
    uint32_t i, best = 0, score_best = 0xFFFFFFFFu, on = 0;
    for (i = 0; i < SF_NV; i++) on += sf_v[i].stage != ST_OFF;
    for (i = 0; i < SF_NV; i++) {
        sf_voice_t *v = &sf_v[i];
        uint32_t s;
        if (v->stage == ST_OFF) s = on < sf_nv_cap ? 0u : 0xFFFFFFFEu;   /* (at the cap: take over a sounding one) */
        else if (v->stage == ST_REL) s = 0x10000000u + (uint32_t)v->env;
        else s = 0x40000000u + (v->layer == layer ? 0u : 0x10000000u) + (v->order & 0x0FFFFFFFu);
        if (s < score_best) { score_best = s; best = i; }
    }
    return &sf_v[best];
}

/* a note: layer, habit, MIDI note, velocity 1..127, length in blocks (0: until sf_note_off) */
static void sf_note_on(uint32_t layer, uint32_t habit, uint32_t note, uint32_t vel, uint32_t len_blocks, uint32_t pan)
{
    sf_voice_t *v;
    const sf_habit_t *h;
    uint32_t k;
    if (note > 127u || habit >= HB_COUNT) return;
    while (note < 24u) note += 12u;
    while (note > 108u) note -= 12u;
    /* One voice per pitch per layer, and one bass: a repeated note (or the next bass note) takes over the voice
     * still sounding it, with its phases and level, instead of stacking a new one on top. Stacked copies of the
     * same low pitch start at random phases, so each new one made the sum jump (a rough, buzzing pulse in a
     * pulsed bass), and they used up the voices. */
    v = 0;
    if (layer != LY_LIVE)
        for (k = 0; k < SF_NV; k++)
            if (sf_v[k].stage != ST_OFF && sf_v[k].layer == layer && (sf_v[k].note == note || layer == LY_BASS)) {
                if (!v || sf_v[k].order > v->order) v = &sf_v[k];
            }
    if (v && layer == LY_BASS)                   /* (any other bass still ringing lets go) */
        for (k = 0; k < SF_NV; k++)
            if (&sf_v[k] != v && sf_v[k].stage != ST_OFF && sf_v[k].layer == LY_BASS && sf_v[k].stage != ST_REL)
                sf_v[k].stage = ST_REL;
    if (!v) v = sf_voice_pick(layer);
    h = &SF_HABITS[habit];
    v->habit = (uint8_t)habit;
    v->layer = (uint8_t)layer;
    v->note = (uint8_t)note;
    v->vel = (uint8_t)(vel > 127u ? 127u : vel);
    v->pan = (uint8_t)(pan > 64u ? 64u : pan);
    v->order = ++sf_v_order;
    v->note_inc = SF_NOTE_INC[note];
    v->age = 0;
    v->gate_left = len_blocks;
    v->vib_ph = sf_rand_a();
    v->spin_ph = sf_rand_a();
    if (v->stage == ST_OFF) {
        for (k = 0; k < SF_NP; k++) { v->cur[k] = 0; v->ph[k] = sf_rand_a(); }
        v->gl = -1;                              /* (silent: its pan may start where it likes) */
    }
    if (layer == LY_LIVE) {
        v->atk_step = 32767u / SF_TAU_BLOCKS[sf_p.atk >> 1] + 1u;
        v->dec_m = SF_DECAY_Q16[sf_p.dec >> 1];
        v->sus = (int32_t)sf_p.sus * 258;
        v->rel_m = SF_DECAY_Q16[sf_p.rel >> 1];
    } else {
        v->atk_step = 32767u / SF_TAU_BLOCKS[h->atk] + 1u;
        v->dec_m = SF_DECAY_Q16[h->dec];
        v->sus = (int32_t)h->sus * 258;
        v->rel_m = SF_DECAY_Q16[h->rel];
    }
    if (v->stage == ST_OFF) v->env = 0;
    v->stage = ST_ATK;
    {
        uint32_t g = sf_p.grow;                  /* 0 .. 127 -> 0 .. ~2700 blocks (1 s) between sprouts */
        v->grow_t = (g * g) / 6u;
    }
    v->click = (int32_t)h->click * 258;
    v->breath = (int32_t)h->breath * 258;
    sf_voice_setup_partials(v);
}

static void sf_note_off_layer(uint32_t layer, uint32_t note)
{
    uint32_t i;
    for (i = 0; i < SF_NV; i++)
        if (sf_v[i].layer == layer && sf_v[i].note == note && sf_v[i].stage != ST_OFF && sf_v[i].stage != ST_REL)
            sf_v[i].stage = ST_REL;
}
static void sf_release_layer(uint32_t layer)    /* layer >= LY_COUNT: every voice */
{
    uint32_t i;
    for (i = 0; i < SF_NV; i++)
        if ((layer >= LY_COUNT || sf_v[i].layer == layer) && sf_v[i].stage != ST_OFF)
            sf_v[i].stage = ST_REL;
}

static int32_t sf_bus_dry[2][SF_BLK];            /* voices + drums */
static int32_t sf_bus_send[SF_BLK];              /* to the pedals (mono) */

static void sf_voice_render(sf_voice_t *v, uint32_t vib_inc_q16)
{
    const sf_habit_t *h = &SF_HABITS[v->habit];
    int32_t mono[SF_BLK];
    uint32_t i, k;
    int32_t gain, gl, gr, pan;
    /* the envelope, once a block */
    switch (v->stage) {
    case ST_ATK:
        v->env += (int32_t)v->atk_step;
        if (v->env >= 32767) { v->env = 32767; v->stage = ST_DEC; }
        break;
    case ST_DEC:
        v->env = v->sus + (int32_t)(((int64_t)(v->env - v->sus) * v->dec_m) >> 16);
        if (v->env < 40 && v->sus < 40) {         /* a struck sound that has died away: free the voice (it was
                                                  * still computed, silently, until its note ended) */
            v->env = 0;
            v->stage = ST_OFF;
            for (k = 0; k < SF_NP; k++) v->cur[k] = 0;
            return;
        }
        break;
    case ST_REL:
        v->env = (int32_t)(((int64_t)v->env * v->rel_m) >> 16);
        if (v->env < 40) {                       /* (-58 dB: done; the voice is free for the next note) */
            v->env = 0;
            v->stage = ST_OFF;
            for (k = 0; k < SF_NP; k++) v->cur[k] = 0;
            return;
        }
        break;
    default:
        return;
    }
    if (v->gate_left && v->stage != ST_REL && !--v->gate_left) v->stage = ST_REL;
    v->age++;
    gain = sf_layer_gain(v->layer);
    /* the pitch: bend (THAW) and the shimmer vibrato, which blooms after ~0.3 s */
    {
        uint32_t inc = (uint32_t)(((uint64_t)v->note_inc * sf_bend_q16) >> 16), vd;
        /* 0..127 -> up to ~15 cents: a gentle sway, on the melody only (what you play and the lead). Pads, bass,
         * choir and sparkles stay put: each voice sways at its own phase, and a whole chord of them wobbled.
         * Not the choir habit either: the choir layer sings the same notes, and a swaying voice in unison with a
         * steady one beats (Aurora's wobble) */
        int32_t depth = ((v->layer == LY_LIVE || v->layer == LY_LEAD) && v->habit != HB_CHOIR) ? sf_p.vib : 0;
        if (v->age < 800u) depth = (depth * (int32_t)v->age) / 800;
        v->vib_ph += vib_inc_q16;
        vd = (uint32_t)(65536 + ((sf_sin(v->vib_ph) * depth) >> 13));
        inc = (uint32_t)(((uint64_t)inc * vd) >> 16);
        for (k = 0; k < SF_NP; k++)
            v->inc[k] = (uint32_t)(((uint64_t)inc * sf_stretch(h->ratio[k])) >> 12);
    }
    for (i = 0; i < SF_BLK; i++) mono[i] = 0;
    for (k = 0; k < SF_NP; k++) {
        int32_t tgt, cur = v->cur[k], da;
        uint32_t ph = v->ph[k], inc = v->inc[k];
        int32_t g = 32767;
        /* sprouting: partial k waits onset * grow_t blocks, then grows in over grow_t */
        if (v->grow_t) {
            uint32_t start = (uint32_t)h->onset[k] * v->grow_t, a = v->age;
            if (a < start) g = 0;
            else if (a - start < v->grow_t) g = (int32_t)(((a - start) * 32767u) / v->grow_t);
        }
        v->pd[k] = (int32_t)(((int64_t)v->pd[k] * SF_DECAY_Q16[h->pdec[k]]) >> 16);
        if (h->pdec[k] >= 63u) v->pd[k] = 65536;
        if (inc >= 0x3A000000u) g = 0;           /* above ~10 kHz: leave it out (no aliasing, no piercing) */
        {
            int32_t base = v->base[k];
            if (v->habit == HB_CHOIR) {           /* "hoo" -> "aah" as the song asks (sf_vowel) */
                int32_t ah = (int32_t)SF_CHOIR_AH[k], oo = (int32_t)h->amp[k];
                int32_t want = oo + (((ah - oo) * sf_vowel_q15) >> 15);     /* 32-bit: both < 2^15 */
                base = (base * want) / (oo ? oo : 1);
            }
            if (k >= 3u && sf_p.twinkle && h->pdec[k] >= 54u) {
                /* a new brightness every ~90 ms, glided to (a slow glint; a step every 23 ms buzzed) */
                if ((v->age & 255u) == ((uint32_t)k * 83u & 255u))
                    v->twt[k] = 32767 - (int32_t)((sf_rand_a() >> 17) * sf_p.twinkle >> 7);
                v->tw[k] += (v->twt[k] - v->tw[k]) >> 5;
                base = (base * v->tw[k]) >> 15;
            }
            tgt = (int32_t)(((int64_t)base * g >> 15) * (v->pd[k] >> 1) >> 15);
            tgt = (tgt * v->env) >> 15;
            /* a partial may fall at most 1/16 of full scale a block (~6 ms from full to nothing): a voice taken
             * over by a new note mid-sound, or a partial that waits to sprout, used to drop in 16 samples: a click */
            if (tgt < cur - 2048) tgt = cur - 2048;
        }
        if (tgt > -4 && tgt < 4 && cur > -4 && cur < 4) {   /* inaudible (-78 dB): skip it */
            v->cur[k] = 0;
            v->ph[k] = ph + inc * SF_BLK;
            continue;
        }
        da = (tgt - cur) / (int32_t)SF_BLK;
        for (i = 0; i < SF_BLK; i++) {
            mono[i] += (sf_sini(ph) * cur) >> 15;
            ph += inc;
            cur += da;
        }
        v->cur[k] = tgt;
        v->ph[k] = ph;
    }
    /* breath and the attack tick: filtered noise */
    if (v->breath || v->click) {
        int32_t nl = ((v->breath * v->env >> 15) >> 3) + (v->click >> 1), lp = v->nlp, lp2 = v->nlp2, lp3 = v->nlp3;
        for (i = 0; i < SF_BLK; i++) {
            int32_t n = sf_noise();
            lp += (n - lp) >> 2;                 /* two low-passes near 2 kHz ... */
            lp3 += (lp - lp3) >> 2;
            lp2 += (lp3 - lp2) >> 5;             /* ... minus ~220 Hz: a soft band of air */
            mono[i] += ((lp3 - lp2) * nl) >> 15;
        }
        v->nlp = lp; v->nlp2 = lp2; v->nlp3 = lp3;
        v->click = (v->click * 3) >> 2;
    }
    /* SPIN: the voices turn slowly around the listener */
    pan = (int32_t)v->pan;
    /* (its own phase, an eighth of the vibrato's speed: it once read the vibrato's phase >> 3, which jumped back
     * every time that phase wrapped round, throwing the voice across the stereo field: a crackle) */
    v->spin_ph += vib_inc_q16 >> 3;
    if (sf_p.spin) {
        int32_t sw = (sf_sin(v->spin_ph) * (int32_t)sf_p.spin) >> 16;   /* +-31 */
        pan = sf_clamp(pan + sw / 2, 0, 64);
    }
    gl = (SF_PAN[pan] * gain) >> 15;
    gr = (SF_PAN[64 - pan] * gain) >> 15;
    if (v->gl < 0) { v->gl = gl; v->gr = gr; }   /* (a voice taken over mid-sound glides to its new place) */
    {
        int32_t dl = (gl - v->gl) / (int32_t)SF_BLK, dr = (gr - v->gr) / (int32_t)SF_BLK, cl = v->gl, cr = v->gr;
        for (i = 0; i < SF_BLK; i++) {
            int32_t s = mono[i];
            cl += dl; cr += dr;
            sf_bus_dry[0][i] += (s * cl) >> 15;
            sf_bus_dry[1][i] += (s * cr) >> 15;
        }
        v->gl = gl; v->gr = gr;
    }
    {   /* the send to the pedals: pads and choir more, bass less */
        int32_t sg = v->layer == LY_BASS ? 6000 : v->layer == LY_PAD || v->layer == LY_CHOIR ? 26000 : 20000;
        sg = (sg * gain) >> 15;
        for (i = 0; i < SF_BLK; i++) sf_bus_send[i] += (mono[i] * sg) >> 15;
    }
}

/* ------------------------------------------------------------------------------------------------ drums */

enum { DT_NONE, DT_SINE, DT_NOISE, DT_CRUNCH, DT_CRACK };
typedef struct {
    uint8_t type;
    uint16_t f0, f1;                             /* Hz: start and end pitch (sine), or filter cutoffs (noise) */
    uint8_t sweep;                               /* SF_DECAY index of the pitch / cutoff sweep */
    uint8_t decay;                               /* SF_DECAY index of the level */
    uint8_t q;                                   /* noise: the filter's damping (low = ringing); 255: high-pass */
    int16_t gain;                                /* Q15 */
} sf_dlayer_t;
typedef struct { sf_dlayer_t l[2]; int8_t pan; } sf_drum_t;
enum { DR_KICK, DR_SNARE, DR_HAT, DR_PERC, DR_CRASH, DR_N };
typedef struct { const char *name, *abbr; sf_drum_t d[DR_N]; } sf_kit_t;
enum { KIT_CRUNCH, KIT_ICICLE, KIT_LAKE, KIT_HUSH, KIT_CRACKLE, KIT_AVALANCHE, KIT_COUNT };

static const sf_kit_t SF_KITS[KIT_COUNT] = {
    {"CRUNCH", "CRUN", {      /* boots on fresh snow */
        {{{DT_SINE, 150, 46, 17, 31, 0, 30000}, {DT_CRUNCH, 900, 400, 26, 24, 90, 9000}}, 0},
        {{{DT_CRUNCH, 2600, 1200, 30, 31, 60, 26000}, {DT_SINE, 230, 170, 14, 23, 0, 7000}}, 4},
        {{{DT_NOISE, 7800, 7800, 0, 16, 255, 7000}, {DT_NONE}}, 18},
        {{{DT_CRUNCH, 4200, 2000, 24, 23, 70, 13000}, {DT_NONE}}, -16},
        {{{DT_NOISE, 5200, 2600, 40, 44, 255, 9000}, {DT_SINE, 1760, 1740, 40, 40, 0, 1500}}, -8}}},
    {"ICICLE", "ICIC", {      /* tuned glassy ticks and chimes */
        {{{DT_SINE, 120, 50, 18, 30, 0, 26000}, {DT_NONE}}, 0},
        {{{DT_SINE, 2093, 2090, 30, 27, 0, 9000}, {DT_NOISE, 5000, 5000, 0, 20, 40, 7000}}, 6},
        {{{DT_SINE, 4186, 4180, 20, 20, 0, 4200}, {DT_SINE, 6272, 6260, 20, 17, 0, 1800}}, 20},
        {{{DT_SINE, 3136, 3130, 30, 30, 0, 5200}, {DT_SINE, 4699, 4690, 28, 26, 0, 2200}}, -20},
        {{{DT_SINE, 2637, 2630, 50, 46, 0, 3800}, {DT_NOISE, 8000, 6000, 40, 42, 255, 5000}}, -6}}},
    {"LAKE SONG", "LAKE", {   /* the "pew" of thin lake ice shifting */
        {{{DT_SINE, 110, 42, 20, 32, 0, 30000}, {DT_NONE}}, 0},
        {{{DT_SINE, 3600, 260, 24, 27, 0, 15000}, {DT_NOISE, 2400, 900, 22, 20, 50, 6000}}, 6},
        {{{DT_NOISE, 8200, 8200, 0, 14, 255, 6500}, {DT_NONE}}, 16},
        {{{DT_SINE, 2400, 600, 27, 28, 0, 9000}, {DT_NONE}}, -18},
        {{{DT_SINE, 4800, 160, 34, 38, 0, 9000}, {DT_NOISE, 6000, 3000, 40, 42, 255, 6000}}, -6}}},
    {"HUSH", "HUSH", {        /* snow-muffled kick and soft brushes */
        {{{DT_SINE, 96, 44, 18, 30, 0, 22000}, {DT_NONE}}, 0},
        {{{DT_NOISE, 2200, 900, 32, 29, 80, 11000}, {DT_NONE}}, 6},
        {{{DT_NOISE, 4200, 2600, 22, 22, 90, 5000}, {DT_NONE}}, 16},
        {{{DT_SINE, 1568, 1560, 30, 32, 0, 3400}, {DT_NONE}}, -16},
        {{{DT_NOISE, 3000, 1500, 40, 40, 90, 6000}, {DT_NONE}}, -4}}},
    {"CRACKLE", "CRAK", {     /* frozen-pond cracks and creaks */
        {{{DT_CRACK, 70, 50, 24, 34, 30, 26000}, {DT_SINE, 70, 38, 22, 32, 0, 14000}}, 0},
        {{{DT_CRACK, 900, 300, 22, 28, 20, 20000}, {DT_NOISE, 3000, 1400, 26, 24, 40, 6000}}, -6},
        {{{DT_CRUNCH, 6000, 6000, 0, 16, 255, 6000}, {DT_NONE}}, 18},
        {{{DT_CRACK, 400, 180, 30, 34, 10, 14000}, {DT_NONE}}, 14},
        {{{DT_CRACK, 140, 60, 40, 44, 8, 16000}, {DT_NOISE, 4000, 1500, 44, 44, 60, 6000}}, -10}}},
    {"AVALANCHE", "AVAL", {   /* big rolling low drums */
        {{{DT_SINE, 160, 40, 20, 33, 0, 32000}, {DT_NOISE, 300, 120, 22, 26, 60, 9000}}, 0},
        {{{DT_SINE, 210, 120, 22, 30, 0, 14000}, {DT_NOISE, 2600, 1100, 30, 30, 70, 16000}}, 4},
        {{{DT_NOISE, 7000, 6000, 20, 24, 255, 6500}, {DT_NONE}}, 18},
        {{{DT_SINE, 130, 70, 26, 34, 0, 20000}, {DT_NOISE, 700, 300, 26, 28, 60, 5000}}, -20},
        {{{DT_NOISE, 4600, 1800, 46, 47, 255, 13000}, {DT_NOISE, 900, 300, 44, 45, 60, 7000}}, -8}}},
};

typedef struct {
    uint8_t on, type;
    uint32_t ph, inc0, inc1;
    int32_t sw, amp, gain;                       /* sweep Q16, level Q15, gain Q15 */
    uint16_t sw_m, amp_m;
    int32_t lo, bd;                              /* SVF state */
    int32_t fq0, fq1, q;
    int32_t grain;                               /* crunch: the current grain's level */
} sf_dvoice_l_t;
typedef struct { sf_dvoice_l_t l[2]; int32_t gl, gr; uint8_t which; } sf_dvoice_t;
static sf_dvoice_t sf_dv[SF_ND];
static uint32_t sf_dv_next;

static uint32_t sf_hz_inc(uint32_t hz) { return hz * 97392u; }   /* 2^32 / 44100 = 97391.5 */
static int32_t sf_hz_svf(uint32_t hz)          /* 2 sin(pi f / fs) ~ 2 pi f / fs, Q15; f < ~7 kHz stays stable */
{
    uint32_t f = hz > 7000u ? 7000u : hz;      /* (the SVF is stable below ~fs/6) */
    return (int32_t)((f * 4669u) >> 10);         /* 2 pi / 44100 * 32768 = 4.669 */
}

static void sf_drum_hit(uint32_t kit, uint32_t which, uint32_t vel)
{
    const sf_drum_t *d = &SF_KITS[kit % KIT_COUNT].d[which % DR_N];
    sf_dvoice_t *v;
    uint32_t i, k;
    /* the same drum again cuts itself (a hat chokes a hat) */
    for (i = 0; i < SF_ND; i++)
        if (sf_dv[i].l[0].on && sf_dv[i].which == which) break;
    if (i == SF_ND) i = sf_dv_next++ % SF_ND;
    v = &sf_dv[i];
    v->which = (uint8_t)which;
    {
        int32_t pan = 32 + d->pan;
        int32_t g = (int32_t)(vel > 127u ? 127u : vel) * 258;
        v->gl = (SF_PAN[pan] * g) >> 15;
        v->gr = (SF_PAN[64 - pan] * g) >> 15;
    }
    for (k = 0; k < 2u; k++) {
        const sf_dlayer_t *l = &d->l[k];
        sf_dvoice_l_t *s = &v->l[k];
        s->on = l->type != DT_NONE;
        s->type = l->type;
        if (!s->on) continue;
        s->inc0 = sf_hz_inc(l->f0);
        s->inc1 = sf_hz_inc(l->f1);
        s->fq0 = sf_hz_svf(l->f0);
        s->fq1 = sf_hz_svf(l->f1);
        s->q = l->q == 255u ? 255 : (int32_t)l->q * 256;
        s->sw = 65536;
        s->sw_m = SF_DECAY_Q16[l->sweep];
        s->amp = 32767;
        s->amp_m = SF_DECAY_Q16[l->decay];
        s->gain = l->gain;
        s->ph = 0;
        s->lo = s->bd = 0;
        s->grain = 0;
    }
}

static void sf_drums_render(void)
{
    uint32_t i, k, n;
    int32_t dgain = (int32_t)sf_p.lvl_drum * sf_p.lvl_drum * 2;
    for (i = 0; i < SF_ND; i++) {
        sf_dvoice_t *v = &sf_dv[i];
        int32_t mono[SF_BLK];
        uint32_t any = 0;
        for (n = 0; n < SF_BLK; n++) mono[n] = 0;
        for (k = 0; k < 2u; k++) {
            sf_dvoice_l_t *s = &v->l[k];
            int32_t a, a_end, da, f, q;
            uint32_t inc;
            if (!s->on) continue;
            any = 1;
            s->sw = (int32_t)(((int64_t)s->sw * s->sw_m) >> 16);
            a = s->amp;
            a_end = (int32_t)(((int64_t)a * s->amp_m) >> 16);
            da = (a_end - a) / (int32_t)SF_BLK;
            inc = s->inc1 + (uint32_t)(((uint64_t)(s->inc0 > s->inc1 ? s->inc0 - s->inc1 : 0u) * (uint32_t)s->sw) >> 16);
            if (s->inc0 < s->inc1) inc = s->inc1 - (uint32_t)(((uint64_t)(s->inc1 - s->inc0) * (uint32_t)s->sw) >> 16);
            f = s->fq1 + (((s->fq0 - s->fq1) * (s->sw >> 1)) >> 15);
            q = s->q;
            for (n = 0; n < SF_BLK; n++) {
                int32_t x;
                switch (s->type) {
                case DT_SINE:
                    x = sf_sin(s->ph);
                    s->ph += inc;
                    break;
                case DT_CRUNCH:                   /* noise in grains: crisp, irregular, granular */
                    if ((sf_rand_a() >> 26) == 0u) s->grain = 20000 + (int32_t)(sf_rand_a() >> 19);
                    s->grain -= s->grain >> 6;
                    x = (sf_noise() * s->grain) >> 15;
                    goto filt;
                case DT_CRACK:                    /* a click that rings a low body */
                    x = s->amp > 30000 ? sf_noise() : (sf_noise() >> 6);
                    goto filt;
                default:
                    x = sf_noise();
                filt:
                    if (q == 255) {               /* high-pass: noise minus its low end */
                        s->lo += ((x - s->lo) * (f > 28000 ? 28000 : f)) >> 15;
                        x = x - s->lo;
                    } else {                      /* band-pass (Chamberlin SVF) */
                        int32_t hi;
                        s->lo += (f * s->bd) >> 15;
                        hi = x - s->lo - ((q * s->bd) >> 15);
                        s->bd += (f * hi) >> 15;
                        s->bd = sf_clamp(s->bd, -60000, 60000);
                        s->lo = sf_clamp(s->lo, -60000, 60000);
                        x = s->bd;
                    }
                    break;
                }
                mono[n] += (((x * a) >> 15) * s->gain) >> 15;
                a += da;
            }
            s->amp = a_end;
            if (a_end < 6) s->on = 0;
        }
        if (!any) continue;
        {
            int32_t gl = (v->gl * dgain) >> 15, gr = (v->gr * dgain) >> 15;
            for (n = 0; n < SF_BLK; n++) {
                sf_bus_dry[0][n] += (mono[n] * gl) >> 15;
                sf_bus_dry[1][n] += (mono[n] * gr) >> 15;
                sf_bus_send[n] += (mono[n] * dgain) >> 17;
            }
        }
    }
}

/* ------------------------------------------------------------------------------------------------ pedals */

/* KOCH: one delay line, three taps at T, T/3 and T/9: echoes nested in echoes */
#define SF_KOCH_LEN 32768u
static int16_t sf_koch_buf[SF_KOCH_LEN] SF_POOL;
static uint32_t sf_koch_w;
static uint32_t sf_koch_T = 11025u;              /* set from the tempo */
static int32_t sf_koch_lp;

/* the reverb: SNOW (dark) and CAVE (bright) are one room, a 4-line feedback delay network */
static const uint16_t SF_FDN_LEN[4] = {2903, 3967, 5039, 6197};
#define SF_FDN_TOTAL (2903u + 3967u + 5039u + 6197u)
static int16_t sf_fdn_buf[SF_FDN_TOTAL] SF_POOL;
static uint32_t sf_fdn_pos[4], sf_fdn_off[4];
static int32_t sf_fdn_lp[4];
static int16_t sf_ap_buf[4][512] SF_POOL;                /* input diffusion */
static const uint16_t SF_AP_LEN[4] = {142, 379, 107, 277};
static uint32_t sf_ap_pos[4];

/* HEXAD: two grain pitch shifters (an octave and a fifth up) into the reverb */
#define SF_PS_LEN 4096u
static int16_t sf_ps_buf[SF_PS_LEN] SF_POOL;
static uint32_t sf_ps_w;
static uint32_t sf_ps_ph[2];                     /* Q16 read offsets */

/* LAKE: a chain of all-passes in a short loop: transients come back as chirps */
#define SF_LAKE_N 12u
static int32_t sf_lake_x1[SF_LAKE_N], sf_lake_y1[SF_LAKE_N];
#define SF_LAKE_LOOP 1499u
static int16_t sf_lake_loop[SF_LAKE_LOOP] SF_POOL;
static uint32_t sf_lake_pos;

/* RIME, WIND, the master */
static int32_t sf_rime_hold[2], sf_rime_cnt;
static int32_t sf_wind_lp[2], sf_wind_lo[2], sf_wind_bd[2], sf_wind_f[2];
static uint32_t sf_wind_walk[2];
static int32_t sf_env_follow;
static int32_t sf_awake, sf_awake_hold;           /* the weather sleeps a few seconds after the last note */
static int32_t sf_mlo[2], sf_mbd[2];             /* master low-pass (THAW, the blizzard sweep) */
static int32_t sf_master_lpf = 32767;            /* the master low-pass's f; >= 30000: open */
static int32_t sf_shelf_lp[2];
static int32_t sf_lim_env = 0, sf_lim_gain = 32767;
static int32_t sf_dc_x[2], sf_dc_y[2];
static uint32_t sf_drip_t, sf_drip_ph, sf_drip_inc;
static int32_t sf_drip_amp, sf_drip_a;
static int32_t sf_form_gain = 32767;            /* each song form's loudness trim (the sequencer sets it) */
static uint32_t sf_peak_meter;                   /* the loudest sample lately (for the tests and the screen) */

static void sf_fx_init(void)
{
    uint32_t i, off = 0;
    for (i = 0; i < 4u; i++) { sf_fdn_off[i] = off; off += SF_FDN_LEN[i]; }
}

static inline int16_t sf_s16(int32_t v) { return (int16_t)sf_clamp(v, -32767, 32767); }

static void sf_fx_render(int32_t *out)
{
    uint32_t i, k;
    /* per block: the knobs -> coefficients */
    int32_t rime = sf_p.rime, hexad = sf_p.hexad, koch = sf_p.koch, lake = sf_p.lake;
    int32_t snow = sf_p.snow, cave = sf_p.cave, wind = sf_p.wind, decay = sf_p.decay;
    int32_t room = snow + cave;
    int32_t send_room = room > 127 ? 32767 : room * 258;
    int32_t bright = room ? (cave * 32767) / room : 16384;            /* 0 snow .. 32767 cave */
    int32_t damp = 4000 + ((bright * 22000) >> 15);                   /* the lines' low-pass f, Q15 */
    int32_t fb = 21000 + decay * 82 + ((bright * 1400) >> 15);        /* 0.64 .. ~0.98 */
    int32_t koch_mix = koch * 200, lake_mix = lake * 220;
    int32_t hex_mix = hexad * 200;
    int32_t rime_div = 1 + (rime >> 4);
    int32_t wind_lvl = wind * wind + (sf_p.gust ? 9000 : 0);
    if (sf_env_follow > 160) sf_awake_hold = 44100 * 4;
    else if (sf_awake_hold > (int32_t)SF_BLK) sf_awake_hold -= (int32_t)SF_BLK;
    else sf_awake_hold = 0;
    sf_awake += (((sf_awake_hold || sf_p.gust) ? 32767 : 0) - sf_awake) >> 10;
    wind_lvl = (wind_lvl * sf_awake) >> 15;
    if (fb > 32200) fb = 32200;
    if (sf_p.freeze) { fb = 32740; damp = 30000; }
    for (i = 0; i < SF_BLK; i++) {
        int32_t l = sf_bus_dry[0][i], r = sf_bus_dry[1][i], m = sf_bus_send[i];
        int32_t wl = 0, wr = 0, room_in, a;
        /* RIME: hold every Nth sample on the dry bus, and blend it in */
        if (rime) {
            if (++sf_rime_cnt >= rime_div) { sf_rime_cnt = 0; sf_rime_hold[0] = l & ~0x3F; sf_rime_hold[1] = r & ~0x3F; }
            l += ((sf_rime_hold[0] - l) * rime) >> 8;
            r += ((sf_rime_hold[1] - r) * rime) >> 8;
        }
        /* the envelope of what plays (WIND swells with it) */
        a = (l < 0 ? -l : l) + (r < 0 ? -r : r);
        if (a > sf_env_follow) sf_env_follow += (a - sf_env_follow) >> 6;
        else if (sf_env_follow > 0) sf_env_follow -= (sf_env_follow >> 13) + 1;   /* (the +1: it reaches 0, so the weather can sleep) */
        /* LAKE: twelve all-passes on the send, fed back through a 34 ms loop */
        if (lake) {
            int32_t x = (m >> 1) + ((sf_lake_loop[sf_lake_pos] * 15000) >> 15);
            for (k = 0; k < SF_LAKE_N; k++) {     /* y = a (x - y1) + x1, a = -0.62 */
                int32_t y = sf_lake_x1[k] + ((-20316 * (x - sf_lake_y1[k])) >> 15);
                sf_lake_x1[k] = x;
                sf_lake_y1[k] = y;
                x = y;
            }
            sf_lake_loop[sf_lake_pos] = sf_s16(x);
            if (++sf_lake_pos >= SF_LAKE_LOOP) sf_lake_pos = 0;
            wl += (x * lake_mix) >> 15;
            wr -= (x * lake_mix) >> 16;
        }
        /* KOCH: write, read three taps */
        if (koch) {
            uint32_t T = sf_koch_T;
            int32_t t1 = sf_koch_buf[(sf_koch_w - T) & (SF_KOCH_LEN - 1u)];
            int32_t t3 = sf_koch_buf[(sf_koch_w - T / 3u) & (SF_KOCH_LEN - 1u)];
            int32_t t9 = sf_koch_buf[(sf_koch_w - T / 9u) & (SF_KOCH_LEN - 1u)];
            sf_koch_lp += (t1 - sf_koch_lp) >> 2;  /* each round a little darker, like snow */
            sf_koch_buf[sf_koch_w & (SF_KOCH_LEN - 1u)] = sf_s16((m >> 1) + ((sf_koch_lp * 17000) >> 15));
            sf_koch_w++;
            wl += (((t9 * 13000) >> 15) + t1) * koch_mix >> 15;
            wr += (((t3 * 16000) >> 15) + t1) * koch_mix >> 15;
        }
        /* HEXAD: two shifted voices of the send, each two grains crossfaded */
        room_in = ((m + ((wl + wr) >> 1)) * send_room) >> 15;
        if (hexad) {
            static const uint32_t RATE[2] = {65536u, 32768u};   /* read speed - write speed: +1 (octave), +0.5 (fifth) */
            int32_t sh = 0;
            sf_ps_buf[sf_ps_w & (SF_PS_LEN - 1u)] = sf_s16(m >> 1);
            for (k = 0; k < 2u; k++) {
                uint32_t p = sf_ps_ph[k] - (RATE[k] << 4), d0, d1;   /* the delay (Q20) shrinks: the read runs faster */
                int32_t w0, x0, x1;
                sf_ps_ph[k] = p;
                d0 = (p >> 20) & (SF_PS_LEN - 1u);                 /* 0..4095 samples behind */
                d1 = (d0 + SF_PS_LEN / 2u) & (SF_PS_LEN - 1u);
                w0 = (int32_t)(d0 < SF_PS_LEN / 2u ? d0 : SF_PS_LEN - d0) * 16;   /* triangle: 0 where the grain jumps */
                if (w0 > 32767) w0 = 32767;
                x0 = sf_ps_buf[(sf_ps_w - d0) & (SF_PS_LEN - 1u)];
                x1 = sf_ps_buf[(sf_ps_w - d1) & (SF_PS_LEN - 1u)];
                sh += ((x0 * w0) >> 15) + ((x1 * (32767 - w0)) >> 15);
            }
            sf_ps_w++;
            room_in += (sh * hex_mix) >> 15;
        }
        /* CAVE: now and then, a soft drip far back in the cave (into the room only, never dry) */
        if (cave) {
            if (sf_drip_t) sf_drip_t--;
            else if (sf_awake > 16384) {
                sf_drip_t = 154000u + (sf_rand_a() >> 17) * 7u;  /* every 3.5 .. 8.7 s */
                sf_drip_amp = (cave * cave) / 48;               /* faint at the presets' 10..40, present only near full */
                sf_drip_inc = sf_hz_inc(620u + (sf_rand_a() >> 23) * 2u);   /* 620 .. 1130 Hz, a steady pitch */
            }
            if (sf_drip_amp > 1 || sf_drip_a > 1) {
                sf_drip_ph += sf_drip_inc;
                sf_drip_a += (sf_drip_amp - sf_drip_a) >> 7;  /* a rounded onset (~3 ms), no click */
                room_in += (sf_sin(sf_drip_ph) * sf_drip_a) >> 15;
                sf_drip_amp -= (sf_drip_amp >> 10) + (sf_drip_amp > 0 ? 1 : 0);
            }
        }
        if (sf_p.freeze) room_in = 0;
        /* the room: diffusion, then the network */
        if (room || sf_p.freeze) {
            int32_t x = room_in >> 1, o[4], s;
            for (k = 0; k < 4u; k++) {            /* all-pass, g = 0.6 */
                uint32_t pos = sf_ap_pos[k];
                int32_t dly = sf_ap_buf[k][pos], y = dly - ((x * 19660) >> 15);
                sf_ap_buf[k][pos] = sf_s16(x + ((y * 19660) >> 15));
                sf_ap_pos[k] = pos + 1u >= SF_AP_LEN[k] ? 0u : pos + 1u;
                x = y;
            }
            for (k = 0; k < 4u; k++) o[k] = sf_fdn_buf[sf_fdn_off[k] + sf_fdn_pos[k]] * 2;   /* (the lines hold half: headroom) */
            for (k = 0; k < 4u; k++) {            /* each line darkens a little (damping) */
                sf_fdn_lp[k] += ((o[k] - sf_fdn_lp[k]) * damp) >> 15;
                o[k] = sf_fdn_lp[k];
            }
            s = (o[0] + o[1] + o[2] + o[3]) >> 1;  /* Householder: o - (sum / 2) */
            for (k = 0; k < 4u; k++) {
                int32_t y = (((o[k] - s) * fb) >> 15) + x;
                sf_fdn_buf[sf_fdn_off[k] + sf_fdn_pos[k]] = sf_s16(y >> 1);   /* (a loud, bright room clipped here: crackle) */
                if (++sf_fdn_pos[k] >= SF_FDN_LEN[k]) sf_fdn_pos[k] = 0;
            }
            wl += o[0] + o[2];
            wr += o[1] + o[3];
        }
        /* WIND: band-passed noise, wandering, swelling with the music */
        if (wind_lvl) {
            int32_t lvl = (wind_lvl * (7000 + sf_clamp(sf_env_follow, 0, 25000))) >> 15;
            for (k = 0; k < 2u; k++) {
                int32_t n = sf_noise(), hi;
                if ((i & 15u) == 0u) {            /* the gusts wander, once a block */
                    sf_wind_walk[k] += sf_rand_a() >> 20;
                    sf_wind_f[k] = 1800 + ((sf_sin(sf_wind_walk[k] << 14) + 32768) >> 4);
                }
                sf_wind_lp[k] += (n - sf_wind_lp[k]) >> 3;
                sf_wind_lo[k] += (sf_wind_f[k] * sf_wind_bd[k]) >> 15;
                hi = sf_wind_lp[k] - sf_wind_lo[k] - ((9000 * sf_wind_bd[k]) >> 15);
                sf_wind_bd[k] += (sf_wind_f[k] * hi) >> 15;
                sf_wind_bd[k] = sf_clamp(sf_wind_bd[k], -40000, 40000);
                if (k == 0u) wl += (sf_wind_bd[k] * lvl) >> 15;
                else wr += (sf_wind_bd[k] * lvl) >> 15;
            }
        }
        out[2u * i] = (int32_t)(((int64_t)(l + wl) * sf_form_gain) >> 15);
        out[2u * i + 1u] = (int32_t)(((int64_t)(r + wr) * sf_form_gain) >> 15);
    }
}

/* the master: low-pass (THAW / AVALANCHE), the gentle high shelf, DC, the limiter, a soft clip */
static void sf_master_render(int32_t *out)
{
    uint32_t i, c;
    int32_t peak = 0, f = sf_master_lpf;
    for (i = 0; i < SF_BLK; i++)
        for (c = 0; c < 2u; c++) {
            int32_t x = out[2u * i + c], a;
            if (f < 30000) {
                int32_t hi;
                sf_mlo[c] += (f * sf_mbd[c]) >> 15;
                hi = x - sf_mlo[c] - ((26000 * sf_mbd[c]) >> 15);
                sf_mbd[c] += (f * hi) >> 15;
                sf_mbd[c] = sf_clamp(sf_mbd[c], -200000, 200000);
                sf_mlo[c] = sf_clamp(sf_mlo[c], -200000, 200000);
                x = sf_mlo[c];
            }
            /* (64-bit products: a loud mix runs well past full scale before the limiter, and at 65,867 the DC
             * filter's 32-bit product wrapped round, flipping the wave's sign: a crackle) */
            sf_shelf_lp[c] += (int32_t)(((int64_t)(x - sf_shelf_lp[c]) * 21000) >> 15);   /* ~7 kHz */
            x -= (int32_t)(((int64_t)(x - sf_shelf_lp[c]) * 6500) >> 15);                 /* the highs above it ~2 dB down */
            sf_dc_y[c] = x - sf_dc_x[c] + (int32_t)(((int64_t)sf_dc_y[c] * 32604 + 16384) >> 15);   /* (rounded: no creeping offset) */
            sf_dc_x[c] = x;
            x = sf_dc_y[c];
            a = x < 0 ? -x : x;
            if (a > peak) peak = a;
            out[2u * i + c] = x;
        }
    /* the limiter: a block's peak against 26000 (-2 dBFS); fast down, slow up. It looks one block (16 samples)
     * ahead: the block played is the one before, and its gain glides down to what the coming block needs, so a
     * peak never meets a sudden step in the gain (that step was a crackle on loud, limited passages) */
    if (peak > sf_lim_env) sf_lim_env = peak;
    else sf_lim_env -= (sf_lim_env >> 9) + 1;
    {
        static int32_t held[2u * SF_BLK];
        int32_t vol = (int32_t)sf_p.volume * sf_p.volume * 2 + (sf_p.volume == 127u ? 509 : 0);   /* (127: exactly 1) */
        int32_t g = sf_lim_env > 26000 ? (int32_t)((26000u * 32767u) / (uint32_t)sf_lim_env) : 32767;
        int32_t g0 = sf_lim_gain, dg;
        if (g > g0) g = g0 + ((g - g0) >> 4);   /* up: slowly */
        dg = (g - g0) / (int32_t)SF_BLK;
        for (i = 0; i < SF_BLK; i++) {
            g0 += dg;
            for (c = 0; c < 2u; c++) {
                int32_t now = out[2u * i + c];
                int32_t x = (int32_t)(((int64_t)held[2u * i + c] * g0) >> 15), ax;
                held[2u * i + c] = now;
                ax = x < 0 ? -x : x;
                if (ax > 24000) {                 /* soft knee above -2.7 dBFS */
                    int32_t over = ax - 24000;
                    if (over > 32767) over = 32767;
                    ax = 24000 + over - ((over * over) >> 15) / 2;
                    if (ax > 32000) ax = 32000;
                    x = x < 0 ? -ax : ax;
                }
                if ((uint32_t)ax > sf_peak_meter) sf_peak_meter = (uint32_t)ax;
                out[2u * i + c] = (int32_t)(((int64_t)x * vol) >> 15);
            }
        }
        sf_lim_gain = g;
    }
}
