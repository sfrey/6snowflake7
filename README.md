# 6❄7 (6 Snowflake 7)

**Every song is a snow crystal.** 6❄7 is firmware for the M-VAVE FM-1 handheld synth (and a studio that runs the
same code in your browser). You set the weather, a flake grows on screen, and then you hear it: each of its six arms
is one section of the song, read from the centre out.

> [!WARNING]
> **Beta 0.3.** 6❄7 has been tested on an FM-1 with the original flash chip, not yet on one with the newer chip,
> though it is designed to work with both. Back up your FM-1's factory flash before you try it, and please report
> what happens.

- **Studio (play it in your browser):** https://sfrey.github.io/6snowflake7/
- **Download the firmware:** https://github.com/sfrey/6snowflake7/releases/latest/download/6snowflake7.fwsc
- **Manual:** https://sfrey.github.io/6snowflake7/manual.html ([docs/MANUAL.md](docs/MANUAL.md))
- **Cheat sheet:** https://sfrey.github.io/6snowflake7/cheatsheet.html ([docs/CHEATSHEET.md](docs/CHEATSHEET.md))

## What it does

- **The flake is real physics, not a drawing.** Crystals grow with Clifford Reiter's hexagonal model of snow (2005),
  in integer arithmetic on the FM-1 itself. Temperature and humidity set the model's numbers the way they do in
  Ukichiro Nakaya's diagram: plates when it is warm or very cold, stars and ferns near −15 °C when the air is wet.
- **The flake is the score.** The width of an arm along its length becomes the melody's contour, the side branches
  become sparkle ornaments, how solid the crystal is sets the tempo, and the six arms are the six sections:
  SEED, PLATE, ARM, BRANCH (the motif mirrored), FACET (an octave up) and SUBLIME (it thins and comes home).
- **Six forms in four scales:** Lullaby, Glacial, Crystal Pop, Flurry, Aurora, Blizzard, each in major, Lydian,
  Dorian or minor.
- **Seven voices, called habits:** Music Box, Stellar (a ringing bar), Glass, Column, Fern Pad, Glacier, Choir.
- **Six winter drum kits:** Crunch (boots on snow), Icicle, Lake Song (the "pew" of lake ice), Hush, Crackle, Avalanche.
- **Weather pedals:** Rime, Hexad (an octave-and-fifth shimmer), Koch (echoes at 1/3 and 1/9 of the beat), Lake,
  Snow and Cave (rooms), Wind, Decay.
- **Moves while it plays:** Permafrost (freeze the rooms), Thaw, Icefall, Avalanche, Whiteout gust, Hush.
- **Flake codes:** seven letters, like `58G-3ABC`, hold the whole song. Type one in and you hear the same flake.
- **The Bentley gallery** keeps eight flakes, named for Wilson Bentley, who photographed snowflakes for 46 winters.
- **Accessible:** FM-1 Live screen reader support on the hardware; in the browser, every control works from the
  keyboard, there is a live spoken caption of what is playing, and the motion can be switched off.

## New in beta 0.3

A studio that fits together: on a computer the FM-1 screen sits beside its controls with the keyboard underneath
(no more empty column), the start card floats over the instrument, a MIDI keyboard can play the studio, and Space
and N play and grow from anywhere on the page. The firmware's sound is unchanged. See
[What's new](docs/MANUAL.md#whats-new-in-beta-03).

## New in beta 0.2

Full-surprise flakes (form, scale, key, weather, seed, preset, lead voice), four scales per form, new flake codes,
the code always on screen, a new page layout with master VOLUME and a DRUMS page, the version on the splash screen,
and cleaner sound (Glacial's crackle and Aurora's wobble fixed). The studio's controls now follow the FM-1's pages.
See [What's new](docs/MANUAL.md#whats-new-in-beta-02). Still a beta.

## Try it

- **In a browser:** open the [studio](https://sfrey.github.io/6snowflake7/), or serve `web/` yourself
  (`python3 -m http.server -d web`).
- **On an FM-1:** read [Before you flash](docs/MANUAL.md#before-you-flash), then install the
  [latest release](https://github.com/sfrey/6snowflake7/releases/latest) with `python3 tools/fm1_install.py 6snowflake7.fwsc`.

## Build and test

```sh
sh tests/run_app_tests.sh   # the app on the host (both boards), 2,178 flakes, a song per form, silence, browser
sh web/build_wasm.sh            # the browser build, web/6snowflake7.wasm
python3 web/build_site.py       # the site, in site/
./build.sh                      # the FM-1 firmware, build/6snowflake7.fwsc (needs the JieLi toolchain and AC79 SDK)
```

`tests/sf_lab.c` is the listening lab: render one habit, one kit, a whole song for a code, or print a song as a score.

## Where things are

| | |
| --- | --- |
| `firmware/src/6snowflake7.c` | the app: pages, knobs, buttons, the screen, the browser's exports |
| `firmware/src/sf_grow.h` | the crystal: Reiter's automaton on a 1/12 wedge, measured into a profile |
| `firmware/src/sf_song.h` | the composer: forms, modes, the flake-to-score mapping, codes, the sequencer |
| `firmware/src/sf_dsp.h` | the sound: habits, kits, pedals, the master |
| `firmware/src/sf_presets.h`, `sf_ui.h` | the twelve presets; the screen |
| `web/` | the studio (`index.html`, `app.js`, `style.css`) and its WebAssembly bridge (`wasm_host.c`) |
| `tools/make_logo.mjs` | grows the logo: it is a real flake (`58G-3ABC`), not a drawing |

## Names and originality

6❄7's name, words, sounds and pictures are its own. It does not use, quote or imitate any film, song or
character, and its flakes are simulated, never drawn in anyone's style. Please keep it that way in contributions.

## Licence and credits

GPL-3.0-only. Built on the Dinghy FM-1 platform (Leo Kuroshita / Hügelton Instruments' Felucca, isod89's SLOOP,
zvenson, genkigenki) and on GAZE-1's FM-1 Live support. See `LICENSING.md`. Created by sfrey, with Claude.
"M-VAVE" and "FM-1" belong to their owners; 6❄7 is not made or endorsed by them.
