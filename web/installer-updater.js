// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2026 Charles Vestal
// Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
// Gravitone's adapter around the fm1-base OTA updater.

function isPrismAppImage(image) {
  const entries = ufwEntries(image);
  const loader = entries[100];
  return Object.keys(entries).length === 2 && !!entries[0] && !!loader &&
    hasLoader(image.subarray(loader.off, loader.off + loader.len));
}

class PrismUpdater extends Updater {
  constructor(access, log) {
    super(access, log);
    this.classic = true;
  }

  async write(ota, image, step) {
    if (ota.id.text !== "ota-FM-1_900" || !isPrismAppImage(image)) {
      ota.link.close();
      throw fail("foreign", "The Felucca app loader is required.", ota.id.text);
    }
    return super.write(ota, image, step);
  }

  async settle(back, product, ms) {
    await super.settle(back, product, ms);
    if (back.id.text === product) this.installedPort = back.name;
  }
}
