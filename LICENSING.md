# Licensing

6❄7, like the Dinghy platform it is built on, is free software under the GNU General Public License, version 3 only (`GPL-3.0-only`, full text in
`LICENSE`). You may use, study, change and share it. If you give someone a firmware built from it, give them its
complete source under the same licence too.

## Who made what

| | |
| --- | --- |
| The platform: `firmware/hal/`, `firmware/loader/`, `crt0.S`, `app.ld`, `firmware/src/` (`usb.c`, `ota.c`, `recovery.c`, `lcd.c`, `gfx.c`, `libc.c`, `bootguard.h`, `uac_fir.h`), `tools/` | Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments ([Felucca](https://github.com/hugelton/Felucca)), with the changes of [SLOOP](https://github.com/isod89/sloop-fm1) (isod89) |
| The SMK-37 board layer: `firmware/hal/smk_input.h`, `fm1_flash_map.h`, the SMK-37 parts of `fm1_cc.h`, `fm1_flash.h`, `fm1_lcd_hw.h`, `lcd.c`, `ota.c`, `bootguard.h`, `firmware/loader/`, `tools/fm1pkg_make.py`, `tools/fm1_install.py`, `tools/build.py`; `firmware/src/smk_wheel.h`; `tests/ota_test.c`, `ldr_test.c`, `install_test.py`, `smk_wheel_test.c`, `smk_pkg_test.py` | Copyright (C) 2026 M. Geisler (genkigenki/makkuro), from [genkigenki/sloop-fm1](https://github.com/genkigenki/sloop-fm1) branch `smk37` (the reference port of the [fm1-to-smk37](https://github.com/genkigenki/fm1-to-smk37) kit) |
| The TRS MIDI IN `firmware/src/midi_uart.c` | Felucca's, as sloopDX carries it, with the ring read by content from Felucca [Salt] 0.9-salt14 by ChanceTheMaker (found by keremimo) |
| The update loader's screen: `firmware/loader/ldr_screen.c`, `tests/ldr_screen_test.c` | Copyright (C) 2026 zvenson (from OberVave, the Firmware Hub's look); the idea, a loader that draws, its 5 x 7 letters and the order of things from [Skiff](https://github.com/illuminus5/skiff) by illuminus5, GPL-3.0 |
| From OberVave: the storage (blobs, slots), `LCD_IDLE`, the SMK-37 wiring of `platform.c`, `store.h`, the pad event queue in `smk_input.h`, `tests/smk_flash_test.c`, `tests/run_tests.sh`, the CI workflow | Copyright (C) 2026 zvenson |
| The wiring `platform.c`, the host mode `tests/host.c`, the platform docs in `docs/` (API, RULES, MAKE-IT-YOURS, SMK37) | zvenson |
| FM-1 Live support `firmware/src/fm1_live.h`, `tests/test_fm1_live.c` | from GAZE-1 (sfrey/gaze-fm1) |
| 6❄7: `firmware/src/6snowflake7.c`, `sf_*.h`, `firmware/words.tsv`, `web/`, `tools/gen_tables.py`, `tools/make_logo.mjs`, `tests/sf_lab.c`, `sf_analyze.py`, `wasm_smoke.mjs`, `run_app_tests.sh`, `README.md`, `docs/MANUAL.md`, `docs/CHEATSHEET.md` | Copyright (C) 2026 sfrey, written with Claude (Anthropic) |

## Third-party material

| What | Licence | Where |
| --- | --- | --- |
| lamejs 1.2.1 (the studio's MP3 encoder), `web/vendor/lame.min.js`, unchanged | LGPL-3.0 (LAME) | `web/vendor/LAME-LICENSE.txt` |
| Terminus font 8x16 (ter-u16n), rendered into `firmware/gen/felucca_font.h` | SIL OFL 1.1 | `assets/fonts/Terminus-LICENSE.txt` |
| JieLi AC79 SDK: `uboot.boot`, `cfg_tool.bin`, `eq_cfg_hw.bin` are read from your SDK checkout at build time and placed in the package; no SDK files are in this tree | Apache-2.0 | <https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK> |

## The logo

6❄7's logo (`web/icons/`) is a flake grown by 6❄7's own simulation (`tools/make_logo.mjs`, code `58G-3ABC`),
under the GPL like the rest. The Dinghy logo is not part of this tree.

## The science

The crystal growth follows Clifford A. Reiter, "A local cellular model for snow crystal growth", Chaos, Solitons &
Fractals 23 (2005); the habits follow Ukichiro Nakaya's temperature and humidity diagram (1936); the gallery is
named for Wilson A. Bentley. These are cited ideas; no text or images from them are included.

## Trademarks

"Felucca" and "Hügelton Instruments" are names of Hügelton Instruments; "M-VAVE", "FM-1", "SMK-37" and "MKE-P37"
belong to their owners. 6❄7 is not made or endorsed by them.
