// SPDX-License-Identifier: GPL-3.0-only
import assert from "node:assert/strict";
import {mkdirSync, readFileSync, writeFileSync} from "node:fs";
import {decodeBank, encodeBank, normalizePatch, patchSlots} from "../web/patch-format.js";

const fields = new Map(JSON.parse(readFileSync(new URL("../web/params.json", import.meta.url))).parameters.map(p => [p.key, p]));
const schema = new Map([...fields.values()].map(p => [p.id, p]));
const models = ["SINE", "TRI", "SAW", "PULSE", "SAW BLEND", "FORMANT", "STRING", "FM 2OP"];
const names = [
  ["Pure Sine", "Soft Triangle", "Plain Saw", "Narrow Pulse", "Warm Blend", "Open Vowel", "Dry Pluck", "FM Bells"],
  ["Octave Organ", "Velvet Keys", "Twin Reed", "Square Brass", "Soft Strings", "Vowel Choir", "Pluck Octaves", "Chime Layer"],
  ["Orbit Keys", "Glass Reed", "Phase Brass", "Pulse Drift", "Split Strings", "Vowel Motion", "Pluck Current", "Metal Current"],
  ["Prism Aurora", "Prism Tide", "Prism Brass", "Prism Circuit", "Prism Atlas", "Prism Choir", "Prism Strings", "Prism Matrix"],
];
const bank = Array(patchSlots).fill(null);
for (let tier = 0; tier < names.length; tier++) {
  for (let i = 0; i < models.length; i++) {
    const params = {
      POLY: 6, OSC1_MODEL: models[i], OSC1_LEVEL: tier ? 64 : 84,
      OSC1_P1: [50, 50, 50, 50, 46, 31, 68, 34][i],
      OSC1_P2: [50, 50, 50, 50, 50, 62, 42, 43][i],
      OSC1_WIDTH: 30, CUTOFF: [91, 85, 67, 74, 73, 82, 88, 85][i],
      ATTACK: [0, 3, 0, 0, 9, 12, 0, 0][i], DECAY: i >= 6 ? 32 : 46,
      SUSTAIN: i >= 6 ? 22 : 89, RELEASE: i === 6 ? 22 : 15,
    };
    if (tier >= 1) Object.assign(params, {
      OSC2_MODEL: ["SINE", "SINE", "TRI", "PULSE", "SAW BLEND", "TRI", "SINE", "SINE"][i],
      OSC2_LEVEL: 34, OSC2_COARSE: [12, -12, 0, -12, 0, 0, 12, 12][i],
      OSC2_FINE: i === 4 ? -9 : 4, OSC2_WIDTH: 53,
      F1_KEY: 21, RESONANCE: 13,
    });
    if (tier >= 2) Object.assign(params, {
      OSC3_MODEL: ["TRI", "SINE", "SINE", "TRI", "TRI", "SINE", "SINE", "TRI"][i],
      OSC3_LEVEL: 25, OSC3_COARSE: [7, 7, 12, 0, -12, 12, -12, 7][i],
      FM_2_1: 20 + i * 4, FM_TYPE_2_1: i === 3 || i === 7 ? "XMOD" : "FM",
      DEPTH: 66, RATE: 39, MOD1_SRC: "LFO1",
      MOD1_DEST: i === 3 ? "OSC1_WIDTH" : "CUTOFF", MOD1_AMT: 17,
      DELAY_MIX: 17 + i, DELAY_FEEDBACK: 36,
    });
    if (tier === 3) Object.assign(params, {
      FILTER_ROUTE: i % 2 ? "STEREO" : "PARA MIX",
      F2_MODEL: i % 2 ? "BIQUAD" : "MOOG", F2_CUTOFF: 59 + 2 * i,
      F3_ENABLE: "ON", F3_CUTOFF: 74, F3_RESONANCE: 14,
      FM_3_2: 22 + 3 * i, FM_1_3: 16 + 4 * i,
      DIST_TYPE: i % 2 ? "SOFT" : "LIGHT", DIST_INTENSITY: 35, DIST_MIX: 45,
      REVERB_MIX: 24 + i, REVERB_DECAY: 63, CHORUS_MIX: 13,
      MAC1_1_DEST: "FM_2_1", MAC1_1_AMT: 37, MAC2_1_DEST: "REVERB_MIX", MAC2_1_AMT: 32,
      MAC3_1_DEST: "F2_CUTOFF", MAC3_1_AMT: 30, MAC4_1_DEST: "DIST_MIX", MAC4_1_AMT: 32,
      MOD2_SRC: "VELOCITY", MOD2_DEST: "F2_CUTOFF", MOD2_AMT: 15,
    });
    const name = names[tier][i];
    const values = {};
    for (const [key, raw] of Object.entries(params)) {
      const field = fields.get(key);
      assert(field, key);
      const value = typeof raw !== "string" ? raw : key.endsWith("_DEST")
        ? fields.get(raw)?.id : field.enum.indexOf(raw);
      assert(Number.isInteger(value) && value >= field.min && value <= field.max, `${name} / ${key}: ${raw}`);
      values[field.id] = value;
    }
    bank[96 + tier * 8 + i] = normalizePatch({name, values}, schema);
  }
}
const encoded = encodeBank(bank, schema);
assert.deepEqual(decodeBank(encoded, schema), bank);
mkdirSync("build/osc-index", {recursive: true});
writeFileSync("build/osc-index/bank-D.prb", encoded);
writeFileSync("build/osc-index/patches.json", JSON.stringify(bank, null, 2) + "\n");
console.log(`Validated ${bank.filter(Boolean).length} patches in D096–D127, ${encoded.length} bytes`);
