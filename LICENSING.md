<!-- SPDX-License-Identifier: GPL-3.0-only -->
# Licensing

Gravitone's original code, website and generated parameter metadata are GPL-3.0-only. See [LICENSE](LICENSE).

[fm1-base](https://github.com/charlesvestal/fm1-base) and its pinned [felucca-bsp](https://github.com/hugelton/felucca-bsp) submodule retain their per-file licences and notices. The site assembles fm1-base's MPL-2.0 installer template with its `fm1ota.js`, `fm1pkg.js`, `fm1ports.js`, and `companion/companion.js` libraries using fm1-base's own inlining helper. Its generated emulator and generic companion pages also retain their upstream terms. The offline patch manager inlines the MPL-2.0 `fm1ports.js`, `companion/companion.js` and `companion/zip.js` with their original notices. See fm1-base's [licensing inventory](https://github.com/charlesvestal/fm1-base/blob/e4863fab25fcb5cf2be6d625992a017e1217d781/LICENSING.md) for file-level notices, including the own Bluetooth stack and the Apache-2.0 and BSD-2-Clause components.

Barlow and Terminus fonts in the firmware and Barlow's website fonts are SIL OFL 1.1. The three AC79 SDK packaging files come from JieLi's Apache-2.0 SDK and are fetched at build time. The own Bluetooth stack leaves JieLi's Bluetooth libraries out of the linked image. The offline archive includes the applicable licence texts.

The OTA adapter in `web/installer-updater.js` remains MPL-2.0. The optional Bank A installer logic and Roterodamus’s original [factory presets](patches/factory/README.md) are GPL-3.0-only. m-bootloader and M-Flasher are separate MIT-licensed projects by Julius Vitkauskas. The Gravitone release links to M-Flasher for recovery and bootloader installation.

The stock restore uses a package obtained separately from M-VAVE. The project uses [CoralFlower](https://github.com/FicusFicusov/CoralFlower) and [InfeKt-FM1](https://github.com/j0kerpack/InfeKt-FM1), including the owner's local fork, as design references. See [Copied code](docs/COPIED-CODE.md) for their reuse record.

The parameter panel uses Tiny5 and Bitcount SmallSquares under SIL OFL 1.1. Their text bitmaps and antialiased knob-label sprites carry the same licence. The sources and notices are under `docs/design/gravitone_ui_assets/fonts/`, and the offline archive includes both notices. The web-only derivative `web/fonts/GravitoneDots.ttf` replaces the square pixel component with a circle and retains the Bitcount copyright and SIL OFL 1.1 licence.

The website wordmark uses the unmodified Font Awesome 7 Free Solid webfont (7.3.1) under SIL OFL 1.1. The upstream notice is in `web/fonts/Font-Awesome-LICENSE.txt` and in the offline archive.
