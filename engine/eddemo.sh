#!/bin/sh
# The web editor's demo pedal as WebAssembly (docs/eddemo.js): tests/edwasm.c, the simulated pedal of tests/edsim.c (the pedal's
# editor, store, MIDI and screen code, engine/px_dsp.c's catalogue), as the hosted simulator's --fx builds it (tools/sim.mjs
# pedal_fx: the Bluetooth audio image's, without the fitted amps; as the hosted simulator, it keeps the factory presets, the 12
# factory NAM models and the delay up to 2 s, which the image leaves out: firmware/build.sh PX_FACTORY, PXN_KEEP, PX_DLY_SHORT).
# Writes docs/eddemo.wasm and, next to it,
# docs/eddemo.wasm.sources: the SHA-256 of this script and of every file the compiler read, then their list (tests/test_demo.mjs
# fails when they differ). In the container: tools/op.mjs wasm (engine/wasm.sh runs it).
set -e
cd "$(dirname "$0")/.."
SRC="tests/edwasm.c engine/px_dsp.c firmware/px_math.c"
DEF="-DPX_OWN_FX=1 -DPX_AMP_FIT=0 -DPX_DLY_SHORT=1"   # (and the delay's TIME up to 1 s, as the pedal plays it: firmware/build.sh OP_BT)
O=build/eddemo; rm -rf "$O"; mkdir -p "$O"
for f in $SRC; do
  b=$(basename "$f" .c)
  clang --target=wasm32 -O2 -fno-builtin -ffp-contract=off -nostdlibinc -Iengine -Ifirmware/inc $DEF -Wall -Wno-unused-function \
    -MMD -MF "$O/$b.d" -c "$f" -o "$O/$b.o"
done
wasm-ld --no-entry --strip-all -z stack-size=131072 "$O"/*.o -o docs/eddemo.wasm
chmod 644 docs/eddemo.wasm
# the files read: the compiler's own list (tests/../firmware/x.h as firmware/x.h), sorted
FILES="engine/eddemo.sh $(cat "$O"/*.d | sed -e 's/^[^:]*://' -e 's/\\$//' | tr ' ' '\n' | sed -e '/^$/d' -e ':a' -e 's|[^/.][^/]*/\.\./||' -e 'ta' | sort -u | tr '\n' ' ' | sed 's/ $//')"
printf '%s\n%s\n' "$(cat $FILES | sha256sum | cut -d' ' -f1)" "$FILES" > docs/eddemo.wasm.sources
ls -l docs/eddemo.wasm
