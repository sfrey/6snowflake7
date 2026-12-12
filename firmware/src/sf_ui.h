/* SPDX-License-Identifier: GPL-3.0-only */
/* 6 Snowflake 7 screens: the flake under the microscope, the Habit Pad (Nakaya's diagram), the knob bar.
 *
 *   y   0..21   the top bar: the page, and where the song is (or a message)
 *   y  22..199  the flake (or the Habit Pad, or the gallery)
 *   y 200..239  the four knobs: name above, value below
 *
 * Colours: night navy, ice white, pale cyan, one warm amber for "this one". High contrast, nothing flashes. */
#pragma once
#include <stdint.h>

#define C_BG    RGB(8, 14, 36)
#define C_BAR   RGB(14, 24, 56)
#define C_ICE   RGB(236, 246, 255)
#define C_CYAN  RGB(150, 214, 255)
#define C_SLATE RGB(70, 96, 140)
#define C_MUTED RGB(150, 166, 196)
#define C_AMBER RGB(255, 190, 92)

#define SF_FY0 22u
#define SF_FY1 200u
#define SF_FCX 120
#define SF_FCY 111

/* the visible cells of the flake, laid out once */
typedef struct { uint8_t x, y, sector; uint8_t dist; uint16_t w; } sf_cell_t;
#define SF_NCELLS (3u * SF_GR * (SF_GR + 1u) + 1u)
static sf_cell_t sf_cells[SF_NCELLS] SF_POOL;
static uint32_t sf_ncells;

static void sf_ui_layout(void)
{
    int32_t q, r;
    sf_ncells = 0;
    for (r = -SF_GR; r <= SF_GR; r++)
        for (q = -SF_GR; q <= SF_GR; q++) {
            int32_t y = -q - r, X, Y, best = -1, bd = -0x7FFFFFFF, k;
            uint16_t w;
            static const int32_t DX[6] = {1000, 500, -500, -1000, -500, 500}, DY[6] = {0, 866, 866, 0, -866, -866};
            if (sf_iabs(y) > SF_GR) continue;
            w = sf_canon[(uint32_t)((r + SF_GR) * SF_GD + (q + SF_GR))];
            if (w == 0xFFFFu || sf_ncells >= SF_NCELLS) continue;
            X = 2 * q + r;                         /* twice the pixel x, in cells */
            Y = r * 1732 / 1000;                   /* twice the pixel y (down) */
            for (k = 0; k < 6; k++) {              /* the nearest of the six arm directions, clockwise from east */
                int32_t d = X * DX[k] + Y * DY[k];
                if (d > bd) { bd = d; best = k; }
            }
            sf_cells[sf_ncells].x = (uint8_t)(SF_FCX + (X * 29) / 20);
            sf_cells[sf_ncells].y = (uint8_t)(SF_FCY + (r * 251) / 100);
            sf_cells[sf_ncells].sector = (uint8_t)best;
            sf_cells[sf_ncells].dist = (uint8_t)sf_wx[w];
            sf_cells[sf_ncells].w = w;
            sf_ncells++;
        }
}

/* ice colours from the centre (old) to the tips (new) */
static const uint16_t SF_ICE_RAMP[8] = {
    RGB(250, 252, 255), RGB(226, 242, 255), RGB(200, 230, 255), RGB(176, 216, 252),
    RGB(150, 200, 246), RGB(128, 184, 240), RGB(110, 168, 232), RGB(96, 152, 224)};
static const uint16_t SF_DIM_RAMP[8] = {
    RGB(120, 140, 176), RGB(110, 132, 170), RGB(100, 124, 164), RGB(92, 116, 158),
    RGB(84, 108, 152), RGB(76, 100, 146), RGB(70, 94, 140), RGB(64, 88, 134)};

