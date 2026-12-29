#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
set -eu
cd "$(dirname "$0")/.."
python3 tools/test_release.py
sh tools/test.sh
python3 tools/build_release.py
python3 tools/build_release.py --web
node host/test_web.mjs
python3 tools/make_site.py
node host/test_installer.mjs
node host/test_patches.mjs
node host/test_sculpt.mjs
