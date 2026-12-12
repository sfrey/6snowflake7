#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# 6 Snowflake 7's own checks, no hardware and no JieLi toolchain needed (CI runs this on every push):
#   the app builds and runs on the host for both boards, every flake grows and composes, every form renders a
#   song that is never silent, never clips and sits at a sensible loudness, FM-1 Live framing, and the browser build.
# Needs cc, python3 with numpy and Pillow; clang + wasm-ld and node for the browser part (skipped without them).
set -e
cd "$(dirname "$0")/.."
OUT=build/host
mkdir -p "$OUT"
F="-O2 -Wall -Werror -Wno-unused-function -DDINGHY_HOST -DAPP_VER=\"dev\" -Ifirmware/hal -Ifirmware/src -Ifirmware/gen"
fail=0
run() { echo "== $1"; shift; if "$@"; then echo "   ok"; else echo "   FAILED"; fail=1; fi; }

run "the FM-1 app on the host: grows a flake, plays it, draws the screens" sh tests/run_host.sh tests/scripts/song.txt
run "the SMK-37 build on the host" env BOARD=smk37 sh tests/run_host.sh
cc -Wall -o "$OUT/test_fm1_live" tests/test_fm1_live.c
run "FM-1 Live: screen reader, big screen, key lights, panel framing" "$OUT/test_fm1_live"

cc $F -o "$OUT/sf_lab" tests/sf_lab.c -lm
run "2,178 flakes across the Habit Pad: every one grows, finishes and composes" "$OUT/sf_lab" flakes
run "flake codes: form and scale, key, temperature, humidity, seed, one per place, and back again; the CODE page changes one place at a time" "$OUT/sf_lab" codes

# one song per form, each in a different scale, key and weather, with its own preset
for f in 0 1 2 3 4 5; do
    code=$(printf %x $(( ((f % 4) << 32) | (f << 29) | (((f * 5 + 2) % 12) << 25) | (((f * 7 + 4) % 32) << 20) | (((f * 11 + 9) % 32) << 15) | (f * 4099 + 777) )))
    "$OUT/sf_lab" song "$code" "$f" 75 "$OUT/form$f.wav" > "$OUT/form$f.txt"
    run "form $f ($(sed -n 's/^form \([A-Z ]*\) key.*/\1/p' "$OUT/form$f.txt")): no clips, no clicks, no silence, loudness in range" \
        python3 tests/sf_analyze.py "$OUT/form$f.wav" --check
done
# D93-N3V2 (Flurry, A Lydian): its first arm's pulsed low A once stacked six copies of itself and buzzed
run "D93-N3V2: no pitch stacked in two voices, in any of the 12 presets" sh -c \
    'for p in 0 1 2 3 4 5 6 7 8 9 10 11; do "$1" song 1723a8f62 $p 40 "$2" > /dev/null || exit 1; done' _ "$OUT/sf_lab" "$OUT/d93.wav"
run "D93-N3V2: no clips, no clicks, no silence, loudness in range" python3 tests/sf_analyze.py "$OUT/d93.wav" --check
"$OUT/sf_lab" quiet 0 "$OUT/quiet.wav" > /dev/null
run "stopped: the instrument is silent (no hum, no DC, no drips above -60 dBFS)" python3 tests/sf_analyze.py "$OUT/quiet.wav" --quiet

# after a song stops, every preset falls silent (no wind, drone or hum left running)
tails=ok
for p in 0 1 2 3 4 5 6 7 8 9 10 11; do
    db=$("$OUT/sf_lab" tail 20012345 $p | tail -1 | sed -n 's/.*stop: *\(-*[0-9.]*\) dB.*/\1/p')
    if [ "$(echo "$db < -60" | awk '{print ($1 < $3)}')" != 1 ]; then echo "   preset $p still at $db dB 12 s after stop"; tails=bad; fi
done
run "stopped after a song: every preset below -60 dBFS within 12 s" test $tails = ok

if command -v clang > /dev/null && command -v node > /dev/null; then
    sh web/build_wasm.sh > /dev/null
    run "the browser build: no imports, grows a flake and plays it" node tests/wasm_smoke.mjs web/6snowflake7.wasm
else
    echo "== the browser build: skipped (no clang or node)"
fi

[ $fail = 0 ] && echo "ALL 6 Snowflake 7 CHECKS PASSED" || { echo "SOME CHECKS FAILED"; exit 1; }
