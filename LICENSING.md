<!-- SPDX-License-Identifier: GPL-3.0-only -->
# Licensing

Gravitone's original code, website and generated parameter metadata are GPL-3.0-only. See [LICENSE](LICENSE).

[fm1-base](third_party/fm1-base) and its pinned [felucca-bsp](third_party/fm1-base/bsp) submodule retain their per-file licences and notices. The site assembles fm1-base's MPL-2.0 installer template with its `fm1ota.js`, `fm1pkg.js` and `fm1ports.js` libraries using fm1-base's own inlining helper. Its generated emulator and generic companion pages also retain their upstream terms. The offline patch manager inlines the MPL-2.0 `fm1ports.js`, `companion/companion.js` and `companion/zip.js` with their original notices. See fm1-base's [licensing inventory](third_party/fm1-base/LICENSING.md) for file-level notices, including the own Bluetooth stack and the Apache-2.0 and BSD-2-Clause components.

Barlow and Terminus fonts in the firmware and Barlow's website fonts are SIL OFL 1.1. The three AC79 SDK packaging files come from JieLi's Apache-2.0 SDK and are fetched at build time. The own Bluetooth stack leaves JieLi's Bluetooth libraries out of the linked image. The offline archive includes the applicable licence texts.

The installer-specific adapter in `web/installer-updater.js` is MPL-2.0. The optional [m-bootloader 2.4](https://github.com/jvitkauskas/m-bootloader/releases/tag/v2.4) package by Julius Vitkauskas is MIT. The site ships fm1-base's unmodified copy as a separate package and embeds it for offline use. Its copyright and MIT licence text accompany both forms in `licences/MIT-m-bootloader.txt`.

The stock restore uses a package obtained separately from M-VAVE. The project uses [CoralFlower](https://github.com/FicusFicusov/CoralFlower) and [InfeKt-FM1](https://github.com/j0kerpack/InfeKt-FM1), including the owner's local fork, as design references. See [Copied code](docs/COPIED-CODE.md) for their reuse record.

The M8.2 parameter panel uses two separately licensed font assets. BLackX's LCDDot Regular and the repaired and thresholded LCDDot derivatives use [CC BY-SA 3.0 Unported](https://creativecommons.org/licenses/by-sa/3.0/legalcode). Bitcount SmallSquares and its thresholded bitmaps use SIL OFL 1.1. The font sources and notices are under `docs/gravitone_ui_assets/fonts/`. The generator puts a notice beside each bitmap header, and the offline archive carries both font notices.
