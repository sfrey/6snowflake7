/* SPDX-License-Identifier: GPL-3.0-only */
/* 6 Snowflake 7 songs: a grown snowflake read as a score, and the sequencer that plays it.
 *
 * A song has six sections, one per arm of the flake: SEED, PLATE, ARM, BRANCH, FACET, SUBLIME. The arm's profile
 * (how wide it is along its length) becomes the melody's contour and rhythm; its side branches become sparkling
 * ornaments; a flake that is mostly solid plate plays slower and fuller, a lacy one lighter. Like the six arms
 * of a crystal, the sections are copies of one motif, each turned: transposed to follow the chords (rotation),
 * turned upside down in BRANCH (a mirror), lifted an octave in FACET. The last arm thins into air.
 *
 * A song is fully described by a flake code (form, scale, key, temperature, humidity, seed): the same code grows
 * the same flake and plays the same song, here, in the browser, anywhere. sf_code_text() spells it as
 * "ABC-DEFG" (Crockford base 32).
 *
 * The composer runs in the main loop (sf_compose); the sequencer runs in the audio interrupt (sf_seq_block). They
 * share two score buffers: the composer only ever writes the one the audio is not playing.
 */
#pragma once
#include <stdint.h>
#include "sf_dsp.h"
#include "sf_grow.h"

typedef uint64_t sf_code_t;                     /* a flake code: 34 bits (sf_code_make) */

enum { FM_LULLABY, FM_GLACIAL, FM_POP, FM_FLURRY, FM_AURORA, FM_BLIZZARD, FM_COUNT };
enum { MD_IONIAN, MD_DORIAN, MD_LYDIAN, MD_AEOLIAN, MD_MIXO, MD_COUNT };
enum { DS_NONE, DS_BRUSH, DS_SPARSE, DS_POP, DS_FLURRY, DS_BLIZZARD };
enum { BS_DRONE, BS_HALF, BS_PULSE, BS_SYNC };
enum { PS_HOLD, PS_STAB };
enum { SP_BRANCH, SP_PHASE, SP_RARE };

typedef struct {
    const char *name, *abbr;
    uint8_t bpm_lo, bpm_hi;
    uint8_t bars;                                /* bars per section (arm) */
    uint8_t chord_bars;                          /* bars per chord */
    uint8_t modes[2];
    uint8_t kit;
    uint8_t drum, bass, pad, spark;
    uint8_t density;                             /* lead onsets, 0..100 */
    uint8_t max_len;                             /* the longest lead note, steps */
    uint8_t swing;                               /* 0..40: % of a sixteenth the off-beats lag */
    uint16_t onsets;                             /* where in a bar the lead may start a note (bit = step) */
    uint8_t lead_oct;                            /* the lead's register: MIDI octave of the key's tonic */
    uint8_t intensity[6];                        /* per section: 0 none .. 3 peak (drums, layers) */
    uint8_t patch;                               /* the preset that suits it */
    uint16_t gain;                               /* loudness trim, Q15: every form about as loud as the others */
} sf_form_t;

static const sf_form_t SF_FORMS[FM_COUNT] = {
    {"LULLABY", "LULL", 64, 76, 4, 1, {MD_IONIAN, MD_LYDIAN}, KIT_HUSH, DS_BRUSH, BS_HALF, PS_HOLD, SP_BRANCH,
     62, 8, 28, 0x5555, 5, {0, 1, 2, 2, 2, 1}, 0, 38000},
    {"GLACIAL", "GLAC", 54, 66, 8, 2, {MD_LYDIAN, MD_DORIAN}, KIT_CRACKLE, DS_SPARSE, BS_DRONE, PS_HOLD, SP_RARE,
     45, 12, 0, 0x1111, 5, {0, 1, 1, 2, 2, 1}, 1, 36500},
    {"CRYSTAL POP", "POP", 100, 116, 8, 1, {MD_IONIAN, MD_MIXO}, KIT_CRUNCH, DS_POP, BS_SYNC, PS_STAB, SP_BRANCH,
     72, 6, 12, 0x4D49, 5, {0, 1, 2, 2, 3, 1}, 2, 29500},
    {"FLURRY", "FLUR", 108, 124, 8, 2, {MD_DORIAN, MD_LYDIAN}, KIT_LAKE, DS_FLURRY, BS_PULSE, PS_HOLD, SP_PHASE,
     62, 4, 0, 0x5555, 5, {0, 1, 2, 3, 3, 1}, 3, 32767},
    {"AURORA", "AURA", 58, 64, 8, 2, {MD_LYDIAN, MD_AEOLIAN}, KIT_CRACKLE, DS_NONE, BS_DRONE, PS_HOLD, SP_RARE,
     38, 16, 0, 0x1111, 5, {0, 1, 1, 2, 2, 1}, 4, 32767},
    {"BLIZZARD", "BLIZ", 120, 136, 8, 1, {MD_AEOLIAN, MD_DORIAN}, KIT_AVALANCHE, DS_BLIZZARD, BS_PULSE, PS_HOLD, SP_BRANCH,
     66, 6, 0, 0x5D5D, 5, {0, 2, 2, 3, 3, 1}, 5, 23500},
};

static const char *const SF_SEC_NAMES[6] = {"SEED", "PLATE", "ARM", "BRANCH", "FACET", "SUBLIME"};
static const char *const SF_MODE_NAMES[MD_COUNT] = {"MAJOR", "DORIAN", "LYDIAN", "MINOR", "MIXOLYD"};
static const uint8_t SF_MODES[MD_COUNT][7] = {
    {0, 2, 4, 5, 7, 9, 11}, {0, 2, 3, 5, 7, 9, 10}, {0, 2, 4, 6, 7, 9, 11}, {0, 2, 3, 5, 7, 8, 10}, {0, 2, 4, 5, 7, 9, 10}};
