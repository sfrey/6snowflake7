/* SPDX-License-Identifier: GPL-3.0-only */
/* 6 Snowflake 7: snowflake growth (Reiter's hexagonal cellular automaton, integers only).
 *
 * C. A. Reiter, "A local cellular model for snow crystal growth", Chaos, Solitons & Fractals 23 (2005).
 * Each cell of a hexagonal grid holds an amount of water s. A cell is "receptive" when it is frozen (s >= 1)
 * or touches a frozen cell. Receptive cells gain gamma each step and keep their water; the water of the other
 * cells diffuses (alpha). The border is held at the background vapour beta. Three numbers, many shapes:
 * plates, stars, ferns.
 *
 * A snowflake has twelve symmetries (six rotations, each mirrored), and so does this automaton when it starts
 * from one frozen cell, so only one twelfth of the grid is computed: the cells with cube coordinates
 * x >= y >= z and x + z >= 0 (the "wedge"). Every other cell is a mirror image of one of them.
 *
 * What it gives the rest of the firmware:
 *   sf_grow_init()          once at boot: the wedge, the neighbour table, the screen layout
 *   sf_grow_begin(...)      a new flake from its growth parameters
 *   sf_grow_steps(n)        n steps; returns 1 when the flake is done (it touches the edge, or the step limit)
 *   sf_flake                the result: when each wedge cell froze, and the arm profile the song is read from
 */
#pragma once
#include <stdint.h>

#ifndef SF_POOL
#define SF_POOL
#endif

#define SF_GR 30                                /* the grid's radius in cells */
#define SF_GD (2 * SF_GR + 1)                   /* the axial array's side */
#define SF_GCELLS (SF_GD * SF_GD)
#define SF_WMAX 300                             /* wedge cells: (R+1)(R+2)/2-ish, with room */
#define SF_ONE 65536                            /* Q16: 1.0 water */
#define SF_NOFREEZE 0xFFFFu
#define SF_GROW_MAX_STEPS 6000u

typedef struct {
    /* the wedge, computed */
    int32_t s[SF_WMAX], s2[SF_WMAX];            /* water, Q16 */
    uint16_t frz[SF_WMAX];                      /* the step the cell froze at, SF_NOFREEZE: not frozen */
    uint8_t rec[SF_WMAX];
    /* growth parameters (Q16) */
    int32_t alpha, beta, gamma;
    uint32_t step;
    uint8_t done;
    /* the result */
    uint8_t maxd;                               /* the farthest frozen distance from the centre */
    uint8_t width[SF_GR + 1];                   /* frozen wedge cells at each distance */
    uint8_t prof[16];                           /* the arm profile, resampled to 16 points, 0..7 */
    uint16_t branch;                            /* bit i: profile point i is a side branch (a local widening) */
    uint8_t plate;                              /* 0..100: how much of the flake is a solid plate */
    uint8_t density;                            /* 0..100: frozen share of the wedge within maxd */
    uint8_t tip_diag;                           /* 1: the arms point at the corners (diagonals), 0: at the sides */
    uint16_t nfrozen;
} sf_flake_t;

static sf_flake_t sf_flake;

/* the wedge's geometry (fixed) */
static uint16_t sf_wn;                          /* wedge cells */
static int8_t sf_wx[SF_WMAX], sf_wz[SF_WMAX];   /* cube x and z of each (y = -x - z) */
static uint16_t sf_wnb[SF_WMAX][6];             /* the wedge index of each neighbour; 0xFFFF: the border */
static uint8_t sf_wnb_n[SF_WMAX];               /* how many neighbours are inside */
/* the full grid -> its wedge cell (0xFFFF: outside the hexagon) */
static uint16_t sf_canon[SF_GCELLS] SF_POOL;

static inline int32_t sf_iabs(int32_t v) { return v < 0 ? -v : v; }

