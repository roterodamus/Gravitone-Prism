<!-- SPDX-License-Identifier: GPL-3.0-only -->
# Gravitone Prism

[**Patch previews**](https://roterodamus.github.io/Gravitone-Prism/previews.html) · [**Manual**](https://roterodamus.github.io/Gravitone-Prism/manual.html) · [**Install firmware**](https://roterodamus.github.io/Gravitone-Prism/install/)

Gravitone Prism is an original polyphonic synthesizer for the M-VAVE FM-1. It includes sixteen models on OSC1 and eight each on OSC2 and OSC3, patch sculpting, lower-zone MPE, a dual-core voice engine, a ten-slot modulation matrix, chord strum, an arpeggiator, and four patch banks. The offline site includes patch previews, a quick manual, an installer, editor, patch manager, and emulator. See the [user guide](docs/GUIDE.md) for panel controls and sound design.

## Install Gravitone Prism

Back up your FM-1 and install m-bootloader for USB recovery with [M-Flasher](https://github.com/jvitkauskas/m-flasher). If m-bootloader is already installed, you can keep it in place. The Gravitone installer updates the app while preserving the installed bootloader.

Already running Gravitone Prism? Open [Install Factory Bank A](https://roterodamus.github.io/Gravitone-Prism/install/#factory-bank) to install presets without flashing firmware. Back up Bank A first. The same button is available in the offline installer.

Open the extracted installer in Chrome or Edge and connect one FM-1 by USB. The optional factory preset step writes [original presets by Roterodamus](patches/factory/README.md) over Bank A after the update. If the browser cannot update your stock firmware, install the Gravitone .fwsc with M-Flasher and import the Bank A file through Patch Manager. For stock recovery, use official firmware with M-Flasher. A full stock restore can replace the installed bootloader.

## Build 1.0.0

From the repository root on Linux x86-64, with Python 3.12+, a C compiler, Pillow, Node, and Emscripten 6.0.10 on PATH:

```sh
git submodule update --init --recursive
sh third_party/fm1-base/tools/setup_toolchain.sh --only jieli,ac79-sdk
sh tools/verify.sh
```

If you already have the reference SDK, use `--only jieli` for setup and set `AC79_SDK` to its checkout before building the device package.

The device package is `firmware/build/gravitone prism-1.0.0.fwsc`. Open `build/site/install/index.html` in Chrome or Edge, or extract `build/gravitone-1.0.0-offline.zip` and open the installer inside it. The site also includes the guide, emulator and patch manager. Open the extracted `patches.html` to manage banks offline. See [patch formats](docs/PATCH-FORMAT.md) for interchange and capacity. Serve the site on localhost to run its emulator or companion page.

The host tests also build a standalone WAV renderer. For example, run `firmware/build/host/prism-render chord.wav saw 48 55 60 64`. Use the native renderer for offline WAV captures. The emulator follows the panel controls. Hold GLO to try Sculpt or open GLO → MIDI to configure expression. See the [documentation index](docs/README.md).

Edit `firmware/engine/params.tsv` and run `python3 tools/gen_params.py` to regenerate the C parameter and knob mapping, website data, and [parameter documentation](docs/PARAMS.md).

The parameter panel uses Tiny5 for text and Bitcount SmallSquares for the four knob labels. Both fonts use SIL OFL 1.1. See [Licensing](LICENSING.md) and [Credits](CREDITS.md).

## Stable releases

Each successful release build on master publishes one [GitHub Release](https://github.com/roterodamus/Gravitone-Prism/releases) for the pushed tip. Pushes limited to `fmhub.json`, `img/hub/`, `README.md`, `CREDITS.md`, `docs/` or the build workflow skip both release and Pages deployment. Any other file in the same push triggers the normal build. The workflow starts at 1.0.0, increments the patch number and rolls 1.0.99 into 1.1.0. Use a branch for work in progress. Pull requests and manual runs produce test artifacts only.

Set `GRAVITONE_VERSION=1.0.1 sh tools/verify.sh` to reproduce a later build with the corresponding tagged source. The release builder keeps the device and package identity at `FM-1_77476`. Check the downloaded files with `sha256sum -c SHA256SUMS`. For rollback, select the previous release's offline installer and back up your patches first.