/* chord progressions (scale degrees), four per mode */
static const uint8_t SF_PROGS[MD_COUNT][4][4] = {
    {{0, 4, 5, 3}, {0, 5, 3, 4}, {5, 3, 0, 4}, {0, 3, 5, 4}},
    {{0, 3, 0, 3}, {0, 6, 3, 0}, {0, 2, 3, 6}, {0, 6, 2, 3}},
    {{0, 1, 0, 4}, {0, 1, 5, 3}, {0, 4, 1, 0}, {5, 1, 0, 4}},
    {{0, 5, 2, 6}, {0, 6, 5, 6}, {0, 3, 5, 6}, {5, 6, 0, 0}},
    {{0, 6, 3, 0}, {0, 3, 6, 3}, {0, 4, 6, 3}, {3, 6, 0, 0}}};
static const char *const SF_NOTE_NAMES[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};

/* drum patterns: kick, snare, hat, perc masks over 16 steps */
static const uint16_t SF_DRUMPAT[6][4] = {
    {0, 0, 0, 0},
    {0x0101, 0x1010, 0x1111, 0x0000},           /* BRUSH: kick 1 & 3, brush 2 & 4, soft quarters */
    {0x0001, 0x0000, 0x0000, 0x0420},           /* SPARSE: a low crack, a few ticks */
    {0x0941, 0x1010, 0x5555, 0x8000},           /* POP */
    {0x0901, 0x1010, 0xFFFF, 0x2424},           /* FLURRY: icicle sixteenths, pew on 2 and 4 */
    {0x1111, 0x1010, 0x5555, 0x0000},           /* BLIZZARD: four on the floor */
};

#define SF_NSEC 6u
#define SF_MAXBARS 8u
#define SF_STEPS (SF_NSEC * SF_MAXBARS * 16u)
enum { TR_LEAD = 1, TR_PAD = 2, TR_BASS = 4, TR_DRUM = 8, TR_SPARK = 16, TR_CHOIR = 32 };

typedef struct {
    sf_code_t code;
    uint8_t form, key, mode, bpm, bars, chord_bars, kit, swing;
    uint16_t nsteps;
    uint8_t lead[SF_STEPS], lead_len[SF_STEPS];
    uint8_t bass[SF_STEPS], bass_len[SF_STEPS];
    uint8_t spark[SF_STEPS];
    uint8_t drum[SF_STEPS];                      /* bit d: drum d (DR_...); bit 7: accent */
    uint8_t chord[SF_NSEC * SF_MAXBARS][4];      /* MIDI notes of the bar's chord (root, 3rd, 5th, colour) */
    uint8_t chord_new[SF_NSEC * SF_MAXBARS];
    uint8_t sec_mask[SF_NSEC];
    uint8_t sec_vowel[SF_NSEC];                  /* the choir's vowel, 0..127 */
    uint8_t habit_name;                          /* the flake's Nakaya habit (sf_nakaya) */
} sf_score_t;

static sf_score_t sf_scores[2] SF_POOL;

/* ------------------------------------------------------------------------------------------------ codes */

/* code: scale 2 (bits 32..33) | form 3 | key 4 | temp 5 | humid 5 | seed 15. The low 32 bits are the flake and its
 * melody (the composer's dice come from them); the scale only colours them, so one flake can be heard in all four */
static sf_code_t sf_code_make(uint32_t form, uint32_t scale, uint32_t key, uint32_t temp32, uint32_t humid32, uint32_t seed)
{
    return (sf_code_t)(scale & 3u) << 32 |
           (uint32_t)((form % FM_COUNT) << 29 | (key % 12u) << 25 | (temp32 & 31u) << 20 | (humid32 & 31u) << 15 | (seed & 0x7FFFu));
}
#define SF_CODE_LO(c) ((uint32_t)(c))
#define SF_CODE_SCALE(c) ((uint32_t)((c) >> 32) & 3u)
#define SF_CODE_FORM(c) ((SF_CODE_LO(c) >> 29) % FM_COUNT)
#define SF_CODE_KEY(c) (((SF_CODE_LO(c) >> 25) & 15u) % 12u)
#define SF_CODE_TEMP(c) ((SF_CODE_LO(c) >> 20) & 31u)
#define SF_CODE_HUMID(c) ((SF_CODE_LO(c) >> 15) & 31u)
#define SF_CODE_SEED(c) (SF_CODE_LO(c) & 0x7FFFu)
/* the same flake with another form, key or seed (its scale and weather kept) */
#define SF_CODE_WITH(c, form, key, seed) sf_code_make((form), SF_CODE_SCALE(c), (key), SF_CODE_TEMP(c), SF_CODE_HUMID(c), (seed))
#define SF_NSCALES 4u
static const uint8_t SF_SCALE_MODE[SF_NSCALES] = {MD_IONIAN, MD_LYDIAN, MD_DORIAN, MD_AEOLIAN};   /* bright .. dark */
static const char *const SF_SCALE_NAMES[SF_NSCALES] = {"MAJOR", "LYDIAN", "DORIAN", "MINOR"};

static const char SF_B32[] = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";
/* the code as text, "ABC-DEFG", one idea per place: A the form and its scale (form x 4 + scale: 0..3 Lullaby in major,
 * Lydian, Dorian, minor; 4..7 Glacial; .. Q Blizzard minor), B the key (0 = C .. B = B), C the temperature and D the
 * humidity (0..31 each), EFG the seed (15 bits) */