/* the wedge image of cube (x, y, z): sort descending, or the negated triple sorted, whichever is in the wedge */
static void sf_cube_canon(int32_t x, int32_t y, int32_t z, int32_t *cx, int32_t *cz)
{
    int32_t a = x, b = y, c = z, t;
    if (a < b) { t = a; a = b; b = t; }
    if (b < c) { t = b; b = c; c = t; }
    if (a < b) { t = a; a = b; b = t; }
    if (a + c < 0) {                            /* -(a,b,c) reversed: (-c, -b, -a), also sorted */
        t = -c; c = -a; a = t; b = -b;
    }
    *cx = a;
    *cz = c;
}

static int32_t sf_wedge_find(int32_t x, int32_t z)
{
    uint32_t i;
    for (i = 0; i < sf_wn; i++)
        if (sf_wx[i] == x && sf_wz[i] == z) return (int32_t)i;
    return -1;
}

static void sf_grow_init(void)
{
    static const int8_t DQ[6] = {1, -1, 0, 0, 1, -1}, DR[6] = {0, 0, 1, -1, -1, 1};
    int32_t q, r, x, z, i, k;
    sf_wn = 0;
    /* wedge cells, in order of distance */
    for (x = 0; x <= SF_GR; x++)
        for (z = -x; z <= 0; z++) {
            int32_t y = -x - z;
            if (x >= y && y >= z && x + z >= 0 && sf_wn < SF_WMAX) {
                sf_wx[sf_wn] = (int8_t)x;
                sf_wz[sf_wn] = (int8_t)z;
                sf_wn++;
            }
        }
    for (i = 0; i < (int32_t)sf_wn; i++) {
        uint32_t n = 0;
        for (k = 0; k < 6; k++) {
            int32_t nq = sf_wx[i] + DQ[k], nr = sf_wz[i] + DR[k], ny = -nq - nr, cx, cz, j;
            if (sf_iabs(nq) > SF_GR || sf_iabs(nr) > SF_GR || sf_iabs(ny) > SF_GR) {
                sf_wnb[i][k] = 0xFFFFu;
                continue;
            }
            sf_cube_canon(nq, ny, nr, &cx, &cz);
            j = sf_wedge_find(cx, cz);
            sf_wnb[i][k] = j < 0 ? 0xFFFFu : (uint16_t)j;
            n++;
        }
        sf_wnb_n[i] = (uint8_t)n;
    }
    for (r = -SF_GR; r <= SF_GR; r++)
        for (q = -SF_GR; q <= SF_GR; q++) {
            int32_t y = -q - r, cx, cz, j;
            uint32_t at = (uint32_t)((r + SF_GR) * SF_GD + (q + SF_GR));
            if (sf_iabs(y) > SF_GR) { sf_canon[at] = 0xFFFFu; continue; }
            sf_cube_canon(q, y, r, &cx, &cz);
            j = sf_wedge_find(cx, cz);
            sf_canon[at] = j < 0 ? 0xFFFFu : (uint16_t)j;
        }
}

/* a new flake: alpha, beta, gamma in Q16 */
static void sf_grow_begin(int32_t alpha, int32_t beta, int32_t gamma)
{
    uint32_t i;
    sf_flake.alpha = alpha;
    sf_flake.beta = beta;
    sf_flake.gamma = gamma;
    for (i = 0; i < sf_wn; i++) {
        sf_flake.s[i] = beta;
        sf_flake.frz[i] = SF_NOFREEZE;
    }
    sf_flake.s[0] = SF_ONE;                     /* the seed: cell 0 is the centre */
    sf_flake.frz[0] = 0;
    sf_flake.step = 0;
    sf_flake.done = 0;
    sf_flake.maxd = 0;
    sf_flake.nfrozen = 1;
}

static void sf_grow_measure(void);

