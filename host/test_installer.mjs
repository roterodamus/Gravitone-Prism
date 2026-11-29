// SPDX-License-Identifier: GPL-3.0-only
import assert from "node:assert/strict";
import { createHash } from "node:crypto";
import { readFileSync } from "node:fs";
import { runInNewContext } from "node:vm";

const read = (path) => readFileSync(new URL(`../${path}`, import.meta.url), "utf8");
const libraries = ["fm1ports.js", "fm1ota.js"].map(name =>
  read(`third_party/fm1-base/web/${name}`).replace(/^import .*$/gm, "").replace(/^export\s+/gm, ""));
const adapter = read("web/installer-updater.js");
const { PrismUpdater, UPGRADE } = runInNewContext(
  [...libraries, adapter, "({ PrismUpdater, UPGRADE })"].join("\n"),
  { setTimeout: callback => callback() }
);
const diagnosticRequest = [0xF0, 0x7D, 0x4C, 0x47, 0xF7];
const line = text => [0xF0, 0x7D, 0x4C, 0x47, ...Buffer.from(text), 0xF7];
const html = read("build/site/install/index.html");
const meta = JSON.parse(/^const meta = (.*);$/m.exec(html)[1]);
const identity = { text: meta.product, model: "FM-1" };

const device = (report) => {
  const sent = [];
  const link = {
    sent,
    closed: false,
    drain() {},
    send(message) { sent.push(Array.from(message)); return true; },
    async read() { return report.shift() ?? null; },
    close() { this.closed = true; },
  };
  return { id: identity, link };
};

const updater = new PrismUpdater({});
const classic = device([]);
updater.serve = async (_link, _image, address, _idle, _progress, options) => {
  assert.equal(address, 0xF0000000);
  assert.equal(options.fast, false);
  return { finished: true };
};
const stages = [];
const firmware = Buffer.from("FELUCCA-LOADER-1");
await updater.write(classic, firmware, (phase, mode) => stages.push([phase, mode]));
assert.deepEqual(stages, [["mode", "classic"]]);
assert.deepEqual(classic.link.sent, [Array.from(UPGRADE)]);

for (const report of [
  [line("PRISM FLASH B36014"), line("end")],
  [line("PRISM FLASH 000000"), line("end")],
  [line("end")],
  [line("PRISM FLASH 856014")],
  [line("PRISM FLASH 856014"), line("PRISM FLASH B36014"), line("end")],
]) {
  const target = device(report);
  updater.waitFor = async () => target;
  updater.serve = () => assert.fail("ineligible chip must never enter the bootloader writer");
  await assert.rejects(updater.bootStages([], identity.text, () => {}), { code: "bootrefused" });
  assert.deepEqual(target.link.sent, [diagnosticRequest]);
  assert(target.link.closed);
}

const boot = device([line("no crash recorded"), line("GRAVITONE FLASH 856014"), line("end")]);
const back = device([]);
const returns = [boot, back];
updater.waitFor = async (filter) => {
  assert(!filter({ text: "FM-1_4900", model: "FM-1" }));
  assert(filter(identity));
  return returns.shift();
};
updater.serve = async (link, image, address) => {
  assert.equal(link, boot.link);
  assert.equal(image, firmware);
  assert.equal(address, 0xE0000000);
  return { finished: true };
};
const bootStages = [];
await updater.bootStages(firmware, identity.text, phase => bootStages.push(phase));
assert.deepEqual(boot.link.sent, [diagnosticRequest, Array.from(UPGRADE)]);
assert.deepEqual(bootStages, ["bootstart", "bootwrite", "bootdone"]);
assert(boot.link.closed && back.link.closed);

const payload = Buffer.from(meta.boot.pkg.split(",")[1], "base64");
const source = readFileSync(new URL(`../third_party/fm1-base/web/m-bootloader/fm1-uboot-${meta.boot.version}.fwsc`, import.meta.url));
assert.deepEqual(payload, source);
assert.equal(meta.boot.sha256, createHash("sha256").update(source).digest("hex"));
assert.equal(read("build/site/licences/MIT-m-bootloader.txt"), read("third_party/fm1-base/web/m-bootloader/LICENSE"));
assert.match(html, /new PrismUpdater\(midi, lg\)/);
assert.match(html, /type="checkbox" id="mboot">/);
assert.equal((html.match(/data-t="stockboot"/g) ?? []).length, 2);
assert.match(html, /Flashing the stock firmware also restores the M-VAVE bootloader/);
assert.match(html, /await confirmed\(withBoot, isStock\)/);
const confirmation = /^function confirmed\([\s\S]+?^}/m.exec(html)[0];
const controls = { confirm: { showModal() {}, addEventListener() {} } };
const confirmInstall = runInNewContext(confirmation + "\nconfirmed", {
  $: id => controls[id] ??= {},
});
void confirmInstall(false, true);
assert.equal(controls.confirmstock.hidden, false);
void confirmInstall(false, false);
assert.equal(controls.confirmstock.hidden, true);
console.log("Installer: classic transfer, Puya-only boot step, offline package, MIT notice and stock restore warning passed");