static void sf_code_text(sf_code_t code, char *s)
{
    uint32_t seed = SF_CODE_SEED(code);
    s[0] = SF_B32[SF_CODE_FORM(code) * SF_NSCALES + SF_CODE_SCALE(code)]; s[1] = SF_B32[SF_CODE_KEY(code)]; s[2] = SF_B32[SF_CODE_TEMP(code)];
    s[3] = '-';
    s[4] = SF_B32[SF_CODE_HUMID(code)]; s[5] = SF_B32[seed >> 10]; s[6] = SF_B32[(seed >> 5) & 31u]; s[7] = SF_B32[seed & 31u];
    s[8] = 0;
}
static int sf_code_parse(const char *s, sf_code_t *code)
{
    uint32_t d[7], n = 0;
    for (; *s && n < 7u; s++) {
        char ch = *s;
        uint32_t v;
        if (ch == '-' || ch == ' ') continue;
        if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 32);
        if (ch == 'O') ch = '0';
        if (ch == 'I' || ch == 'L') ch = '1';
        for (v = 0; v < 32u && SF_B32[v] != ch; v++) {}
        if (v == 32u) return -1;
        d[n++] = v;
    }
    if (n != 7u || d[0] >= FM_COUNT * SF_NSCALES || d[1] >= 12u) return -1;   /* (no such form or key: not a code) */
    *code = sf_code_make(d[0] / SF_NSCALES, d[0] % SF_NSCALES, d[1], d[2], d[3], d[4] << 10 | d[5] << 5 | d[6]);
    return 0;
}

/* one place of the code at a time (the FM-1's CODE page): its value, how many it has, and the code with it changed */
static const uint8_t SF_CODE_PLACES[7] = {FM_COUNT * SF_NSCALES, 12, 32, 32, 32, 32, 32};
static uint32_t sf_code_digit(sf_code_t code, uint32_t place)
{
    uint32_t seed = SF_CODE_SEED(code);
    switch (place) {
    case 0: return SF_CODE_FORM(code) * SF_NSCALES + SF_CODE_SCALE(code);
    case 1: return SF_CODE_KEY(code);
    case 2: return SF_CODE_TEMP(code);
    case 3: return SF_CODE_HUMID(code);
    case 4: return seed >> 10;
    case 5: return (seed >> 5) & 31u;
    default: return seed & 31u;
    }
}
static sf_code_t sf_code_set_digit(sf_code_t code, uint32_t place, uint32_t v)
{
    uint32_t d[7], i;
    for (i = 0; i < 7u; i++) d[i] = sf_code_digit(code, i);
    d[place % 7u] = v % SF_CODE_PLACES[place % 7u];
    return sf_code_make(d[0] / SF_NSCALES, d[0] % SF_NSCALES, d[1], d[2], d[3], d[4] << 10 | d[5] << 5 | d[6]);
}

/* ------------------------------------------------------------------------------------------------ Nakaya */

/* Ukichiro Nakaya's diagram (1936): the crystal's habit from the temperature and the humidity.
 * temp 0..31 = 0 .. -30 C, humid 0..31 = dry .. supersaturated */
enum { NK_PLATE, NK_NEEDLE, NK_COLUMN, NK_STAR, NK_FERN, NK_SECTOR, NK_COUNT };
static const char *const SF_NAKAYA_NAMES[NK_COUNT] = {"PLATE", "NEEDLE", "COLUMN", "STAR", "FERN", "SECTOR"};
static uint32_t sf_nakaya(uint32_t t, uint32_t h)
{
    if (t < 4u) return NK_PLATE;
    if (t < 10u) return h > 16u ? NK_NEEDLE : NK_COLUMN;
    if (t < 22u) return h > 24u ? NK_FERN : h > 12u ? NK_STAR : NK_SECTOR;
    return h > 18u ? NK_SECTOR : NK_COLUMN;
}

/* Reiter's growth parameters for a temperature, a humidity and a seed (Q16) */
static void sf_growth_params(uint32_t t, uint32_t h, uint32_t seed, int32_t *alpha, int32_t *beta, int32_t *gamma)
{
    /* dendrites peak near -15 C (t ~ 16) and with humidity; plates when warm or very cold, or dry */
    int32_t bump = 16 - (int32_t)(t > 16u ? t - 16u : 16u - t);           /* 0 .. 16 */
    int32_t b, g, hum = (int32_t)h;                                      /* 0 .. 31 */
    if (bump < 0) bump = 0;
    b = 63900 - (bump * (19700 + hum * 600)) / 16;                       /* 0.975 (plates) .. ~0.40 (dendrites) */
    g = 13 + ((31 - hum) * (31 - hum) * 1365) / 961;                     /* 0.0002 .. 0.021 */
    if (t >= 4u && t < 10u && h > 16u) { b = 24000; g = 7; }             /* needles: thin spikes */
    b += (int32_t)(seed % 41u) * 50 - 1000;                              /* each seed its own flake */
    g = g * (24 + (int32_t)((seed >> 6) % 17u)) / 32;
    if (g < 4) g = 4;
    *alpha = 65536 - 6000 + (int32_t)((seed >> 11) % 13u) * 1000;
    *beta = sf_clamp(b, 20000, 64000);
    *gamma = g;
}

/* ------------------------------------------------------------------------------------------------ composer */

static uint32_t sf_crng;
static uint32_t sf_cr(void)
{
    uint32_t x = sf_crng;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    sf_crng = x;
    return x;
}
static uint32_t sf_crn(uint32_t n) { return n ? (sf_cr() >> 8) % n : 0u; }

/* a scale degree (any integer) -> MIDI note */
static int32_t sf_deg_note(uint32_t key, uint32_t mode, int32_t base_oct, int32_t deg)
{
    int32_t o = 0;
    while (deg < 0) { deg += 7; o--; }
    while (deg >= 7) { deg -= 7; o++; }
    return 12 * (base_oct + o + 1) + (int32_t)key + SF_MODES[mode][deg];
}

typedef struct { int8_t deg[32]; uint8_t len[32]; uint8_t on[32]; } sf_motif_t;

