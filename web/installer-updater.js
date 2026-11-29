// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2026 Charles Vestal
// Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
// Adapted from fm1-base web/fm1ota.js, with Gravitone's flash check.

class PrismUpdater extends Updater {
  constructor(access, log) {
    super(access, log);
    this.classic = true;
  }

  async bootStages(image, product, step) {
    const dev = await this.waitFor((id) => !IS_OTA(id) && id.text === product, 40000);
    if (!dev) throw fail("noreturn", "The FM-1 did not return after the firmware install.");
    try {
      const chip = await prismFlashChip(dev.link);
      if (chip !== "856014") {
        const detail = chip && chip !== "000000" ? ` JEDEC ID ${chip}.` : "";
        throw fail("bootrefused", "m-bootloader requires a verified Puya P25Q80.", detail);
      }
      step("bootstart");
      dev.link.send(UPGRADE);
      await sleep(2000);
      const result = await this.serve(dev.link, image, 0xE0000000, 8000);
      if (!result.finished) {
        throw fail("bootrefused", `m-bootloader transfer ended after ${result.served} requests.`);
      }
    } finally {
      dev.link.close();
    }
    step("bootwrite");
    await sleep(3000);
    const back = await this.waitFor((id) => !IS_OTA(id) && id.text === product, 40000);
    if (!back) throw fail("noreturn", "The FM-1 did not return after the bootloader install.");
    back.link.close();
    step("bootdone", back.id.text);
    return back.id.text;
  }
}

async function prismFlashChip(link) {
  const tag = [0x7D, 0x4C, 0x47];
  link.drain();
  if (!link.send([0xF0, ...tag, 0xF7])) return null;
  const end = Date.now() + 4000;
  let chip = null;
  while (Date.now() < end) {
    const packet = await link.read(end - Date.now());
    if (!packet) break;
    if (!tag.every((byte, i) => packet[i + 1] === byte) || packet.at(-1) !== 0xF7) continue;
    const line = String.fromCharCode(...packet.slice(4, -1));
    if (line === "end") return chip;
    const report = /^(?:PRISM|GRAVITONE) FLASH ([0-9A-F]{6})$/.exec(line);
    if (report) {
      if (chip && chip !== report[1]) return null;
      chip = report[1];
    }
  }
  return null;
}
