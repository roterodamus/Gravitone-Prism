#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
set -eu

cd "$(dirname "$0")/.."
root=$PWD
output=$root/build/perf-next
name=${1:-baseline}
case "$name" in
    baseline) flags=() ;;
    mixed) flags=(MIXED=1) ;;
    osc) flags=(OSC=1 FORMANT=1) ;;
    saw) flags=(OSC=1) ;;
    saw-compact) flags=(OSC=1 COMPACT=1) ;;
    reverb) flags=(REVERB=1) ;;
    compact) flags=(COMPACT=1) ;;
    overlap32|overlap64|overlap128) flags=("OVERLAP=${name#overlap}") ;;
    m8921) flags=(OSC=1 COMPACT=1) ;;
    diode) flags=(OSC=1 COMPACT=1 DIODE=1) ;;
    phaser-split) flags=(OSC=1 COMPACT=1 PHASER_SPLIT=1) ;;
    adaa-cache) flags=(OSC=1 COMPACT=1 ADAA_CACHE=1) ;;
    osc-tiles) flags=(OSC=1 COMPACT=1 OSC_TILES=1) ;;
    shared-sends) flags=(OSC=1 COMPACT=1 SHARED_SENDS=1) ;;
    fade-resume) flags=(OSC=1 COMPACT=1 FADE_RESUME=1) ;;
    next-combined) flags=(OSC=1 COMPACT=1 DIODE=1 PHASER_SPLIT=1 ADAA_CACHE=1 OSC_TILES=1 SHARED_SENDS=1 FADE_RESUME=1) ;;
    combined) flags=(MIXED=1 OSC=1 FORMANT=1 REVERB=1 COMPACT=1 OVERLAP=64) ;;
    *) printf 'Unknown candidate %s\n' "$name" >&2; exit 2 ;;
esac
app=$output/$name
mkdir -p "$app/build"
cp -a firmware/{app.c,app.h,fm1.toml,words.tsv,src,engine,web} "$app/"
if [[ ! -f firmware/build/gravitone_splash.h ]]; then
    python3 tools/gen_splash.py
fi
if [[ ! -f firmware/build/Tiny5-Regular.h || ! -f firmware/build/Bitcount_SmallSquares.h ]]; then
    python3 tools/gen_panel_fonts.py
fi
cp firmware/build/{gravitone_splash.h,Tiny5-Regular.h,Bitcount_SmallSquares.h} "$app/build/"
sed -i -E 's/^(#define PRISM_PERF_[A-Z_]+) [0-9]+$/\1 0/' "$app/engine/perf_trial.h"
for flag in "${flags[@]}"; do
    key=${flag%=*}
    setting=${flag##*=}
    sed -i "s/^#define PRISM_PERF_$key 0$/#define PRISM_PERF_$key $setting/" "$app/engine/perf_trial.h"
done
python3 third_party/fm1-base/tools/build.py "$app" --host > "$app/host.log" 2>&1
python3 third_party/fm1-base/tools/build.py "$app" > "$app/device.log" 2>&1
printf '%s\n' "$app/build/gravitone prism.fwsc"