/* two bars of melody from the arm's profile: wide parts climb, narrow parts fall; strong beats sit on chord tones */
static void sf_make_motif(sf_motif_t *m, const sf_form_t *F, const uint8_t *prof, uint32_t density)
{
    int32_t prev = 2, i, last = -1;
    for (i = 0; i < 32; i++) { m->on[i] = 0; m->len[i] = 0; m->deg[i] = 0; }
    for (i = 0; i < 32; i++) {
        uint32_t in_bar = (uint32_t)i & 15u, p = prof[i >> 1], prob;
        int32_t t;
        if (!(F->onsets >> in_bar & 1u)) continue;
        prob = density * (p + 6u) / 10u;
        if (prob > 95u) prob = 95u;
        if (i != 0 && sf_crn(100) >= prob) continue;
        t = (int32_t)p - 3 + 2;                   /* -1 .. 6 above the chord root */
        if ((i & 7) == 0) {                       /* a strong beat: the nearest chord tone */
            static const int8_t CT[8] = {0, 0, 2, 2, 4, 4, 4, 7};
            t = CT[sf_clamp(t, 0, 7)];
        }
        if (t - prev > 3) t = prev + 3;          /* singable leaps */
        if (prev - t > 3) t = prev - 3;
        m->on[i] = 1;
        m->deg[i] = (int8_t)t;
        if (last >= 0) m->len[last] = (uint8_t)sf_clamp(i - last, 1, F->max_len);
        last = i;
        prev = t;
    }
    if (last >= 0) m->len[last] = (uint8_t)sf_clamp(32 - last, 1, F->max_len);
}

