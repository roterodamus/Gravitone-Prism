#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
set -eu
cd "$(dirname "$0")/.."
python3 tools/gen_params.py --check
python3 third_party/fm1-base/tools/build.py firmware --host
firmware/build/host/prism-fm1_host firmware/tests/m1.txt firmware/build/host
${CC:-cc} -std=c11 -O2 -ffp-contract=off -Wall -Wextra -Werror \
    -I firmware/engine -I third_party/fm1-base/include host/render.c firmware/engine/synth.c \
    -o firmware/build/host/prism-render
firmware/build/host/prism-render firmware/build/host/m1-chord.wav saw 48 55 60 64
python3 host/test_audio.py firmware/build/host
python3 host/test_companion.py firmware/build/host/prism-fm1_host
