<!-- SPDX-License-Identifier: GPL-3.0-only -->
# Gravitone Prism

[**Patch previews**](https://roterodamus.github.io/Gravitone-Prism/previews.html) · [**Manual**](https://roterodamus.github.io/Gravitone-Prism/manual.html) · [**Install firmware**](https://roterodamus.github.io/Gravitone-Prism/install/)

Gravitone Prism is an original polyphonic synthesizer for the M-VAVE FM-1. The beta includes sixteen models on OSC1 and eight each on OSC2 and OSC3, patch sculpting, lower-zone MPE, a dual-core voice engine, a ten-slot modulation matrix, chord strum, an arpeggiator, and four patch banks. The offline site includes patch previews, a quick manual, an installer, editor, patch manager, and emulator. See the [user guide](docs/GUIDE.md) for panel controls and sound design.

## Install the beta

Back up your FM-1 and install m-bootloader for USB recovery with [M-Flasher](https://github.com/jvitkauskas/m-flasher). If m-bootloader is already installed, you can keep it in place. The Gravitone installer updates the app while preserving the installed bootloader.

Open the extracted installer in Chrome or Edge and connect one FM-1 by USB. The optional factory preset step writes [66 original presets by Roterodamus](patches/factory/README.md) over Bank A after the update. If the browser cannot update your stock firmware, install the Gravitone .fwsc with M-Flasher and import the Bank A file through Patch Manager. For stock recovery, use official firmware with M-Flasher. A full stock restore can replace the installed bootloader.

## Build 1.0.0-beta.1

From the repository root on Linux x86-64, with Python 3.12+, a C compiler, Pillow, Node, and Emscripten 6.0.10 on PATH:

```sh
git submodule update --init --recursive
sh third_party/fm1-base/tools/setup_toolchain.sh --only jieli,ac79-sdk
sh tools/verify.sh
```

If you already have the reference SDK, use `--only jieli` for setup and set `AC79_SDK` to its checkout before building the device package.

The device package is `firmware/build/gravitone prism.fwsc`. Open `build/site/install/index.html` in Chrome or Edge, or extract `build/gravitone-1.0.0-beta.1-offline.zip` and open the installer inside it. The site also includes the guide, emulator and patch manager. Open the extracted `patches.html` to manage banks offline. See [patch formats](docs/PATCH-FORMAT.md) for interchange and capacity. Serve the site on localhost to run its emulator or companion page.

The host tests also build a standalone WAV renderer. For example, run `firmware/build/host/prism-render chord.wav saw 48 55 60 64`. Use the native renderer for offline WAV captures. The emulator follows the panel controls. Hold GLO to try Sculpt or open GLO → MIDI to configure expression. See the [documentation index](docs/README.md).

Edit `firmware/engine/params.tsv` and run `python3 tools/gen_params.py` to regenerate the C parameter and knob mapping, website data, and [parameter documentation](docs/PARAMS.md).

The parameter panel uses Tiny5 for text and Bitcount SmallSquares for the four knob labels. Both fonts use SIL OFL 1.1. See [Licensing](LICENSING.md) and [Credits](CREDITS.md).
