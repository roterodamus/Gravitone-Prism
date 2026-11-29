#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
set -eu
cd "$(dirname "$0")/.."
python3 tools/gen_splash.py
python3 tools/gen_panel_fonts.py
python3 tools/gen_params.py --check
python3 third_party/fm1-base/tools/build.py firmware --host
firmware/build/host/gravitone_host firmware/tests/panel.txt firmware/build/host
python3 host/test_panel.py firmware/build/host
firmware/build/host/gravitone_host firmware/tests/m2.txt firmware/build/host
firmware/build/host/gravitone_host firmware/tests/m6.txt firmware/build/host
firmware/build/host/gravitone_host firmware/tests/m7.txt firmware/build/host
${CC:-cc} -std=c11 -O2 -ffp-contract=off -Wall -Wextra -Werror \
    -I firmware/engine -I third_party/fm1-base/include host/render.c firmware/engine/synth.c \
    -o firmware/build/host/prism-render
firmware/build/host/prism-render firmware/build/host/m2-chord.wav saw 48 55 60 64
python3 host/test_audio.py firmware/build/host
python3 host/test_m2.py firmware/build/host
python3 host/test_m3.py firmware/build/host
python3 host/test_m4.py firmware/build/host
python3 host/test_m5.py firmware/build/host
python3 host/test_companion.py firmware/build/host/gravitone_host
python3 host/test_banks.py firmware/build/host/gravitone_host
python3 host/test_performance.py firmware/build/host/gravitone_host
