#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
set -eu
cd "$(dirname "$0")/.."
python3 tools/gen_params.py --check
python3 third_party/fm1-base/tools/build.py firmware --host
firmware/build/host/prism-fm1_host firmware/tests/m0.txt firmware/build/host
python3 host/test_audio.py firmware/build/host
python3 host/test_companion.py firmware/build/host/prism-fm1_host
