/* SPDX-License-Identifier: GPL-3.0-only */
/* 6 Snowflake 7's sound lab: render one part of the engine on its own into a WAV, to listen to it (or to measure it).
 *
 *   cc -O2 -DDINGHY_HOST -Ifirmware/hal -Ifirmware/src -Ifirmware/gen -o build/host/sf_lab tests/sf_lab.c
 *   build/host/sf_lab habit H NOTE OUT.wav          one note of habit H (0..6), held 2 s, then 2 s of release
 *   build/host/sf_lab kit K OUT.wav                 kit K (0..5): kick, snare, hat, perc, crash, half a second apart
 *   build/host/sf_lab quiet PRESET OUT.wav          stopped, nothing played: 3 s of what the pedals make alone
 *   build/host/sf_lab song CODE PRESET SECS OUT.wav  the song of a flake code (hex), with a preset
 *   build/host/sf_lab flakes                        grow and compose many codes: checks, no sound */
#define main app_host_main
#include "6snowflake7.c"
#undef main
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>

static int16_t *lab_wav;
static uint32_t lab_n, lab_cap;
static uint64_t lab_cycles, lab_frames, lab_worst, lab_stacked;
static inline uint64_t lab_rdtsc(void)
{
#if defined(__x86_64__) || defined(__i386__)
    uint32_t lo, hi;
    __asm__ volatile("rdtsc" : "=a"(lo), "=d"(hi));
    return (uint64_t)hi << 32 | lo;
#else
    return 0;
#endif
}
static void lab_render(uint32_t frames)
{
    static int32_t blk[2 * 256];
    while (frames) {
        uint32_t i, n = frames > 256u ? 256u : frames;
        uint64_t t0, dt;
        memset(blk, 0, sizeof blk);
        t0 = lab_rdtsc();
        app_audio(blk, n);
        dt = lab_rdtsc() - t0;
        lab_cycles += dt; lab_frames += n;
        if (n == 256u && dt > lab_worst) lab_worst = dt;
        {   /* no stacking: one voice per pitch per layer, and one bass (stacked copies of a low pitch buzzed) */
            uint32_t a, b2;
            for (a = 0; a < SF_NV; a++)
                for (b2 = a + 1u; b2 < SF_NV; b2++)
                    if (sf_v[a].stage != ST_OFF && sf_v[b2].stage != ST_OFF && sf_v[a].layer == sf_v[b2].layer &&
                        sf_v[a].layer != LY_LIVE &&
                        (sf_v[a].note == sf_v[b2].note ||
                         (sf_v[a].layer == LY_BASS && sf_v[a].stage != ST_REL && sf_v[b2].stage != ST_REL)))
                        lab_stacked++;
        }
        if (getenv("LAB_LOAD")) {   /* per 256-frame interrupt: active voices and cycles (LAB_LOAD=1) */
            static uint32_t sec_frames, sec_vmax, sec_blocks; static int32_t sec_gmin = 32767; static uint64_t sec_dt[200];
            uint32_t v, nv = 0;
            for (v = 0; v < SF_NV; v++) nv += sf_v[v].stage != ST_OFF;
            if (nv > sec_vmax) sec_vmax = nv;
            if (sf_lim_gain < sec_gmin) sec_gmin = sf_lim_gain;
            if (getenv("LAB_VOICES") && lab_n % 11025u < 256u) {
                fprintf(stderr, "%5.2f s:", lab_n / 44100.0);
                for (v = 0; v < SF_NV; v++) if (sf_v[v].stage != ST_OFF)
                    fprintf(stderr, " L%u/h%u/n%u/s%u/a%d", sf_v[v].layer, sf_v[v].habit, sf_v[v].note, sf_v[v].stage, (int)(sf_v[v].cur[0] >> 8));
                fprintf(stderr, "\n");
            }
            if (sec_blocks < 200u) sec_dt[sec_blocks++] = dt;
            sec_frames += n;
            if (sec_frames >= 44100u) {
                uint64_t mx = 0, sum = 0; uint32_t k;
                for (k = 0; k < sec_blocks; k++) sum += sec_dt[k];
                mx = sum / (sec_blocks ? sec_blocks : 1u);
                fprintf(stderr, "load %3u s  voices max %2u  limiter %5.1f dB  cycles/block avg %6llu\n", (unsigned)(lab_n / 44100u), sec_vmax, 20.0 * log10(sec_gmin / 32767.0),
                        (unsigned long long)mx);
                sec_frames = 0; sec_vmax = 0; sec_gmin = 32767; sec_blocks = 0;
            }
        }
        if (lab_n + n > lab_cap) { lab_cap = (lab_n + n) * 2u; lab_wav = realloc(lab_wav, lab_cap * 4u); }
        for (i = 0; i < 2u * n; i++) lab_wav[2u * lab_n + i] = (int16_t)sf_clamp(blk[i], -32767, 32767);
        lab_n += n;
        frames -= n;
    }
}
static void lab_write(const char *path)
{
    FILE *f = fopen(path, "wb");
    uint32_t bytes = lab_n * 4u, v[] = {16, 0x00020001u, 44100u, 44100u * 4u, 0x00100004u};
    if (!f) { perror(path); exit(1); }
    fwrite("RIFF", 1, 4, f); bytes += 36; fwrite(&bytes, 4, 1, f); bytes -= 36;
    fwrite("WAVEfmt ", 1, 8, f); fwrite(v, 4, 5, f);
    fwrite("data", 1, 4, f); fwrite(&bytes, 4, 1, f);
    fwrite(lab_wav, 4, lab_n, f);
    fclose(f);
    printf("%s: %u frames\n", path, lab_n);
}
static int lab_argc;
static char **lab_argv;
static void lab_overrides(int argc, char **argv);
static void lab_setup(uint32_t preset)
{
    uint32_t i;
    sf_grow_init();
    sf_fx_init();
    for (i = 0; i < SF_NV; i++) sf_v[i].stage = ST_OFF;
    sf_defaults();
    sf_load_preset(preset);
    sf_apply_params();
    lab_overrides(lab_argc, lab_argv);
}
/* KEY=VALUE arguments after the others: set a parameter (sf_params_t) by name */
static void lab_overrides(int argc, char **argv)
{
    static const struct { const char *n; uint32_t off; } F[] = {
        {"temp", offsetof(sf_params_t, temp)}, {"humid", offsetof(sf_params_t, humid)}, {"grow", offsetof(sf_params_t, grow)},
        {"rime", offsetof(sf_params_t, rime)}, {"hexad", offsetof(sf_params_t, hexad)}, {"koch", offsetof(sf_params_t, koch)},
        {"lake", offsetof(sf_params_t, lake)}, {"snow", offsetof(sf_params_t, snow)}, {"cave", offsetof(sf_params_t, cave)},
        {"wind", offsetof(sf_params_t, wind)}, {"decay", offsetof(sf_params_t, decay)}, {"vib", offsetof(sf_params_t, vib)},
        {"spin", offsetof(sf_params_t, spin)}, {"twinkle", offsetof(sf_params_t, twinkle)}, {"choir", offsetof(sf_params_t, lvl_choir)},
        {"lead", offsetof(sf_params_t, lvl_lead)}, {"pad", offsetof(sf_params_t, lvl_pad)}, {"bass", offsetof(sf_params_t, lvl_bass)},
        {"drum", offsetof(sf_params_t, lvl_drum)}, {"freeze", offsetof(sf_params_t, freeze)}};
    int i;
    uint32_t k;
    for (i = 2; i < argc; i++) {
        char *eq = strchr(argv[i], '=');
        if (!eq) continue;
        if (!strncmp(argv[i], "cap=", 4)) { sf_nv_cap = (uint32_t)atoi(eq + 1); continue; }   /* fewer voices, as a busy FM-1 allows */
        if (!strncmp(argv[i], "hblead=", 7)) { sf_hb[0] = (uint8_t)atoi(eq + 1); ((sf_params_t *)&sf_p)->live_habit = sf_hb[0]; continue; }
        for (k = 0; k < sizeof F / sizeof F[0]; k++)
            if (!strncmp(argv[i], F[k].n, (size_t)(eq - argv[i])) && strlen(F[k].n) == (size_t)(eq - argv[i]))
                ((uint8_t *)&sf_p)[F[k].off] = (uint8_t)atoi(eq + 1);
    }
}
int main(int argc, char **argv)
{
    if (argc < 2) return 2;
    lab_argc = argc;
    lab_argv = argv;
    if (!strcmp(argv[1], "habit") && argc >= 5) {
        lab_setup(0);
        ((sf_params_t *)&sf_p)->live_habit = (uint8_t)atoi(argv[2]);
        ((sf_params_t *)&sf_p)->snow = 0; ((sf_params_t *)&sf_p)->cave = 0; ((sf_params_t *)&sf_p)->wind = 0;
        ((sf_params_t *)&sf_p)->koch = 0; ((sf_params_t *)&sf_p)->hexad = 0;
        sf_live_note(1, (uint32_t)atoi(argv[3]), 100);
        lab_render(88200);
        sf_live_note(0, (uint32_t)atoi(argv[3]), 0);
        lab_render(88200);
        lab_write(argv[4]);
    } else if (!strcmp(argv[1], "note") && argc >= 5) {   /* as the song plays it: the habit's own envelope */
        lab_setup(0);
        ((sf_params_t *)&sf_p)->snow = 0; ((sf_params_t *)&sf_p)->cave = 0; ((sf_params_t *)&sf_p)->wind = 0;
        ((sf_params_t *)&sf_p)->koch = 0; ((sf_params_t *)&sf_p)->hexad = 0;
        lab_overrides(argc, argv);
        sf_note_on(LY_LEAD, (uint32_t)atoi(argv[2]), (uint32_t)atoi(argv[3]), 100, 2u * 44100u / 16u, 32);
        lab_render(4u * 44100u);
        lab_write(argv[4]);
    } else if (!strcmp(argv[1], "kit") && argc >= 4) {
        uint32_t d;
        lab_setup(0);
        ((sf_params_t *)&sf_p)->snow = 0; ((sf_params_t *)&sf_p)->cave = 0; ((sf_params_t *)&sf_p)->wind = 0;
        ((sf_params_t *)&sf_p)->koch = 0; ((sf_params_t *)&sf_p)->hexad = 0;
        for (d = 0; d < DR_N; d++) { sf_drum_hit((uint32_t)atoi(argv[2]), d, 110); lab_render(22050); }
        lab_render(22050);
        lab_write(argv[3]);
    } else if (!strcmp(argv[1], "quiet") && argc >= 4) {
        lab_setup((uint32_t)atoi(argv[2]));
        lab_render(3u * 44100u);
        lab_write(argv[3]);
    } else if (!strcmp(argv[1], "song") && argc >= 6) {
        sf_code_t code = (sf_code_t)strtoull(argv[2], 0, 16);
        int32_t a, b, c;
        lab_setup((uint32_t)atoi(argv[3]));
        sf_growth_params(SF_CODE_TEMP(code), SF_CODE_HUMID(code), SF_CODE_SEED(code), &a, &b, &c);
        sf_grow_begin(a, b, c);
        while (!sf_grow_steps(100)) {}
        sf_compose(&sf_scores[0], code, &sf_flake);
        sf_seq_cur = 0;
        sf_seq_req = 3;
        lab_render((uint32_t)atoi(argv[4]) * 44100u);
        lab_write(argv[5]);
        if (lab_stacked) { printf("FAIL: %llu blocks with a pitch stacked in two voices of a layer\n", (unsigned long long)lab_stacked); return 1; }
        printf("cpu: %llu cycles per frame on average, %llu in the worst block (x86 TSC)\n",
               (unsigned long long)(lab_cycles / (lab_frames ? lab_frames : 1)), (unsigned long long)(lab_worst / 256u));
        printf("form %s key %s %s bpm %u bars %u steps %u flake steps %u maxd %u plate %u dens %u branch %04x\n",
               SF_FORMS[sf_scores[0].form].name, SF_NOTE_NAMES[sf_scores[0].key], SF_MODE_NAMES[sf_scores[0].mode],
               sf_scores[0].bpm, sf_scores[0].bars, sf_scores[0].nsteps, sf_flake.step, sf_flake.maxd, sf_flake.plate,
               sf_flake.density, sf_flake.branch);
    } else if (!strcmp(argv[1], "tail") && argc >= 4) {   /* play a song, stop it, and watch what keeps sounding */
        sf_code_t code = (sf_code_t)strtoull(argv[2], 0, 16);
        uint32_t s;
        int32_t a, b, c;
        lab_setup((uint32_t)atoi(argv[3]));
        sf_growth_params(SF_CODE_TEMP(code), SF_CODE_HUMID(code), SF_CODE_SEED(code), &a, &b, &c);
        sf_grow_begin(a, b, c);
        while (!sf_grow_steps(100)) {}
        sf_compose(&sf_scores[0], code, &sf_flake);
        sf_seq_cur = 0;
        sf_seq_req = 3;
        lab_render(30u * 44100u);
        sf_seq_req = 2;
        for (s = 0; s < 12u; s++) {
            uint32_t v, live = 0, i0 = lab_n, i;
            double e = 0;
            lab_render(44100u);
            for (i = i0; i < lab_n; i++) e += (double)lab_wav[2u * i] * lab_wav[2u * i];
            for (v = 0; v < SF_NV; v++) live += sf_v[v].stage != ST_OFF;
            printf("%2us after stop: %6.1f dB  voices %u  env %d  awake %d\n", s + 1u,
                   10 * log10(e / (lab_n - i0) / 32768.0 / 32768.0 + 1e-12), live, (int)sf_env_follow, (int)sf_awake);
        }
        if (argc >= 5) lab_write(argv[4]);
    } else if (!strcmp(argv[1], "score") && argc >= 3) {   /* the score as text: chords, lead, bass, drums */
        sf_code_t code = (sf_code_t)strtoull(argv[2], 0, 16);
        uint32_t bar, st;
        int32_t a, b, c;
        const sf_score_t *sc = &sf_scores[0];
        char txt[12];
        lab_setup(0);
        sf_growth_params(SF_CODE_TEMP(code), SF_CODE_HUMID(code), SF_CODE_SEED(code), &a, &b, &c);
        sf_grow_begin(a, b, c);
        while (!sf_grow_steps(100)) {}
        sf_compose(&sf_scores[0], code, &sf_flake);
        sf_code_text(code, txt);
        printf("%s %s %s %s %u bpm; profile ", txt, SF_FORMS[sc->form].name, SF_NOTE_NAMES[sc->key], SF_MODE_NAMES[sc->mode], sc->bpm);
        for (st = 0; st < 16u; st++) printf("%u", sf_flake.prof[st]);
        printf(" branches %04x plate %u density %u\n", sf_flake.branch, sf_flake.plate, sf_flake.density);
        for (bar = 0; bar < sc->nsteps / 16u; bar++) {
            if (bar % sc->bars == 0u) printf("-- %s\n", SF_SEC_NAMES[bar / sc->bars]);
            printf("%3u %-3s%-3s| ", bar, SF_NOTE_NAMES[sc->chord[bar][0] % 12u], sc->chord_new[bar] ? "*" : "");
            for (st = bar * 16u; st < bar * 16u + 16u; st++) {
                if (sc->lead[st]) printf("%s%u", SF_NOTE_NAMES[sc->lead[st] % 12u], sc->lead[st] / 12u - 1u), printf("%-*s", 4 - (int)strlen(SF_NOTE_NAMES[sc->lead[st] % 12u]), "");
                else printf(st % 4u == 0u ? ".    " : "     ");
            }
            printf("| ");
            for (st = bar * 16u; st < bar * 16u + 16u; st++) putchar(sc->drum[st] & 1 ? 'K' : sc->drum[st] & 2 ? 'S' : sc->drum[st] & 4 ? 'h' : sc->drum[st] & 8 ? 'p' : '.');
            printf("\n");
        }
    } else if (!strcmp(argv[1], "codes")) {   /* the code text: every place means one thing, and it round-trips */
        uint32_t f, sc, k, t, h, s, n = 0, bad = 0;
        sf_code_t c2;
        char txt[12];
        for (f = 0; f < FM_COUNT; f++)
            for (sc = 0; sc < SF_NSCALES; sc++)
                for (k = 0; k < 12u; k++)
                    for (t = 0; t < 32u; t += 3u)
                        for (h = 0; h < 32u; h += 5u)
                            for (s = 0; s < 0x8000u; s += 1237u) {
                                sf_code_t c = sf_code_make(f, sc, k, t, h, s);
                                sf_code_text(c, txt);
                                n++;
                                if (txt[0] != SF_B32[f * 4u + sc] || txt[1] != SF_B32[k] || txt[2] != SF_B32[t] || txt[4] != SF_B32[h]
                                    || SF_CODE_FORM(c) != f || SF_CODE_SCALE(c) != sc || SF_CODE_KEY(c) != k || SF_CODE_SEED(c) != s
                                    || sf_code_parse(txt, &c2) || c2 != c) { if (bad++ < 5) printf("bad: %llx %s\n", (unsigned long long)c, txt); }
                                {   /* the CODE page: each place reads back and changes alone, through all its characters */
                                    uint32_t pl = n % 7u, v, i;
                                    for (v = 0; v < SF_CODE_PLACES[pl]; v++) {
                                        c2 = sf_code_set_digit(c, pl, v);
                                        if (sf_code_digit(c2, pl) != v) bad++;
                                        for (i = 0; i < 7u; i++)
                                            if (i != pl && sf_code_digit(c2, i) != sf_code_digit(c, i)) bad++;
                                    }
                                    if (sf_code_set_digit(c, pl, sf_code_digit(c, pl)) != c) bad++;
                                }
                            }
        if (sf_code_parse("RAB-CDEF", &c2) == 0) { printf("bad: a 25th form-and-scale parsed\n"); bad++; }
        if (sf_code_parse("0CB-CDEF", &c2) == 0) { printf("bad: a 13th key parsed\n"); bad++; }
        printf("%u codes, %u bad\n", n, bad);
        return bad ? 1 : 0;
    } else if (!strcmp(argv[1], "text") && argc >= 3) {   /* hex code -> text, or text -> hex */
        sf_code_t c;
        char txt[12];
        if (strchr(argv[2], '-') || strlen(argv[2]) == 7u) {
            if (sf_code_parse(argv[2], &c)) return 1;
            printf("%llx\n", (unsigned long long)c);
        } else {
            sf_code_text((sf_code_t)strtoull(argv[2], 0, 16), txt);
            printf("%s\n", txt);
        }
    } else if (!strcmp(argv[1], "flakes")) {
        uint32_t f, t, h, s, worst = 0, n = 0;
        lab_setup(0);
        for (f = 0; f < FM_COUNT; f++)
            for (t = 0; t < 32u; t += 3u)
                for (h = 0; h < 32u; h += 3u)
                    for (s = 0; s < 3u; s++) {
                        sf_code_t code = sf_code_make(f, (t + s) % SF_NSCALES, (t + h) % 12u, t, h, s * 9973u + t * 31u + h);
                        uint32_t i, notes = 0;
                        int32_t a, b, c;
                        sf_growth_params(t, h, s * 9973u + t * 31u + h, &a, &b, &c);
                        sf_grow_begin(a, b, c);
                        while (!sf_grow_steps(200)) {}
                        if (sf_flake.step > worst) worst = sf_flake.step;
                        sf_compose(&sf_scores[0], code, &sf_flake);
                        for (i = 0; i < sf_scores[0].nsteps; i++) notes += sf_scores[0].lead[i] != 0;
                        if (notes < 8u) printf("few notes: code %llx form %u t %u h %u: %u\n", (unsigned long long)code, f, t, h, notes);
                        n++;
                    }
        printf("%u flakes grown and composed; the slowest took %u steps\n", n, worst);
    } else return 2;
    return 0;
}