static void sf_compose(sf_score_t *sc, sf_code_t code, const sf_flake_t *fl)
{
    const sf_form_t *F = &SF_FORMS[SF_CODE_FORM(code)];
    uint32_t key = SF_CODE_KEY(code);
    uint32_t sec, bar, s, i, prog_i, bars, nbars, spb;
    sf_motif_t mot, ans;
    uint8_t prof[16], rprof[16];
    const uint8_t *prog;

    sf_crng = 0x6A09E667u ^ (SF_CODE_LO(code) * 2654435761u);
    if (!sf_crng) sf_crng = 1u;
    for (i = 0; i < 8u; i++) sf_cr();

    sc->code = code;
    sc->form = (uint8_t)SF_CODE_FORM(code);
    sc->key = (uint8_t)key;
    (void)sf_crn(2);                             /* (once the form chose its mode here: the dice stay in step) */
    sc->mode = SF_SCALE_MODE[SF_CODE_SCALE(code)];
    sc->kit = F->kit;
    sc->swing = F->swing;
    sc->habit_name = (uint8_t)sf_nakaya(SF_CODE_TEMP(code), SF_CODE_HUMID(code));
    /* a dense, solid flake plays a little faster; a lacy one slower */
    sc->bpm = (uint8_t)(F->bpm_lo + (uint32_t)(F->bpm_hi - F->bpm_lo) * fl->density / 100u);
    bars = F->bars;
    sc->bars = (uint8_t)bars;
    sc->chord_bars = F->chord_bars;
    if (fl->plate > 40u && F->chord_bars == 1u && bars >= 8u) sc->chord_bars = 2;   /* plates: slower harmony */
    nbars = SF_NSEC * bars;
    sc->nsteps = (uint16_t)(nbars * 16u);
    spb = 16u;
    prog_i = sf_crn(4);
    prog = SF_PROGS[sc->mode][prog_i];
    for (i = 0; i < 16u; i++) { prof[i] = fl->prof[i]; rprof[i] = fl->prof[15u - i]; }
    for (i = 0; i < SF_STEPS; i++) {
        sc->lead[i] = sc->lead_len[i] = sc->bass[i] = sc->bass_len[i] = sc->spark[i] = sc->drum[i] = 0;
    }

    /* the harmony: a chord per chord_bars, the progression turned per section */
    for (bar = 0; bar < nbars; bar++) {
        uint32_t sb = bar % bars, ci = (sb / sc->chord_bars) & 3u, deg, k;
        int32_t root;
        sec = bar / bars;
        if (sec == 3u) ci = 3u - ci;              /* BRANCH: the mirror */
        if (sec == 4u) ci = (ci + 2u) & 3u;       /* FACET: a lift */
        deg = prog[ci];
        if (sec == 5u && sb + sc->chord_bars >= bars) deg = 0;   /* SUBLIME ends at home */
        root = sf_deg_note(key, sc->mode, 3, (int32_t)deg);
        sc->chord[bar][0] = (uint8_t)root;
        sc->chord[bar][1] = (uint8_t)sf_deg_note(key, sc->mode, 3, (int32_t)deg + 2);
        sc->chord[bar][2] = (uint8_t)sf_deg_note(key, sc->mode, 3, (int32_t)deg + 4);
        k = (F->bass == BS_DRONE) ? 6u : 7u;      /* colour: a 7th for the slow forms, an added 9th otherwise */
        sc->chord[bar][3] = (uint8_t)sf_deg_note(key, sc->mode, 3, (int32_t)deg + (int32_t)k + (k == 7u ? 1 : 0));
        sc->chord_new[bar] = (uint8_t)(bar == 0u || (sb % sc->chord_bars) == 0u);
    }

    /* the motif and its answer (the arm read from the tip back) */
    sf_make_motif(&mot, F, prof, F->density);
    sf_make_motif(&ans, F, rprof, F->density);

    for (sec = 0; sec < SF_NSEC; sec++) {
        uint32_t inten = F->intensity[sec];
        sc->sec_mask[sec] = TR_PAD | TR_CHOIR;
        if (sec >= 1u) sc->sec_mask[sec] |= TR_LEAD | TR_BASS;
        if (sec == 0u) sc->sec_mask[sec] |= TR_BASS;
        if (inten >= 1u && F->drum != DS_NONE) sc->sec_mask[sec] |= TR_DRUM;
        if (sec >= 2u && sec <= 4u) sc->sec_mask[sec] |= TR_SPARK;
        if (F->spark == SP_RARE) sc->sec_mask[sec] |= TR_SPARK;
        sc->sec_vowel[sec] = (uint8_t)(sec == 4u ? 110u : sec == 3u ? 70u : sec == 2u ? 40u : 10u);
        for (bar = 0; bar < bars; bar++) {
            uint32_t gbar = sec * bars + bar, unit = bar / 2u, nunits = bars / 2u;
            uint32_t half = bar & 1u, cad = (bar + 2u >= bars);
            const sf_motif_t *m = (sec == 2u && unit >= nunits / 2u && nunits > 1u) || (sec == 4u && (unit & 1u)) ? &ans : &mot;
            int32_t root_deg = 0, oct = F->lead_oct, inv = (sec == 3u) ? -1 : 1, shift = 0;
            /* the chord's degree: find it back from the chord root */
            {
                uint32_t d;
                for (d = 0; d < 7u; d++)
                    if ((uint32_t)((sc->chord[gbar][0] - key + 120u) % 12u) == SF_MODES[sc->mode][d]) { root_deg = (int32_t)d; break; }
            }
            if (sec == 4u && unit == 0u) shift = 7;          /* FACET opens an octave up */
            /* ---- lead */
            for (s = 0; s < 16u; s++) {
                uint32_t mi = half * 16u + s, st = gbar * spb + s;
                int32_t deg, note;
                uint32_t len;
                if (!m->on[mi]) continue;
                if (sec == 0u && !(cad && half == 1u && s < 8u)) continue;    /* SEED: only a hint at its end */
                if (sec == 5u && (unit >= 1u && (half == 1u || s >= 8u))) continue;   /* SUBLIME: fragments */
                deg = root_deg + inv * m->deg[mi] + shift;
                if ((unit & 1u) && (s & 3u) && sf_crn(100) < 35u) deg += sf_crn(2) ? 1 : -1;   /* a repeat: neighbour tones */
                if ((unit & 1u) && half == 1u && s == 0u && sf_crn(3) == 0u) deg += 2;             /* ... and a lifted answer */
                if (inv < 0) deg += 4;            /* the mirror hangs from the fifth */
                len = m->len[mi];
                if (cad && half == 1u && s + len >= 16u) {   /* a cadence: land on the chord root, and stay */
                    deg = root_deg + shift + (deg > root_deg + shift + 3 ? 7 : 0);
                    len = 16u - s + (sec == 5u ? 8u : 0u);
                }
                note = sf_deg_note(key, sc->mode, oct, deg);
                while (note > 91) note -= 12;
                while (note < 55) note += 12;
                sc->lead[st] = (uint8_t)note;
                sc->lead_len[st] = (uint8_t)(len > 24u ? 24u : len);
            }
            if (sec == 5u && bar + 1u == bars) {   /* the last bar: the tonic, held */
                uint32_t st0 = gbar * spb, z;
                for (z = 0; z < 16u; z++) { sc->lead[st0 + z] = 0; sc->lead_len[st0 + z] = 0; }
                sc->lead[st0] = (uint8_t)sf_deg_note(key, sc->mode, oct, 0);
                sc->lead_len[st0] = 16;
            }
            /* ---- bass */
            {
                uint32_t r = sc->chord[gbar][0] % 12u, bn = 36u + r + key * 0u, fifth;
                if (bn < 36u + 0u) bn += 12u;
                fifth = sc->chord[gbar][2] % 12u + 36u;
                if (fifth < bn) fifth += 12u;
                switch (F->bass) {
                case BS_DRONE:
                    if (sc->chord_new[gbar]) { sc->bass[gbar * spb] = (uint8_t)bn; sc->bass_len[gbar * spb] = (uint8_t)(16u * sc->chord_bars); }
                    break;
                case BS_HALF:
                    sc->bass[gbar * spb] = (uint8_t)bn; sc->bass_len[gbar * spb] = 8;
                    sc->bass[gbar * spb + 8u] = (uint8_t)(sf_crn(3) ? fifth : bn); sc->bass_len[gbar * spb + 8u] = 7;
                    break;
                case BS_PULSE:
                    for (s = 0; s < 16u; s += 2u) {
                        sc->bass[gbar * spb + s] = (uint8_t)(s == 14u && sf_crn(2) ? bn + 12u : bn);
                        sc->bass_len[gbar * spb + s] = 2;
                    }
                    break;
                default: {
                    static const uint8_t SY[5] = {0, 3, 6, 10, 12}, SL[5] = {3, 3, 4, 2, 4};
                    for (s = 0; s < 5u; s++) {
                        sc->bass[gbar * spb + SY[s]] = (uint8_t)(s == 3u ? fifth : bn);
                        sc->bass_len[gbar * spb + SY[s]] = SL[s];
                    }
                }
                }
            }
            /* ---- sparkle: ornaments where the arm branches */
            {
                uint32_t c0 = sc->chord[gbar][0] + 24u, c1 = sc->chord[gbar][1] + 24u, c2 = sc->chord[gbar][2] + 24u;
                uint32_t tones[4] = {c0, c1, c2, c0 + 12u};
                if (F->spark == SP_PHASE) {       /* two loops, 12 and 16 steps long, drifting against each other */
                    for (s = 0; s < 16u; s++) {
                        uint32_t t12 = (gbar * 16u + s) % 12u;
                        if ((t12 % 3u) == 0u) sc->spark[gbar * spb + s] = (uint8_t)tones[(t12 / 3u) & 3u];
                    }
                } else if (F->spark == SP_BRANCH) {
                    for (i = 1; i < 15u; i++) {
                        uint32_t at;
                        if (!(fl->branch >> i & 1u)) continue;
                        if (((i >> 3) & 1u) != half) continue;
                        at = (i & 7u) * 2u;
                        if (at + 3u >= 16u) continue;
                        sc->spark[gbar * spb + at] = (uint8_t)tones[0];
                        sc->spark[gbar * spb + at + 1u] = (uint8_t)tones[1];
                        sc->spark[gbar * spb + at + 2u] = (uint8_t)tones[2];
                        if (i & 1u) sc->spark[gbar * spb + at + 3u] = (uint8_t)tones[3];
                    }
                } else if (bar == 0u && sec >= 1u) {      /* RARE: a glint at each new arm */
                    sc->spark[gbar * spb] = (uint8_t)tones[2];
                    sc->spark[gbar * spb + 3u] = (uint8_t)tones[3];
                }
            }
            /* ---- drums */
            if (F->drum != DS_NONE && inten) {
                const uint16_t *pat = SF_DRUMPAT[F->drum];
                uint32_t fill = (bar + 1u == bars) && sec >= 1u && sec <= 4u && inten >= 2u;
                for (s = 0; s < 16u; s++) {
                    uint8_t d = 0;
                    if (pat[0] >> s & 1u) d |= 1u << DR_KICK;
                    if (inten >= 2u && (pat[1] >> s & 1u)) d |= 1u << DR_SNARE;
                    if (pat[2] >> s & 1u) d |= 1u << DR_HAT;
                    if (pat[3] >> s & 1u) d |= 1u << DR_PERC;
                    if (inten == 1u) d &= (uint8_t)((1u << DR_HAT) | (1u << DR_PERC) | (F->drum == DS_BRUSH ? 1u << DR_KICK : 0u));
                    if (inten == 1u && (s & 1u)) d &= (uint8_t)~(1u << DR_HAT);
                    if (inten >= 3u && (s & 1u) && sf_crn(4) == 0u) d |= 1u << DR_HAT;
                    if (F->drum == DS_SPARSE) {   /* the ambient ice: a few random ticks and creaks */
                        d = 0;
                        if (s == 0u && (bar & 1u) == 0u) d |= 1u << DR_KICK;
                        if (sf_crn(16) == 0u) d |= 1u << DR_PERC;
                        if (inten >= 2u && sf_crn(20) == 0u) d |= 1u << DR_HAT;
                    }
                    if (fill && s >= 12u) {
                        d &= (uint8_t)~(1u << DR_HAT);
                        if (F->drum == DS_BLIZZARD || F->drum == DS_POP) d |= (s & 1u) ? 1u << DR_PERC : 1u << DR_SNARE;
                        else if (s == 12u || s == 14u) d |= 1u << DR_PERC;
                    }
                    if (bar == 0u && s == 0u && inten >= 3u) d |= 1u << DR_CRASH;
                    if ((s & 3u) == 0u) d |= 0x80u;   /* accent on the beat */
                    sc->drum[gbar * spb + s] = d;
                }
            }
        }
    }
    /* the end: one last crash in the loud forms, as the last arm melts */
    if (F->drum == DS_BLIZZARD || F->drum == DS_POP)
        sc->drum[(nbars - bars) * spb] |= 1u << DR_CRASH;
}