/* n steps of growth; 1 = finished */
static int sf_grow_steps(uint32_t n)
{
    sf_flake_t *f = &sf_flake;
    uint32_t i, k;
    if (f->done) return 1;
    while (n--) {
        /* receptive: frozen, or a neighbour frozen */
        for (i = 0; i < sf_wn; i++) {
            uint8_t r = f->s[i] >= SF_ONE;
            if (!r)
                for (k = 0; k < 6; k++) {
                    uint16_t j = sf_wnb[i][k];
                    if (j != 0xFFFFu && f->s[j] >= SF_ONE) { r = 1; break; }
                }
            f->rec[i] = r;
        }
        /* diffusion of the non-receptive water; receptive cells keep theirs and gain gamma */
        for (i = 0; i < sf_wn; i++) {
            int32_t u = f->rec[i] ? 0 : f->s[i], sum = 0, nv;
            for (k = 0; k < 6; k++) {
                uint16_t j = sf_wnb[i][k];
                sum += j == 0xFFFFu ? f->beta : (f->rec[j] ? 0 : f->s[j]);
            }
            /* u + alpha/2 (mean - u) = u + alpha (sum - 6u) / 12 */
            nv = u + (int32_t)(((int64_t)f->alpha * (sum - 6 * u)) >> 16) / 12;   /* (int64 multiply only) */
            if (f->rec[i]) nv += f->s[i] + f->gamma;
            f->s2[i] = nv;
        }
        f->step++;
        for (i = 0; i < sf_wn; i++) {
            f->s[i] = f->s2[i];
            if (f->s[i] >= SF_ONE && f->frz[i] == SF_NOFREEZE) {
                f->frz[i] = (uint16_t)(f->step > 65534u ? 65534u : f->step);
                f->nfrozen++;
                if ((uint32_t)sf_wx[i] > f->maxd) f->maxd = (uint8_t)sf_wx[i];
            }
        }
        if (f->maxd >= SF_GR - 2 || f->step >= SF_GROW_MAX_STEPS) {
            f->done = 1;
            sf_grow_measure();
            return 1;
        }
    }
    return 0;
}

/* the arm profile: how wide the flake is at each distance from the centre */
static void sf_grow_measure(void)
{
    sf_flake_t *f = &sf_flake;
    uint32_t i, d, cells_in = 0, frozen_in = 0, wmax = 1, full = 0;
    uint32_t tip_axis = 0, tip_diag = 0;
    for (d = 0; d <= SF_GR; d++) f->width[d] = 0;
    for (i = 0; i < sf_wn; i++) {
        d = (uint32_t)sf_wx[i];
        if (d <= f->maxd) cells_in++;
        if (f->frz[i] != SF_NOFREEZE) {
            f->width[d]++;
            frozen_in++;
            if (sf_wz[i] == -sf_wx[i] && d > tip_axis) tip_axis = d;            /* along a side direction */
            if (sf_wx[i] == -2 * sf_wz[i] && d > tip_diag) tip_diag = d;        /* along a corner direction */
        }
    }
    f->tip_diag = tip_diag > tip_axis;
    for (d = 1; d <= f->maxd; d++)
        if (f->width[d] > wmax) wmax = f->width[d];
    /* the plate: the distance up to which every wedge cell is frozen */
    for (d = 1; d <= f->maxd; d++) {
        if (f->width[d] < d / 2u + 1u) break;  /* (the wedge has d/2 + 1 cells at distance d) */
        full = d;
    }
    f->plate = (uint8_t)(f->maxd ? full * 100u / f->maxd : 100u);
    f->density = (uint8_t)(cells_in ? frozen_in * 100u / cells_in : 0u);
    /* 16 points along the arm, relative to the widest */
    for (i = 0; i < 16u; i++) {
        uint32_t dd = 1u + i * (f->maxd > 1u ? f->maxd - 1u : 1u) / 15u;
        if (dd > SF_GR) dd = SF_GR;
        f->prof[i] = (uint8_t)((f->width[dd] * 7u + wmax / 2u) / wmax);
    }
    /* side branches: a point wider than the one before it and not narrower than the one after */
    f->branch = 0;
    for (i = 1; i < 15u; i++)
        if (f->prof[i] > f->prof[i - 1u] && f->prof[i] >= f->prof[i + 1u])
            f->branch |= (uint16_t)(1u << i);
}

/* has the full-grid cell (q, r) frozen by step t? (for drawing) */
static inline uint16_t sf_cell_frz(int32_t q, int32_t r)
{
    uint16_t w = sf_canon[(uint32_t)((r + SF_GR) * SF_GD + (q + SF_GR))];
    return w == 0xFFFFu ? SF_NOFREEZE : sf_flake.frz[w];
}
