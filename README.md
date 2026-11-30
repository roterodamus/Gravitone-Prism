<!-- SPDX-License-Identifier: GPL-3.0-only -->
# Gravitone

Gravitone is an original synthesizer firmware for the M-VAVE FM-1. M8.7 raises the voice-slot ceiling to 32 and adds integer-phase XMOD for eligible sine patches. Gravitone starts in Unsafe load mode. Select Safe in GLO → Performance when you want the more conservative cap for that session. M8.3 reduces CPU use with shared filters for centered sine unison and lookup tables. M8.2 introduces new four-column parameter pages. M8.1 adds a 16-voice ceiling, pooled delay memory and global performance controls. M8 adds a faster voice path, cost-based scheduling on both cores and live render profiling. M7.1 added Side chord mode and multi-button chord voicing. M7 introduced the arpeggiator, global settings and optional knob acceleration. The offline patch manager handles four banks and supports live companion editing. See [SPEC](docs/SPEC.md) for the full target and [HARDWARE-TEST](docs/HARDWARE-TEST.md) for the device checklist.

## Build M8.7

From the repository root on Linux x86-64, with Python 3.12+, a C compiler, Pillow, Node, and Emscripten 6.0.10 on PATH:

```sh
git submodule update --init --recursive
sh third_party/fm1-base/tools/setup_toolchain.sh --only jieli,ac79-sdk
python3 tools/gen_splash.py
python3 tools/gen_panel_fonts.py
sh tools/test.sh
python3 third_party/fm1-base/tools/build.py firmware
python3 third_party/fm1-base/tools/build.py firmware --web
node host/test_web.mjs
python3 tools/make_site.py
```

If you already have the reference SDK, use `--only jieli` for setup and set `AC79_SDK` to its checkout before building the device package.

The device package is `firmware/build/gravitone.fwsc`. Open `build/site/install/index.html` in Chrome or Edge, or extract `build/gravitone-m8.7-offline.zip` and open the installer inside it. The site also includes the guide, emulator and patch manager. Open the extracted `patches.html` to manage banks offline. See [patch formats](docs/PATCH-FORMAT.md) for interchange and capacity. Serve the site on localhost to run its emulator or companion page.

The host tests also build a standalone WAV renderer. For example, run `firmware/build/host/prism-render chord.wav saw 48 55 60 64`. It accepts one to thirty-two MIDI notes and any of the twenty models. Use `fm`, `string`, `supersaw`, or `formant` to audition the expanded paths.

Edit `firmware/engine/params.tsv` and run `python3 tools/gen_params.py` to regenerate the C parameter and knob mapping, website data, and [parameter documentation](docs/PARAMS.md).

The parameter panel uses LCDDot Regular by BLackX (CC BY-SA 3.0) and Bitcount by the Bitcount Project Authors (SIL OFL 1.1). See [Licensing](LICENSING.md) and [Credits](CREDITS.md).