/* ------------------------------------------------------------------------------------------------ sequencer */

/* the main loop's requests to the sequencer (one writer each) */
static volatile uint8_t sf_seq_req;             /* 1 play the other score, 2 stop, 3 play the current from the top,
                                                   4 take the other score but stay stopped */
static volatile uint8_t sf_seq_cur;             /* the score the audio plays (audio writes) */
static volatile uint8_t sf_seq_playing;         /* (audio writes) */
static volatile uint8_t sf_seq_ended;           /* (audio sets, main clears): the song reached its end */
static volatile uint16_t sf_seq_step;           /* (audio writes) */
static volatile uint8_t sf_bpm_over;            /* main: 0 = the score's tempo */
static volatile uint8_t sf_kit_over;            /* main: 0 = the form's kit, 1..6 */
static volatile uint8_t sf_hb[4];               /* main: the habits for lead, pad, spark, bass */
static volatile uint8_t sf_flurry_hold, sf_aval_req;   /* main: FLURRY held; AVALANCHE asked */
static volatile uint32_t sf_live_lit;           /* audio: MIDI notes sounding in the song (for the key LEDs), bit = note - 53 */
static int32_t sf_seq_acc;                      /* Q8 samples until the next step */
static uint32_t sf_seq_steplen;                 /* Q8 samples per step */
static uint32_t sf_aval_step;                   /* steps of AVALANCHE left */
static uint32_t sf_flurry_i;

/* the live notes and the arpeggiator, from the main loop through a ring */
typedef struct { uint8_t on, note, vel, pad; } sf_ev_t;
static sf_ev_t sf_evq[64];
static volatile uint32_t sf_evq_w, sf_evq_r;
static void sf_live_note(uint32_t on, uint32_t note, uint32_t vel)
{
    uint32_t w = sf_evq_w;
    if (w - sf_evq_r >= 64u) return;
    sf_evq[w & 63u].on = (uint8_t)on;
    sf_evq[w & 63u].note = (uint8_t)note;
    sf_evq[w & 63u].vel = (uint8_t)vel;
    __asm__ volatile("" ::: "memory");
    sf_evq_w = w + 1u;
}
static volatile uint8_t sf_arp_on, sf_arp_rate, sf_arp_shape, sf_arp_oct;
static uint8_t sf_arp_notes[16], sf_arp_n;
static uint32_t sf_arp_acc, sf_arp_i;

static uint32_t sf_step_blocks(uint32_t steps)
{
    return (steps * (sf_seq_steplen >> 8)) / SF_BLK;
}

static void sf_seq_set_tempo(const sf_score_t *sc)
{
    uint32_t bpm = sf_bpm_over ? sf_bpm_over : sc->bpm;
    if (bpm < 40u) bpm = 40u;
    sf_seq_steplen = (44100u * 60u * 256u / 4u) / bpm;
    {   /* KOCH follows the tempo: an eighth, or a quarter when it fits */
        uint32_t q = (sf_seq_steplen >> 8) * 4u;
        sf_koch_T = q < 32000u ? q : q / 2u;
    }
}

