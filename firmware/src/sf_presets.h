/* SPDX-License-Identifier: GPL-3.0-only */
/* 6 Snowflake 7 sound presets. A preset is the instrument (habits, envelope, pedals, mix); a song form is the music. */
#pragma once
#include <stdint.h>

typedef struct {
    char name[12];
    uint8_t temp, humid, grow, snow;             /* HOME (SNOW is also on WEATHER II) */
    uint8_t rime, hexad, koch, lake;             /* WEATHER I */
    uint8_t cave, wind, decay, pad0;             /* WEATHER II (with snow) */
    uint8_t hb_lead, hb_pad, hb_spark, hb_bass;  /* VOICE */
    uint8_t atk, dec, sus, rel;                  /* ENV (what you play) */
    uint8_t vib, vib_rate, spin, twinkle;        /* SHIMMER */
    uint8_t lvl_lead, lvl_pad, lvl_bass, lvl_drum; /* MIX */
    uint8_t form;                                /* the form it suits */
} sf_patch_t;

#define SF_NPRESETS 12u
static const sf_patch_t SF_PRESETS[SF_NPRESETS] = {
    /*  name          temp hum grow snow  rime hex koch lake  cave wind dec   lead        pad      spark       bass      atk dec sus rel  vib rt spin tw  lead pad bass drum form */
    {"MUSIC BOX",     8, 70, 10, 70,      0, 20, 30, 0,       20, 10, 70, 0, HB_PLATE, HB_FERN, HB_STELLAR, HB_GLACIER, 4, 76, 0, 66, 20, 50, 30, 20, 100, 72, 84, 70, FM_LULLABY},
    {"FIRST FROST",  36, 88, 60, 90,      0, 50, 40, 0,       40, 30, 96, 0, HB_NEEDLE, HB_FERN, HB_PLATE, HB_GLACIER, 40, 90, 110, 80, 30, 40, 50, 50, 92, 80, 86, 60, FM_GLACIAL},
    {"ICE POP",      64, 60, 6, 50,       10, 10, 40, 0,      40, 0, 60, 0, HB_STELLAR, HB_PLATE, HB_PLATE, HB_COLUMN, 2, 70, 0, 56, 16, 60, 20, 10, 100, 66, 96, 90, FM_POP},
    {"SQUALL",       72, 76, 12, 50,      0, 20, 50, 40,      50, 10, 66, 0, HB_COLUMN, HB_PLATE, HB_STELLAR, HB_GLACIER, 2, 66, 0, 56, 10, 50, 40, 30, 96, 60, 90, 84, FM_FLURRY},
    {"NORTH LIGHT",  48, 104, 90, 96,     0, 70, 30, 0,       30, 40, 108, 0, HB_CHOIR, HB_FERN, HB_NEEDLE, HB_GLACIER, 60, 90, 110, 90, 18, 36, 70, 60, 90, 84, 84, 40, FM_AURORA},
    {"WHITEOUT",    100, 40, 8, 64,       20, 40, 50, 20,     60, 50, 80, 0, HB_STELLAR, HB_FERN, HB_STELLAR, HB_GLACIER, 2, 70, 60, 60, 10, 60, 30, 20, 96, 70, 100, 96, FM_BLIZZARD},
    {"LAKE SONG",    60, 50, 16, 60,      0, 10, 30, 90,      20, 20, 70, 0, HB_COLUMN, HB_FERN, HB_NEEDLE, HB_GLACIER, 2, 70, 0, 60, 10, 50, 40, 20, 96, 66, 90, 84, FM_FLURRY},
    {"HOARFROST",   120, 96, 40, 70,      60, 30, 40, 0,      30, 20, 80, 0, HB_STELLAR, HB_FERN, HB_PLATE, HB_GLACIER, 10, 80, 40, 70, 20, 50, 60, 90, 96, 72, 84, 60, FM_GLACIAL},
    {"SNOW CHOIR",   20, 80, 50, 90,      0, 40, 20, 0,       20, 30, 100, 0, HB_CHOIR, HB_CHOIR, HB_PLATE, HB_GLACIER, 50, 90, 110, 90, 22, 40, 50, 40, 90, 70, 80, 40, FM_AURORA},
    {"GLASS HARP",   80, 64, 30, 70,      0, 30, 50, 0,       70, 0, 84, 0, HB_NEEDLE, HB_NEEDLE, HB_STELLAR, HB_COLUMN, 30, 84, 100, 76, 26, 46, 40, 40, 96, 64, 80, 60, FM_LULLABY},
    {"POLAR NIGHT", 116, 30, 20, 100,     10, 20, 40, 30,     20, 70, 110, 0, HB_COLUMN, HB_FERN, HB_NEEDLE, HB_GLACIER, 6, 80, 40, 80, 20, 30, 30, 20, 90, 80, 100, 70, FM_GLACIAL},
    {"BENTLEY",      60, 72, 24, 70,      6, 26, 36, 10,      40, 16, 76, 0, HB_PLATE, HB_FERN, HB_STELLAR, HB_GLACIER, 4, 76, 30, 66, 20, 50, 36, 30, 100, 72, 88, 72, FM_POP},
};
