#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
set -eu
cd "$(dirname "$0")/.."
sh tools/test.sh
python3 third_party/fm1-base/tools/build.py firmware
python3 third_party/fm1-base/tools/build.py firmware --web
node host/test_web.mjs
python3 tools/make_site.py
node host/test_installer.mjs
node host/test_patches.mjs
node host/test_sculpt.mjs
