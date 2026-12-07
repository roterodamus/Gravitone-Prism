// SPDX-License-Identifier: GPL-3.0-only
import assert from "node:assert/strict";
import { mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { resolve } from "node:path";
import { groups, expansionGroups, matrixGroups } from "../patches/bank-c.mjs";
import { encodeBank, decodeBank, patchRoom, patchSlots, normalizePatch } from "../web/patch-format.js";
import { zip, unzip } from "../third_party/fm1-base/web/companion/zip.js";

const rows = JSON.parse(readFileSync(new URL("../web/params.json", import.meta.url))).parameters;
const fields = new Map(rows.map(p => [p.key, p]));
const schema = new Map(rows.map(p => [p.id, p]));
const utf8 = text => new TextEncoder().encode(text);
const full = process.argv.includes("--full");
const expanded = full || process.argv.includes("--expanded");
const folder = resolve(process.argv.slice(2).find(arg => !arg.startsWith("--"))
  ?? (full ? "build/bank-c-full" : expanded ? "build/bank-c-expanded" : "build/bank-c"));
const patches = [];
const selectedGroups = [...groups, ...(expanded ? expansionGroups : []), ...(full ? matrixGroups : [])];
for (const [family, entries] of selectedGroups) {
  for (const { name, cue, params, macroGuide } of entries) {
    assert.match(name, /^[ -~]{1,16}$/);
    const values = {};
    for (const [key, raw] of Object.entries(params)) {
      const field = fields.get(key);
      const what = name + " / " + key + " = " + raw;
      assert(field && !/^(?:GLOBAL|CHORD)_/.test(key), what);
      let value = raw;
      if (typeof raw === "string") {
        if (key.endsWith("_DEST")) {
          assert(fields.get(raw)?.mod, what);
          value = fields.get(raw).id;
        } else {
          assert(field.enum.includes(raw), what);
          value = field.enum.indexOf(raw) + field.min;
        }
      }
      assert(Number.isInteger(value) && value >= field.min && value <= field.max, what);
      values[field.id] = value;
    }
    const patch = normalizePatch({ name, values, tags: [family] }, schema);
    const slot = "C" + String(patches.length + 1).padStart(3, "0");
    const assignments = macroGuide?.map((_, index) => {
      const maps = [];
      for (let map = 1; map <= 8; map++) {
        const prefix = `MAC${index + 1}_${map}`;
        const key = params[prefix + "_DEST"];
        if (key) {
          const field = fields.get(key);
          const amount = patch.values[fields.get(prefix + "_AMT").id];
          assert(amount && patch.values[fields.get(prefix + "_DEST").id], name + " / " + prefix);
          maps.push({target: key, page: field.group, name: field.name, amount, polarity: params[prefix + "_POL"]});
        }
      }
      assert(maps.length >= (patches.length >= 96 ? 8 : 1), name);
      assert.equal(new Set(maps.map(map => map.target)).size, maps.length, name);
      return maps;
    });
    if (patches.length >= 64) assert.equal(assignments.length, 4, name);
    const macros = macroGuide?.map(key => {
      const field = fields.get(key);
      return field ? `${field.group} ${field.name.toLowerCase()}` : key;
    });
    patches.push({ slot, family, cue, macros, assignments, ...patch });
  }
}
const count = full ? 128 : expanded ? 96 : 64;
assert.equal(patches.length, count);
assert.equal(new Set(patches.map(p => p.name)).size, count);
assert.equal(new Set(patches.map(p => JSON.stringify(p.values))).size, count);
if (expanded) assert(patches.slice(80, 96).every(patch => patch.family === "Macro Pad"));
const slots = [...patches, ...Array(patchSlots - patches.length).fill(null)];
const binary = encodeBank(slots, schema);
assert(binary.byteLength <= patchRoom);
const decoded = decodeBank(binary, schema);
for (const [i, patch] of decoded.entries())
  assert.deepEqual(patch, i < count ? { ...normalizePatch(slots[i], schema), tags: [] } : null);

const metadata = Object.fromEntries(patches.map(p => [p.slot, {tags:p.tags}]));
const manifest = { format:"prism-bank", version:1, metadata };
const archive = zip([{name:"bank-C.prb", data:binary}, {name:"banks.json", data:utf8(JSON.stringify(manifest))}]);
const files = await unzip(archive);
assert.deepEqual(files.find(f => f.name === "bank-C.prb").data, binary);

mkdirSync(folder, {recursive:true});
writeFileSync(resolve(folder, "bank-C.prb"), binary);
writeFileSync(resolve(folder, "gravitone-bank-c.zip"), archive);
writeFileSync(resolve(folder, "patches.json"), JSON.stringify(patches, null, 2) + "\n");
const guide = [
  "# Gravitone Bank C", "",
  `${count} original patches for M8.9.6. Slots C001–C${String(count).padStart(3, "0")} are occupied.`, "",
  ...(expanded ? ["C065–C080 are basses, leads, keys and sequences. C081–C096 are pads. Each has four assigned HOME macros.", ""] : []),
  ...(full ? ["C097–C128 have eight maps on each of the four HOME macros. See MACRO-MAPS.md for the destinations, amounts and polarities.", ""] : []),
  "Start at moderate MASTER volume. The cues describe what to play or turn. Polyphony depends on the engine rate and guard.", "",
  "To audition in Patch Manager, select local bank C before importing the ZIP. Import replaces that local bank, and the separate device upload replaces the entire physical bank. Keep the existing Bank C backup before any device write.", "",
  "| Slot | Patch | Family | Try this |", "| --- | --- | --- | --- |",
  ...patches.map(p => `| ${p.slot} | ${p.name} | ${p.family} | ${p.cue} |`), "",
  ...(expanded ? ["## Macro assignments", "", "| Slot | K1 | K2 | K3 | K4 |", "| --- | --- | --- | --- | --- |",
    ...patches.slice(64).map(p => `| ${p.slot} | ${p.macros.join(" | ")} |`), ""] : []),
  "Chord mode, MIDI Learn, and the global Performance settings are instrument features. The patch cues guide those checks without storing global configuration.", "",
];
writeFileSync(resolve(folder, "PATCH-GUIDE.md"), guide.join("\n"));
if (full) {
  const maps = ["# Bank C full macro maps", "",
    "C097–C128 use all eight assignments per HOME macro. Tap HOME to turn the macros. Hold HOME to inspect their maps.", ""];
  for (const patch of patches.slice(96)) {
    maps.push(`## ${patch.slot} ${patch.name}`, "", "| Knob | Map | Page | Target | Depth | Polarity |",
      "| --- | ---: | --- | --- | ---: | --- |");
    for (const [knob, entries] of patch.assignments.entries())
      for (const [map, item] of entries.entries())
        maps.push(`| K${knob + 1} | ${map + 1} | ${item.page} | ${item.name} | ${item.amount} | ${item.polarity} |`);
    maps.push("");
  }
  writeFileSync(resolve(folder, "MACRO-MAPS.md"), maps.join("\n"));
}
console.log(`${patches.length} patches, ${binary.byteLength} of ${patchRoom} bytes`);