/* the flake: until = draw cells frozen by this step (growth), arm/radius = the glowing part (-1: none) */
static void sf_draw_flake(uint32_t until, int32_t arm, int32_t radius, uint32_t played_arms)
{
    uint32_t y0, i;
    uint32_t tmax = sf_flake.step ? sf_flake.step : 1u;
    for (y0 = SF_FY0; y0 < SF_FY1; y0 += 60u) {
        uint32_t h = SF_FY1 - y0 < 60u ? SF_FY1 - y0 : 60u;
        cv_begin(240, h, C_BG);
        for (i = 0; i < sf_ncells; i++) {
            const sf_cell_t *c = &sf_cells[i];
            uint16_t t = sf_flake.frz[c->w], col;
            int32_t yy;
            uint32_t shade;
            if (t == SF_NOFREEZE || t > until) continue;
            yy = (int32_t)c->y - (int32_t)y0;
            if (yy < -2 || yy > (int32_t)h + 1) continue;
            shade = (uint32_t)t * 8u / (tmax + 1u);
            if (shade > 7u) shade = 7u;
            if (arm < 0) col = SF_ICE_RAMP[shade];
            else if ((int32_t)c->sector == arm && (int32_t)c->dist <= radius) col = c->dist + 2 >= radius ? C_AMBER : C_ICE;
            else if (played_arms >> c->sector & 1u) col = SF_ICE_RAMP[shade];
            else col = SF_DIM_RAMP[shade];
            cv_rect((int32_t)c->x - 1, yy - 1, 3, 3, col);
        }
        cv_blit(0, y0);
    }
}

/* the Habit Pad: temperature across (0 to -30 C), humidity up */
static const uint16_t SF_NK_COL[NK_COUNT] = {
    RGB(64, 104, 190), RGB(52, 150, 176), RGB(36, 78, 128), RGB(150, 196, 246), RGB(214, 236, 255), RGB(96, 128, 204)};

static void sf_draw_habit(uint32_t t32, uint32_t h32)
{
    uint32_t y0, t, hh;
    for (y0 = SF_FY0; y0 < SF_FY1; y0 += 60u) {
        uint32_t h = SF_FY1 - y0 < 60u ? SF_FY1 - y0 : 60u;
        int32_t oy = -(int32_t)y0;
        cv_begin(240, h, C_BG);
        for (t = 0; t < 32u; t++)
            for (hh = 0; hh < 32u; hh++) {
                int32_t x = 24 + (int32_t)t * 6, y = 186 - (int32_t)hh * 5 + oy;
                uint32_t nk = sf_nakaya(t, hh);
                uint16_t col = SF_NK_COL[nk];
                if (t == t32 && hh == h32) col = C_AMBER;
                cv_rect(x, y, 6, 5, col);
            }
        /* the marker: a ring around the chosen cell */
        {
            int32_t x = 24 + (int32_t)t32 * 6, y = 186 - (int32_t)h32 * 5 + oy;
            cv_rect(x - 2, y - 2, 10, 1, C_ICE); cv_rect(x - 2, y + 6, 10, 1, C_ICE);
            cv_rect(x - 2, y - 2, 1, 9, C_ICE); cv_rect(x + 7, y - 2, 1, 9, C_ICE);
        }
        cv_text(30, 34 + oy, &FONT_S, "PLATE", C_BG);
        cv_text(64, 44 + oy, &FONT_S, "NEEDLE", C_BG);
        cv_text(64, 150 + oy, &FONT_S, "COLUMN", C_ICE);
        cv_text(124, 44 + oy, &FONT_S, "FERN", C_BG);
        cv_text(124, 104 + oy, &FONT_S, "STAR", C_BG);
        cv_text(160, 160 + oy, &FONT_S, "SECTOR", C_ICE);
        cv_blit(0, y0);
    }
}

/* text helpers */
static void sf_cat(char *d, const char *s, uint32_t cap)
{
    uint32_t n = 0;
    while (d[n] && n + 1u < cap) n++;
    while (*s && n + 1u < cap) d[n++] = *s++;
    d[n] = 0;
}
static void sf_utoa(char *d, uint32_t v)
{
    char t[12];
    uint32_t n = 0, i = 0;
    do { t[n++] = (char)('0' + v % 10u); v /= 10u; } while (v && n < 11u);
    while (n) d[i++] = t[--n];
    d[i] = 0;
}

/* the battery, at the right of the top bar: -1 not read (nothing drawn), 0..3 bars, 4 = on USB power */
#ifndef SF_BATT_INIT
#define SF_BATT_INIT -1                          /* (host previews: -DSF_BATT_INIT=2) */
#endif
static int8_t sf_batt = SF_BATT_INIT;
#define SF_BATT_W 22                             /* what it takes from the bar's right end */
static void sf_draw_batt(void)
{
    int32_t x = 215, y = 6, k;
    uint16_t c = sf_batt == 4 ? C_CYAN : sf_batt == 0 ? C_AMBER : C_MUTED;
    cv_rect(x, y, 17, 1, c); cv_rect(x, y + 10, 17, 1, c);
    cv_rect(x, y, 1, 11, c); cv_rect(x + 16, y, 1, 11, c);
    cv_rect(x + 17, y + 3, 2, 5, c);             /* the nub */
    for (k = 0; k < 3; k++)
        if (sf_batt == 4 || k < sf_batt) cv_rect(x + 2 + k * 5, y + 2, 4, 7, c);
}
static void sf_draw_bar(const char *left, const char *right, uint16_t lc)
{
    int32_t rx = 234 - (sf_batt >= 0 ? SF_BATT_W : 0);
    cv_begin(240, 22, C_BAR);
    cv_text(6, 3, &FONT_S, left, lc);
    cv_text(rx - text_w(&FONT_S, right), 3, &FONT_S, right, C_MUTED);
    if (sf_batt >= 0) sf_draw_batt();
    cv_blit(0, 0);
}

