#!/bin/sh
# Builds web/shimmers.wasm from core/ with the WASI SDK (https://github.com/WebAssembly/wasi-sdk).
# Usage: WASI_SDK=/path/to/wasi-sdk sh web/build_wasm.sh && python3 web/build.py
set -e
cd "$(dirname "$0")/../core"
W="${WASI_SDK:?set WASI_SDK to your wasi-sdk folder}"
EXP=""
for f in init in_ptr out_l_ptr out_r_ptr set note_on strum process; do EXP="$EXP,--export=shimmers_$f"; done
"$W/bin/clang++" --target=wasm32-wasip1 --sysroot="$W/share/wasi-sysroot" -O3 -ffast-math -fno-exceptions -fno-rtti \
  -I. -DNDEBUG -DTEST -w -mexec-model=reactor -Wl"$EXP" -Wl,--strip-all \
  shimmers_core.cc shimmers_engine.cc rings/dsp/part.cc rings/dsp/string.cc rings/dsp/resonator.cc rings/dsp/fm_voice.cc \
  rings/dsp/string_synth_part.cc rings/resources.cc stmlib/dsp/units.cc stmlib/utils/random.cc -o ../web/shimmers.wasm
echo "built web/shimmers.wasm"
