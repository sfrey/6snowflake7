# SIXFOLD

**Every song is a snow crystal.** SIXFOLD is firmware for the M-VAVE FM-1 handheld synth (and a studio that runs the
same code in your browser). You set the weather, a flake grows on screen, and then you hear it: each of its six arms
is one section of the song, read from the centre out.

> **Status: preview (0.1), private.** It builds and passes all of its checks on a computer and in the browser. It has
> **not been flashed on an FM-1 yet**. Treat the hardware build as untested until someone with a backed-up unit tries it.

## What it does

- **The flake is real physics, not a drawing.** Crystals grow with Clifford Reiter's hexagonal model of snow (2005),
  in integer arithmetic on the FM-1 itself. Temperature and humidity set the model's numbers the way they do in
  Ukichiro Nakaya's diagram: plates when it is warm or very cold, stars and ferns near −15 °C when the air is wet.
- **The flake is the score.** The width of an arm along its length becomes the melody's contour, the side branches
  become sparkle ornaments, how solid the crystal is sets the tempo, and the six arms are the six sections:
  SEED, PLATE, ARM, BRANCH (the motif mirrored), FACET (an octave up) and SUBLIME (it thins and comes home).
- **Six forms:** Lullaby, Glacial, Crystal Pop, Flurry, Aurora, Blizzard.
- **Seven voices, called habits:** Music Box, Stellar (a ringing bar), Glass, Column, Fern Pad, Glacier, Choir.
- **Six winter drum kits:** Crunch (boots on snow), Icicle, Lake Song (the "pew" of lake ice), Hush, Crackle, Avalanche.
- **Weather pedals:** Rime, Hexad (an octave-and-fifth shimmer), Koch (echoes at 1/3 and 1/9 of the beat), Lake,
  Snow and Cave (rooms), Wind, Decay.
- **Moves while it plays:** Permafrost (freeze the rooms), Thaw, Flurry, Avalanche, Whiteout gust, Hush.
- **Flake codes:** seven letters, like `0RG-3ABC`, hold the whole song. Type one in and you hear the same flake.
- **The Bentley gallery** keeps eight flakes, named for Wilson Bentley, who photographed snowflakes for 46 winters.
- **Accessible:** FM-1 Live screen reader support on the hardware; in the browser, every control works from the
  keyboard, there is a live spoken caption of what is playing, and the motion can be switched off.

## Try it

- **In a browser:** serve `web/` (for example `python3 -m http.server -d web`) and open it. Once the repository is
  public, the studio can live on GitHub Pages (run the "Deploy the SIXFOLD studio" workflow).
- **On an FM-1:** see `docs/MANUAL.md` first. Back up your factory flash. The package is built by GitHub Actions
  (`release.yml`, "Run workflow"), because the JieLi toolchain is only downloadable there.

## Build and test

```sh
sh tests/run_sixfold_tests.sh   # the app on the host (both boards), 2,178 flakes, a song per form, silence, browser
sh web/build_wasm.sh            # the browser build, web/sixfold.wasm
python3 web/build_site.py       # the site, in site/
./build.sh                      # the FM-1 firmware, build/sixfold.fwsc (needs the JieLi toolchain and AC79 SDK)
```

`tests/sf_lab.c` is the listening lab: render one habit, one kit, a whole song for a code, or print a song as a score.

## Where things are

| | |
| --- | --- |
| `firmware/src/sixfold.c` | the app: pages, knobs, buttons, the screen, the browser's exports |
| `firmware/src/sf_grow.h` | the crystal: Reiter's automaton on a 1/12 wedge, measured into a profile |
| `firmware/src/sf_song.h` | the composer: forms, modes, the flake-to-score mapping, codes, the sequencer |
| `firmware/src/sf_dsp.h` | the sound: habits, kits, pedals, the master |
| `firmware/src/sf_presets.h`, `sf_ui.h` | the twelve presets; the screen |
| `web/` | the studio (`index.html`, `app.js`, `style.css`) and its WebAssembly bridge (`wasm_host.c`) |
| `tools/make_logo.mjs` | grows the logo: it is a real flake (`0RG-3ABC`), not a drawing |

## Names and originality

SIXFOLD's name, words, sounds and pictures are its own. It does not use, quote or imitate any film, song or
character, and its flakes are simulated, never drawn in anyone's style. Please keep it that way in contributions.

## Licence and credits

GPL-3.0-only. Built on the Dinghy FM-1 platform (Leo Kuroshita / Hügelton Instruments' Felucca, isod89's SLOOP,
zvenson, genkigenki) and on GAZE-1's FM-1 Live support. See `LICENSING.md`. Created by sfrey, with Claude.
"M-VAVE" and "FM-1" belong to their owners; SIXFOLD is not made or endorsed by them.
