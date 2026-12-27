// SPDX-License-Identifier: GPL-3.0-only
import assert from "node:assert/strict";
import {readFileSync} from "node:fs";
import {Script} from "node:vm";
import {patchSlots, patchRoom, encodePatch, decodePatch, encodeBank, decodeBank, patchSysex,
  readPatchSysex, normalizePatch} from "../web/patch-format.js";
import {zip, unzip} from "../third_party/fm1-base/web/companion/zip.js";
import {startEmu} from "../third_party/fm1-base/tests/emu_harness.mjs";

const params = JSON.parse(readFileSync("web/params.json")).parameters;
const schema = new Map(params.map(x => [x.id, x]));
assert.deepEqual(normalizePatch({name:"Global",values:{642:3,643:1,644:1,645:1,646:3,647:1,648:1,649:3}}, schema).values, {});
for (const model of [8, 9, 10, 11, 12, 13, 14, 15]) {
  const values = {21: model, 51: 83, 52: 19};
  const source = {name: "OSC1 audition", values};
  assert.deepEqual(decodePatch(encodePatch(source, schema), schema).values, values);
  assert.deepEqual(readPatchSysex(patchSysex(source, schema), schema).values, values);
}
assert.equal(schema.get(29).max, 7);
assert.equal(schema.get(37).max, 7);
const original = {name:"Bell", values:{1:80, 9:100, 999:42}, flags:3};
const patch = normalizePatch(original, schema);
const binary = encodePatch(original, schema);
assert.deepEqual(decodePatch(binary, schema), patch);
assert.deepEqual(readPatchSysex(patchSysex(original, schema), schema), patch);
const plate = {name:"Plate", values:{546:40, 650:1, 651:77, 652:92, 653:55, 654:30}};
assert.deepEqual(decodePatch(encodePatch(plate, schema), schema).values, plate.values);
assert.deepEqual(readPatchSysex(patchSysex(plate, schema), schema).values, plate.values);
for (const model of [4, 5]) {
  const patch = {name:"Reverb", values:{650:model}};
  assert.deepEqual(readPatchSysex(patchSysex(patch, schema), schema).values, patch.values);
}
const bad = binary.slice(); bad[28] ^= 1;
assert.throws(() => decodePatch(bad, schema), /CRC/);
const slots = Array(patchSlots).fill(null);
slots[0] = slots[127] = patch;
const bank = encodeBank(slots, schema);
assert.deepEqual(decodeBank(bank, schema), slots);
assert.throws(() => decodeBank(bank.slice(0, -1), schema));
const dense = normalizePatch({name:"dense",values:Object.fromEntries(params.map(x => [x.id, x.default !== x.min ? x.min : x.max]))}, schema);
assert(encodePatch(dense, schema).length < 2304);
assert(encodeBank(Array(patchSlots).fill(patch), schema).length < patchRoom);
assert.throws(() => encodeBank(Array(patchSlots).fill(dense), schema), /limit/);
const backup = zip([{name:"bank-A.prb",data:bank}]);
assert.deepEqual((await unzip(backup))[0].data, bank);

const page = readFileSync("build/site/patches.html", "utf8");
assert(!page.includes("/*PATCH_"), "offline template filled");
assert(!/script[^>]+src=/.test(page), "offline page has no external scripts");
const script = page.match(/<script>([\s\S]*)<\/script>/)[1];
new Script(script);
const emulator = readFileSync("build/site/emu/index.html", "utf8");
assert(emulator.includes('href="../panel.css"'), "emulator uses the shared panel stylesheet");
assert(emulator.includes('class="wordmark compact"'), "emulator displays the Gravitone wordmark");
assert(!emulator.includes("audition/"), "emulator omits reverb auditions");
assert(emulator.includes('id="load-factory"'), "emulator offers the factory bank");
const {loadEmulatorFactoryBank} = await import("../build/site/emu/emulator-factory.js");
const midi = await import("../build/site/emu/parts/midi.js");
const emu = await startEmu("build/site/emu");
emu.run(700);
midi.attach({
  id: "bank-test",
  post(message) {
    emu.send({type:"app", part:"midi", ...message});
    emu.run(28);
    for (const reply of emu.take("midi")) midi.message(reply);
  },
});
const originalFetch = globalThis.fetch;
globalThis.fetch = async (url) => {
  assert.equal(url, "../firmware/bank-A.prb");
  return new Response(readFileSync("build/site/firmware/bank-A.prb"));
};
try {
  let written = 0;
  await loadEmulatorFactoryBank(at => { written = at; });
  assert.equal(written, readFileSync("patches/factory/bank-A.prb").length);
} finally {
  globalThis.fetch = originalFetch;
}
console.log("Emulator factory bank upload and exact readback passed");
console.log("Patch CRC, SysEx, 128 slots, ZIP and self-contained editor scripts passed");

// Exercise the same helpers embedded in the offline editor with a slow transport.
const {liveEdits, bindRange} = new Script(readFileSync("web/live-edit.js", "utf8") +
  "\n;({liveEdits, bindRange})").runInNewContext();
const sent = [], accepted = [], history = [], errors = [];
const edits = liveEdits(message => errors.push(message));
let release, value = 0;
const gate = new Promise(resolve => { release = resolve; });
const slider = {}, number = {};
bindRange(slider, number, (v, snapshot) => {
  if (value === v) return false;
  if (snapshot) history.push(value);
  value = v;
  edits.write(9, async () => { sent.push(v); await gate; return v; }, v => accepted.push(v));
  return true;
});
slider.value = 1; slider.oninput();
await Promise.resolve();
for (let i = 2; i <= 100; i++) { slider.value = i; slider.oninput(); }
slider.onchange();
assert(edits.owns(9));
release();
await edits.flush();
assert.deepEqual(sent, [1, 100]);
assert.deepEqual(accepted, [100]);
assert.deepEqual(history, [0]);
assert.equal(number.value, 100);
assert(!edits.owns(9));
edits.write(1, async () => { throw Error("offline"); }, assert.fail);
slider.value = 50; slider.onchange();
await edits.flush();
assert.deepEqual(errors, ["offline"]);
assert.deepEqual(history, [0, 100]);
assert.deepEqual(accepted, [100, 50]);
