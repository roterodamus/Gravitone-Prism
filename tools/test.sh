#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
set -eu
cd "$(dirname "$0")/.."
python3 tools/gen_splash.py
python3 tools/gen_panel_fonts.py
python3 tools/gen_params.py --check
python3 third_party/fm1-base/tools/build.py firmware --host
"firmware/build/host/gravitone prism_host" firmware/tests/panel.txt firmware/build/host
python3 host/test_panel.py firmware/build/host
python3 host/test_panel_graphics.py "firmware/build/host/gravitone prism_host" firmware/build/host/graphics
python3 host/test_preset_menu.py "firmware/build/host/gravitone prism_host" firmware/build/host/presets
python3 host/test_save_page.py "firmware/build/host/gravitone prism_host" firmware/build/host/save
"firmware/build/host/gravitone prism_host" firmware/tests/m2.txt firmware/build/host
"firmware/build/host/gravitone prism_host" firmware/tests/m6.txt firmware/build/host
"firmware/build/host/gravitone prism_host" firmware/tests/m7.txt firmware/build/host
"firmware/build/host/gravitone prism_host" firmware/tests/auto-connect.txt firmware/build/host
"firmware/build/host/gravitone prism_host" firmware/tests/chord-midi.txt firmware/build/host
"firmware/build/host/gravitone prism_host" firmware/tests/algorithm.txt firmware/build/host
"firmware/build/host/gravitone prism_host" firmware/tests/clock.txt firmware/build/host
python3 host/test_algorithm_popup.py firmware/build/host
${CC:-cc} -std=c11 -O2 -ffp-contract=off -Wall -Wextra -Werror \
    -I firmware/engine -I third_party/fm1-base/include host/render.c firmware/engine/synth.c \
    -o firmware/build/host/prism-render
firmware/build/host/prism-render firmware/build/host/m2-chord.wav saw 48 55 60 64
python3 host/test_audio.py firmware/build/host
python3 host/test_m2.py firmware/build/host
python3 host/test_m3.py firmware/build/host
python3 host/test_m4.py firmware/build/host
python3 host/test_m5.py firmware/build/host
python3 host/test_companion.py "firmware/build/host/gravitone prism_host"
python3 host/test_banks.py "firmware/build/host/gravitone prism_host"
python3 host/test_performance.py "firmware/build/host/gravitone prism_host"
python3 host/test_safe_budget.py "firmware/build/host/gravitone prism_host"
python3 host/test_worker_replay.py "firmware/build/host/gravitone prism_host"
python3 host/test_mpe.py "firmware/build/host/gravitone prism_host"
python3 host/test_panel_sculpt.py "firmware/build/host/gravitone prism_host"
python3 host/test_oct_bend.py "firmware/build/host/gravitone prism_host"
python3 host/test_patch_gain.py "firmware/build/host/gravitone prism_host"
python3 host/test_live_switch.py "firmware/build/host/gravitone prism_host"
python3 host/test_arp_slide.py "firmware/build/host/gravitone prism_host"
${CC:-cc} -std=c11 -Wall -Wextra -Werror -I third_party/fm1-base/include -I third_party/fm1-base/lib host/test_peer.c -o firmware/build/host/test-peer
firmware/build/host/test-peer