static void sf_seq_step_play(const sf_score_t *sc, uint32_t st)
{
    uint32_t bar = st / 16u, sec = bar / sc->bars, s = st & 15u;
    uint32_t mask = sc->sec_mask[sec < SF_NSEC ? sec : SF_NSEC - 1u];
    uint32_t kit = sf_kit_over ? (uint32_t)sf_kit_over - 1u : sc->kit;
    if (s == 0u) {
        sf_vowel_q15 = (int32_t)sc->sec_vowel[sec % SF_NSEC] * 258;
        if (sc->chord_new[bar]) {
            uint32_t k, len = sf_step_blocks(16u * sc->chord_bars) + 40u;
            if (mask & TR_PAD) {
                uint32_t pad_len = SF_FORMS[sc->form].pad == PS_STAB ? sf_step_blocks(3) : len;
                for (k = 0; k < 4u; k++) {
                    uint32_t n = sc->chord[bar][k] + 12u;
                    if (k == 3u && sec < 2u) continue;
                    sf_note_on(LY_PAD, sf_hb[1], n, 70u + (k == 0u ? 10u : 0u), pad_len, 12u + k * 14u);
                }
            }
            if ((mask & TR_CHOIR) && sf_p.lvl_choir) {
                sf_note_on(LY_CHOIR, HB_CHOIR, sc->chord[bar][1] + 12u, 80u, len, 20u);
                sf_note_on(LY_CHOIR, HB_CHOIR, sc->chord[bar][2] + 12u, 74u, len, 44u);
            }
        }
        if (SF_FORMS[sc->form].pad == PS_STAB && (mask & TR_PAD) && !sc->chord_new[bar]) {
            uint32_t k;
            for (k = 0; k < 3u; k++) sf_note_on(LY_PAD, sf_hb[1], sc->chord[bar][k] + 12u, 64u, sf_step_blocks(3), 16u + k * 16u);
        }
    }
    if (SF_FORMS[sc->form].pad == PS_STAB && (mask & TR_PAD) && (s == 6u || s == 10u)) {
        uint32_t k;
        for (k = 0; k < 3u; k++) sf_note_on(LY_PAD, sf_hb[1], sc->chord[bar][k] + 12u, 56u, sf_step_blocks(2), 16u + k * 16u);
    }
    if ((mask & TR_LEAD) && sc->lead[st])
        sf_note_on(LY_LEAD, sf_hb[0], sc->lead[st], 92u + (s == 0u ? 14u : 0u) - (sf_rand_a() >> 29),
                   sf_step_blocks(sc->lead_len[st]), 30u);
    if ((mask & TR_BASS) && sc->bass[st]) {
        if (st < (uint32_t)sc->bars * 16u) {   /* the SEED arm: a soft bass on the beat and the half, held (the arm's
                                                * boost made a pulsed bass the loudest thing in it, a buzz on a small speaker) */
            if ((s & 7u) == 0u) sf_note_on(LY_BASS, sf_hb[3], sc->bass[st], 56u, sf_step_blocks(sc->bass_len[st] > 8u ? sc->bass_len[st] : 8u), 32u);
        } else
            sf_note_on(LY_BASS, sf_hb[3], sc->bass[st], 100u, sf_step_blocks(sc->bass_len[st]), 32u);
    }
    if ((mask & TR_SPARK) && sc->spark[st])
        sf_note_on(LY_SPARK, sf_hb[2], sc->spark[st], 60u + (sf_rand_a() >> 28), sf_step_blocks(3), 8u + (sf_rand_a() >> 27));
    if ((mask & TR_DRUM) && sc->drum[st] && !sf_p.hush) {
        uint32_t d, acc = sc->drum[st] & 0x80u ? 112u : 84u;
        for (d = 0; d < DR_N; d++)
            if (sc->drum[st] >> d & 1u) sf_drum_hit(kit, d, d == DR_HAT ? acc - 20u - (sf_rand_a() >> 28) : acc);
    }
    /* AVALANCHE: eight bars that build, then a crash and quiet */
    if (sf_aval_step) {
        uint32_t left = sf_aval_step--, prog = 128u - (left > 128u ? 128u : left);
        if (left > 16u) {
            if ((s & 1u) == 0u || prog > 64u) sf_drum_hit(KIT_AVALANCHE, DR_HAT, 40u + prog / 2u);
            if ((s & 3u) == 0u) sf_drum_hit(KIT_AVALANCHE, DR_KICK, 70u + prog / 4u);
            if (prog > 96u && (s & 1u)) sf_drum_hit(KIT_AVALANCHE, DR_PERC, 60u + prog / 4u);
            sf_master_lpf = 9000 + (int32_t)prog * 170;
        } else if (left == 16u) {
            sf_drum_hit(KIT_AVALANCHE, DR_CRASH, 127u);
            sf_drum_hit(KIT_AVALANCHE, DR_KICK, 127u);
            sf_master_lpf = 32767;
        }
    }
    /* FLURRY (held): icicles tumbling over the chord */
    if (sf_flurry_hold) {
        static const uint8_t UP[8] = {0, 1, 2, 3, 2, 3, 1, 2};
        uint32_t n = sc->chord[bar][UP[sf_flurry_i & 7u] % 3u] + 24u + 12u * ((sf_flurry_i >> 3) & 1u);
        if (UP[sf_flurry_i & 7u] == 3u) n = sc->chord[bar][0] + 48u;
        sf_note_on(LY_SPARK, HB_STELLAR, n, 70u, sf_step_blocks(2), (sf_flurry_i * 13u) & 63u);
        sf_flurry_i++;
    }
}

