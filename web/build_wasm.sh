#!/bin/sh
# Build 6 Snowflake 7 firmware directly to WebAssembly (same DSP, Song Engine & 240x240 TFT UI!)
set -e
cd "$(dirname "$0")/.."
mkdir -p web
clang --target=wasm32 -O2 -nostdlib -fno-builtin \
  -DDINGHY_WASM -DAPP_VER=\"0.2\" \
  -Ifirmware/hal -Ifirmware/src -Ifirmware/gen \
  -Wl,--no-entry -Wl,--export-dynamic \
  -Wl,--initial-memory=2097152 -Wl,--max-memory=4194304 \
  -o web/6snowflake7.wasm firmware/src/6snowflake7.c
ls -lh web/6snowflake7.wasm