static void sf_draw_knobs(const char *const lbl[4], char val[4][12], int32_t touched)
{
    uint32_t k;
    cv_begin(240, 40, C_BAR);
    for (k = 0; k < 4u; k++) {
        int32_t x = (int32_t)k * 60, w;
        uint16_t c = (int32_t)k == touched ? C_AMBER : C_ICE;
        w = text_w(&FONT_S, lbl[k]);
        cv_text(x + (60 - w) / 2, 2, &FONT_S, lbl[k], C_MUTED);
        w = text_w(&FONT_S, val[k]);
        cv_text(x + (60 - w) / 2, 21, &FONT_S, val[k], c);
        if (k) cv_rect(x, 6, 1, 28, C_SLATE);
    }
    cv_blit(0, 200);
}

/* the boot splash: one hexagon nucleates and grows six arms (any key skips it) */
static void sf_draw_splash_frame(uint32_t f)  /* f = 0..15 */
{
    uint32_t y0, k;
    static const int32_t DX[6] = {1000, 500, -500, -1000, -500, 500}, DY[6] = {0, 866, 866, 0, -866, -866};
    for (y0 = 0; y0 < 240u; y0 += 60u) {
        int32_t oy = -(int32_t)y0;
        cv_begin(240, 60, C_BG);
        cv_rect(116, 106 + oy, 9, 9, C_ICE);
        for (k = 0; k < 6u; k++) {
            int32_t len = (int32_t)f * 5, x1 = 120 + DX[k] * len / 1000, y1 = 110 + DY[k] * len / 1000 + oy, b;
            cv_line(120, 110 + oy, x1, y1, C_ICE);
            for (b = 1; b * 14 < len; b++) {        /* side branches at 60 degrees */
                int32_t bx = 120 + DX[k] * b * 14 / 1000, by = 110 + DY[k] * b * 14 / 1000 + oy, bl = (len - b * 14) / 3;
                uint32_t k1 = (k + 1u) % 6u, k2 = (k + 5u) % 6u;
                cv_line(bx, by, bx + DX[k1] * bl / 1000, by + DY[k1] * bl / 1000, C_CYAN);
                cv_line(bx, by, bx + DX[k2] * bl / 1000, by + DY[k2] * bl / 1000, C_CYAN);
            }
        }
        if (y0 == 180u) {                         /* the name, 6 (a snowflake) 7 */
            uint16_t c = f > 6u ? C_ICE : C_SLATE;
            int32_t w6 = text_w(&FONT_L, "6");
            cv_text(120 - 22 - w6, 12, &FONT_L, "6", c);
            cv_text(120 + 22, 12, &FONT_L, "7", c);
            for (k = 0; k < 6u; k++) {
                int32_t cx = 120, cy = 28, x1 = cx + DX[k] * 13 / 1000, y1 = cy + DY[k] * 13 / 1000;
                int32_t bx = cx + DX[k] * 8 / 1000, by = cy + DY[k] * 8 / 1000;
                uint32_t k1 = (k + 1u) % 6u, k2 = (k + 5u) % 6u;
                cv_line(cx, cy, x1, y1, c);
                cv_line(bx, by, bx + DX[k1] * 4 / 1000, by + DY[k1] * 4 / 1000, c);
                cv_line(bx, by, bx + DX[k2] * 4 / 1000, by + DY[k2] * 4 / 1000, c);
            }
            {   /* the version, under the name */
                static const char ver[] = APP_VER " BETA";   /* (no V: it is not right after the name) */
                cv_text(120 - text_w(&FONT_S, ver) / 2, 44, &FONT_S, ver, f > 6u ? C_MUTED : C_SLATE);
            }
        }
        cv_blit(0, y0);
    }
}