/* once a block, in the audio interrupt */
static void sf_seq_block(void)
{
    const sf_score_t *sc;
    uint8_t req = sf_seq_req;
    if (req) {
        sf_seq_req = 0;
        if (req == 2u) {
            sf_seq_playing = 0;
            sf_release_layer(LY_COUNT);
        } else if (req == 4u) {
            sf_seq_cur = (uint8_t)(sf_seq_cur ^ 1u);
            if (sf_seq_playing) { sf_seq_playing = 0; sf_release_layer(LY_COUNT); }
            sf_seq_step = 0;
        } else {
            if (req == 1u) sf_seq_cur = (uint8_t)(sf_seq_cur ^ 1u);
            sf_release_layer(LY_COUNT);
            sf_seq_step = 0;
            sf_seq_acc = 0;
            sf_seq_playing = 1;
            sf_seq_ended = 0;
            sf_aval_step = 0;
            sf_master_lpf = 32767;
        }
    }
    if (sf_aval_req) { sf_aval_req = 0; sf_aval_step = 8u * 16u + 16u; }
    sc = &sf_scores[sf_seq_cur];
    sf_seq_set_tempo(sc);
    {   /* the form's loudness; the SEED arm a few dB up (halfway to the next arm), eased in and out */
        static const uint16_t SEED_BOOST[FM_COUNT] = {6150, 6350, 7500, 5980, 4500, 6760};   /* Q12: x1.50 .. x1.83 */
        static int32_t boost = 4096;
        int32_t want = 4096, g;
        if (sf_seq_playing && sc->bars && sf_seq_step < (uint32_t)sc->bars * 16u) want = SEED_BOOST[sc->form % FM_COUNT];
        boost += (want - boost) / 256 + (want > boost ? 1 : want < boost ? -1 : 0);   /* ~0.1 s */
        g = (int32_t)(((int64_t)SF_FORMS[sc->form % FM_COUNT].gain * boost) >> 12);
        sf_form_gain = g;
    }
    if (!sf_seq_playing) {
        /* stopped: the flurry and the avalanche still play over the last chord */
        if (sf_flurry_hold || sf_aval_step) {
            sf_seq_acc -= (int32_t)(SF_BLK << 8);
            if (sf_seq_acc <= 0) {
                uint32_t keep = sf_seq_step;
                sf_seq_acc += (int32_t)sf_seq_steplen;
                if (sf_flurry_hold) {
                    uint32_t bar = keep / 16u;
                    static const uint8_t UP[4] = {0, 1, 2, 1};
                    sf_note_on(LY_SPARK, HB_STELLAR, sc->chord[bar][UP[sf_flurry_i & 3u]] + 24u + 12u * ((sf_flurry_i >> 2) & 1u),
                               70u, sf_step_blocks(2), (sf_flurry_i * 13u) & 63u);
                    sf_flurry_i++;
                }
                if (sf_aval_step) sf_aval_step--;
            }
        }
        return;
    }
    sf_seq_acc -= (int32_t)(SF_BLK << 8);
    while (sf_seq_acc <= 0) {
        uint32_t st = sf_seq_step, swing;
        if (st >= sc->nsteps) {
            sf_seq_playing = 0;
            sf_seq_ended = 1;
            return;
        }
        sf_seq_step_play(sc, st);
        sf_seq_step = (uint16_t)(st + 1u);
        /* swing: the off-beat sixteenths come late, the on-beats early by the same */
        swing = ((sf_seq_steplen >> 8) * sc->swing) / 100u;
        sf_seq_acc += (int32_t)sf_seq_steplen + ((st & 1u) ? -(int32_t)(swing << 8) : (int32_t)(swing << 8));
    }
}

/* the live notes and the arpeggiator (FLURRY page), once a block */
static void sf_live_block(void)
{
    while (sf_evq_r != sf_evq_w) {
        sf_ev_t e = sf_evq[sf_evq_r & 63u];
        sf_evq_r++;
        if (sf_arp_on) {
            uint32_t i, j;
            if (e.on) {
                if (sf_arp_n < 16u) {
                    for (i = 0; i < sf_arp_n && sf_arp_notes[i] < e.note; i++) {}
                    for (j = sf_arp_n; j > i; j--) sf_arp_notes[j] = sf_arp_notes[j - 1u];
                    sf_arp_notes[i] = e.note;
                    sf_arp_n++;
                    if (sf_arp_n == 1u) { sf_arp_acc = 0; sf_arp_i = 0; }
                }
            } else {
                for (i = 0; i < sf_arp_n; i++)
                    if (sf_arp_notes[i] == e.note) {
                        for (j = i; j + 1u < sf_arp_n; j++) sf_arp_notes[j] = sf_arp_notes[j + 1u];
                        sf_arp_n--;
                        break;
                    }
            }
        } else if (e.on) {
            sf_note_on(LY_LIVE, sf_p.live_habit, e.note, e.vel, 0, 32);
        } else {
            sf_note_off_layer(LY_LIVE, e.note);
        }
    }
    if (!sf_arp_on) { sf_arp_n = 0; return; }
    if (!sf_arp_n) return;
    {
        static const uint8_t DIV[4] = {4, 2, 1, 3};       /* sixteenths per arp note: 1/4, 1/8, 1/16, dotted 1/8 */
        uint32_t per = (sf_seq_steplen >> 8) * DIV[sf_arp_rate & 3u];
        if (sf_arp_acc > SF_BLK) { sf_arp_acc -= SF_BLK; return; }
        sf_arp_acc += per;
        {
            uint32_t octs = 1u + (sf_arp_oct % 3u), total = sf_arp_n * octs, i = sf_arp_i % total, idx = i, n;
            switch (sf_arp_shape % 3u) {
            case 1: idx = total - 1u - i; break;                      /* DOWN */
            case 2: {                                                 /* KOCH: up two, back one: 0 1 2 1 2 3 2 3 4 ... */
                uint32_t k = sf_arp_i % (total * 3u);
                idx = (k / 3u) + (k % 3u == 2u ? 0u : k % 3u);
                if (idx >= total) idx = total - 1u;
                break;
            }
            default: break;                                           /* UP */
            }
            n = sf_arp_notes[idx % sf_arp_n] + 12u * (idx / sf_arp_n);
            sf_note_on(LY_LIVE, sf_p.live_habit, n, 96u, (per * 3u / 4u) / SF_BLK + 1u, 32u);
            sf_arp_i++;
        }
    }
}
