// SPDX-License-Identifier: GPL-3.0-only
import assert from "node:assert/strict";
import { mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { decodeBank, encodeBank, normalizePatch, patchSlots } from "../web/patch-format.js";

const fields = new Map(JSON.parse(readFileSync("web/params.json")).parameters.map(p => [p.key, p]));
const schema = new Map([...fields.values()].map(p => [p.id, p]));
const osc = (n, model, level, more = {}) => Object.fromEntries(
  Object.entries({ MODEL: model, LEVEL: level, ...more }).map(([key, value]) => [`OSC${n}_${key}`, value]));
const fxMix = { Delay:"DELAY_MIX", Chorus:"CHORUS_MIX", Classic:"REVERB_MIX", Phaser:"PHASER_MIX" };

// Each row specifies its own oscillator, amp and filter voicing. A row can
// choose a different internal modulation destination and a single global effect.
const families = {
  Bass: [
    ["Copper Sub", ["TRI", 80], ["SINE", 32, {COARSE:-12}], [0,32,74,13], ["MOOG",48,17,29], "CUTOFF", null, {SUB_LEVEL:13}],
    ["Acid Spring", ["SAW", 87], null, [0,28,64,11], ["DIODE",43,49,39], "RESONANCE", null, {VOICE_MODE:"LEGATO", GLIDE_MS:85, FENV_DECAY:23}],
    ["Hollow Relay", ["PULSE", 78, {WIDTH:31}], ["TRI", 27, {COARSE:-12}], [1,32,79,14], ["BIQUAD",57,18,23], "OSC1_WIDTH"],
    ["Clear Pressure", ["FM 2OP", 76, {P1:17,P2:21}], ["SINE", 30, {COARSE:-12}], [0,39,63,16], ["MOOG",69,8,13], "OSC1_P2"],
    ["Tape Lowline", ["SAW BLEND", 79, {P1:33,P2:26}], null, [3,36,81,18], ["SALLEN-KEY",47,24,24], "OSC1_P1", null, {SUB_LEVEL:27, DRIVE:19}],
    ["Octave Voltage", ["SAW", 78], ["PULSE", 24, {COARSE:12,WIDTH:42}], [0,30,68,12], ["POLYVOX",55,19,23], "OSC2_WIDTH"],
    ["FM Rubber", ["SINE", 85], ["SINE", 0, {COARSE:12}], [1,32,70,15], ["MOOG",73,12,16], "FM_2_1", null, {FM_2_1:23}],
    ["Low Orbit", ["TRI", 78], ["PULSE", 24, {COARSE:12,WIDTH:36}], [5,36,80,18], ["BIQUAD",51,24,27], "OSC2_WIDTH", ["Delay",11,218], {VOICE_MODE:"MONO LOW"}],
  ],
  Lead: [
    ["Vector Solo", ["SAW", 82], ["TRI", 32, {COARSE:12,FINE:4}], [2,35,81,20], ["MOOG",72,17,21], "OSC1_FINE", ["Delay",17,274], {VOICE_MODE:"LEGATO",GLIDE_MS:102}],
    ["Beacon Reed", ["PULSE", 75, {WIDTH:26}], ["SINE", 29], [5,36,76,23], ["SALLEN-KEY",65,21,21], "OSC1_WIDTH", ["Classic",14,57]],
    ["Amber Oboe", ["FORMANT", 73, {P1:33,P2:62}], null, [10,38,86,24], ["BIQUAD",76,13,9], "OSC1_P1", ["Delay",14,231], {POLY:4, NOISE_LEVEL:4}],
    ["Blue Arc", ["SINE", 79], ["TRI", 29, {COARSE:12}], [7,42,89,28], ["BIQUAD",83,10,8], "OSC1_FINE", ["Classic",15,61]],
    ["Alloy Glide", ["PULSE", 73, {WIDTH:40}], ["SAW", 34, {COARSE:12}], [1,33,73,16], ["DIODE",60,20,19], "OSC1_WIDTH", null, {OSC2_FINE:7,GLIDE_MS:73, VOICE_MODE:"MONO LAST"}],
    ["Step Semaphore", ["SAW BLEND", 74, {P1:43,P2:29}], ["SINE", 25, {COARSE:12}], [3,43,84,21], ["MOOG",69,13,13], "OSC1_P1", ["Delay",13,335], {VOICE_MODE:"MONO HIGH",GLIDE_MS:113,GLIDE_TYPE:"STEP"}],
    ["Phase Letter", ["SINE", 76], ["SINE", 0, {COARSE:19}], [1,40,67,22], ["BIQUAD",80,9,13], "FM_2_1", ["Delay",15,296], {FM_2_1:30,FM_TYPE_2_1:"XMOD",POLY:4}],
    ["Ribbon Brass", ["SAW", 77], ["PULSE", 27, {WIDTH:32,FINE:5}], [5,35,79,22], ["POLYVOX",52,28,30], "OSC2_WIDTH", ["Phaser",14,25]],
  ],
  Keys: [
    ["Ivory Circuit", ["FM 2OP", 79, {P1:22,P2:23}], ["SINE", 22, {COARSE:-12}], [0,56,28,30], ["BIQUAD",82,9,18], "OSC1_P2", ["Chorus",14,22]],
    ["Copper Tines", ["SINE", 80], ["SINE", 0, {COARSE:19}], [0,48,21,33], ["BIQUAD",84,8,10], "FM_2_1", ["Classic",15,47], {FM_2_1:22}],
    ["Tape Clav", ["PULSE", 77, {WIDTH:30}], ["SAW", 24], [0,35,27,13], ["DIODE",60,22,29], "OSC1_WIDTH", null, {DRIVE:24,FENV_DECAY:26}],
    ["Felt Console", ["TRI", 80], ["FM 2OP", 23, {P1:19,P2:21}], [2,61,24,30], ["MOOG",58,16,24], "OSC2_P2", ["Classic",13,52]],
    ["Porcelain Keys", ["FM 2OP", 75, {P1:34,P2:29}], ["TRI", 25, {COARSE:12}], [0,47,19,31], ["BIQUAD",87,9,11], "OSC1_P2", ["Delay",13,259]],
    ["Mellow Wurli", ["TRI", 82], ["PULSE", 29, {WIDTH:25,FINE:3}], [1,51,39,25], ["SALLEN-KEY",64,19,23], "OSC2_WIDTH", ["Phaser",12,19]],
    ["Velour Drawbars", ["SINE", 72], ["SINE", 34, {COARSE:12}], [3,38,94,15], ["BIQUAD",83,6,0], "OSC2_LEVEL", ["Chorus",19,29], {OSC3_MODEL:"SINE",OSC3_LEVEL:24,OSC3_COARSE:19,SUB_LEVEL:16}],
    ["Dusk Manual", ["PULSE", 72, {WIDTH:45}], ["TRI", 30, {COARSE:-12}], [2,35,96,16], ["BIQUAD",72,11,0], "OSC1_WIDTH", ["Chorus",17,24]],
  ],
  Pluck: [
    ["Cedar Echo", ["STRING", 85, {P1:65,P2:40}], ["TRI", 47], [0,41,27,24], ["BIQUAD",82,9,11], "OSC1_P2", ["Delay",15,272], {POLY:4}],
    ["Glass Plectrum", ["FM 2OP", 78, {P1:33,P2:27}], ["SINE", 26, {COARSE:12}], [0,34,12,24], ["BIQUAD",86,10,17], "OSC1_P2", ["Classic",15,49]],
    ["Resonant Oak", ["TRI", 87], ["PULSE", 23, {WIDTH:34}], [0,40,19,23], ["MOOG",53,32,37], "OSC2_WIDTH", null, {F1_KEY:34,FENV_DECAY:27}],
    ["Brass Wire", ["SINE", 82], ["SINE", 30, {COARSE:19,FINE:16}], [0,38,17,28], ["BIQUAD",80,11,12], "RING_LEVEL", ["Classic",14,54], {RING_LEVEL:25,RING_MIX:42}],
    ["Reed Pizz", ["PULSE", 80, {WIDTH:30}], ["TRI", 27, {COARSE:12}], [0,37,23,23], ["SALLEN-KEY",58,25,33], "OSC1_WIDTH", ["Phaser",11,20]],
    ["Cloud Mallet", ["TRI", 82], ["SINE", 23, {COARSE:24}], [0,43,14,24], ["BIQUAD",74,16,18], "OSC2_LEVEL", ["Classic",18,64], {AMP_SLOPE_D:39}],
    ["Carbon Snare", ["TRI", 74, {COARSE:-12}], ["FM 2OP", 29, {P1:35,P2:54}], [0,25,2,14], ["BIQUAD",76,17,21], "NOISE_LEVEL", null, {NOISE_LEVEL:26,NOISE_COLOR:28}],
    ["Damped Wire", ["STRING", 87, {P1:55,P2:58}], ["SINE", 43], [0,44,32,23], ["BIQUAD",77,11,10], "OSC1_P1", null, {POLY:4}],
  ],
  Pad: [
    ["Velvet Voltage", ["SAW BLEND", 76, {P1:37,P2:35}], ["TRI", 30, {FINE:-9}], [35,53,88,49], ["MOOG",53,14,15], "OSC1_P1", ["Chorus",21,17]],
    ["Starlight Scan", ["FM 2OP", 71, {P1:24,P2:24}], ["SINE", 28, {COARSE:12}], [39,53,85,54], ["BIQUAD",69,11,10], "OSC1_P2", ["Classic",20,64]],
    ["Winding Choir", ["FORMANT", 77, {P1:26,P2:52}], ["TRI", 22, {FINE:5}], [33,52,84,50], ["BIQUAD",62,10,14], "OSC1_P1", null, {POLY:4}],
    ["Silk Horizon", ["PULSE", 73, {WIDTH:31}], ["PULSE", 32, {WIDTH:61,FINE:9}], [32,48,90,46], ["BIQUAD",54,13,14], "OSC1_WIDTH", ["Chorus",18,16]],
    ["Saffron Swell", ["SAW", 76], ["TRI", 33, {COARSE:12,FINE:-7}], [40,54,84,52], ["MOOG",49,19,23], "CUTOFF", ["Classic",16,59], {FENV_ATTACK:43}],
    ["Fifth Vapor", ["SINE", 73], ["TRI", 35, {COARSE:7,FINE:6}], [45,54,91,54], ["BIQUAD",75,9,0], "OSC2_LEVEL", ["Delay",16,384]],
    ["Frozen Linen", ["TRI", 74], ["SAW BLEND", 30, {COARSE:12,P1:30,P2:25}], [32,49,86,51], ["SALLEN-KEY",60,12,19], "OSC2_P1", ["Phaser",16,13]],
    ["Afterglow", ["SAW", 73, {FINE:-5}], ["SAW", 37, {FINE:8}], [44,53,86,48], ["BIQUAD",51,16,15], "OSC2_FINE", null, {F3_ENABLE:"ON",F3_MODEL:"BIQUAD",F3_CUTOFF:65,F3_ENV:21,ENV5_ATTACK:38}],
  ],
  Poly: [
    ["Copper Choir", ["SAW", 81], ["SAW", 34, {FINE:8}], [6,43,79,23], ["MOOG",54,17,34], "OSC2_FINE", ["Chorus",15,21], {FENV_ATTACK:15}],
    ["Velvet Split", ["TRI", 80], ["PULSE", 36, {WIDTH:41}], [8,42,72,25], ["BIQUAD",59,18,23], "F2_CUTOFF", null, {FILTER_ROUTE:"SPLIT",F2_MODEL:"BIQUAD",F2_MODE:"BP",F2_CUTOFF:72,POLY:5}],
    ["Stereo Quiver", ["PULSE", 77, {WIDTH:36}], ["TRI", 31, {COARSE:12}], [5,37,80,24], ["BIQUAD",61,16,23], "F2_CUTOFF", null, {FILTER_ROUTE:"STEREO",F2_MODEL:"BIQUAD",F2_CUTOFF:78,POLY:5}],
    ["Satin Stab", ["SAW BLEND", 78, {P1:48,P2:32}], ["TRI", 29, {COARSE:-12}], [1,32,43,17], ["DIODE",55,28,36], "OSC1_P1", ["Delay",13,252]],
    ["Nacre Stack", ["SINE", 74], ["TRI", 32, {COARSE:12}], [5,38,81,25], ["BIQUAD",70,12,17], "OSC3_LEVEL", ["Chorus",15,22], {OSC3_MODEL:"SINE",OSC3_LEVEL:21,OSC3_COARSE:19}],
    ["Oxblood Chord", ["SAW", 81], ["PULSE", 30, {WIDTH:43,FINE:6}], [5,42,77,22], ["BIQUAD",62,18,21], "DIST_INTENSITY", null, {DIST_TYPE:"SOFT",DIST_INTENSITY:30,DIST_MIX:37}],
    ["Violet Brass", ["PULSE", 77, {WIDTH:45}], ["SAW", 34, {COARSE:12}], [11,40,84,26], ["POLYVOX",53,16,35], "OSC1_WIDTH", ["Classic",13,46], {FENV_ATTACK:13}],
    ["Prism Octaves", ["FM 2OP", 75, {P1:28,P2:24}], ["TRI", 31, {COARSE:-12}], [3,40,75,25], ["BIQUAD",79,16,15], "OSC1_P2", ["Phaser",13,24]],
  ],
  Arp: [
    ["Chromatic Rail", ["SAW", 84], ["TRI", 24, {COARSE:-12}], [0,28,56,15], ["MOOG",54,26,34], "CUTOFF", ["Delay",14,305], {ARP_TYPE:"UP",ARP_OCT:2,MOD_TEMPO:114}],
    ["Ticker Glass", ["FM 2OP", 79, {P1:39,P2:27}], ["SINE", 25, {COARSE:12}], [0,30,24,19], ["BIQUAD",85,9,12], "OSC1_P2", ["Classic",14,55], {ARP_TYPE:"RANDOM",ARP_GATE:39,ARP_OCT:2}],
    ["Swing Contact", ["PULSE", 83, {WIDTH:28}], null, [0,27,43,13], ["DIODE",56,31,37], "OSC1_WIDTH", null, {ARP_SWING:37,ARP_TYPE:"PLAYED",SUB_LEVEL:21}],
    ["Three Signals", ["TRI", 83], ["SINE", 29, {COARSE:12}], [0,33,42,22], ["BIQUAD",75,11,13], "OSC2_LEVEL", ["Delay",17,273], {ARP_DIV:"TRIPLET",ARP_OCT:2,ARP_TYPE:"UP DOWN"}],
    ["Chord Lantern", ["SAW", 74], ["PULSE", 29, {WIDTH:37,FINE:5}], [1,32,55,14], ["BIQUAD",58,21,25], "OSC2_WIDTH", null, {ARP_TYPE:"CHORD",ARP_LENGTH:4,ARP_STEP2:"REST",ARP_STEP3:"ACCENT"}],
    ["Mirror Steps", ["SAW BLEND", 79, {P1:42,P2:38}], ["SINE", 22], [2,32,51,16], ["SALLEN-KEY",58,18,23], "OSC1_P1", ["Phaser",16,21], {ARP_TYPE:"DOWN UP",ARP_OCT:2,ARP_GATE:62}],
    ["Orbit Counter", ["SINE", 83], ["SINE", 0, {COARSE:19}], [0,32,38,18], ["BIQUAD",81,10,12], "FM_2_1", ["Delay",13,331], {FM_2_1:26,ARP_TYPE:"DOWN",ARP_DIV:"1/2 BEAT",ARP_OCT:2}],
    ["Binary Lantern", ["PULSE", 80, {WIDTH:39}], ["TRI", 25, {COARSE:-12}], [0,27,38,13], ["MOOG",53,29,25], "OSC1_WIDTH", null, {ARP_TYPE:"UP",ARP_LENGTH:6,ARP_STEP2:"ACCENT",ARP_STEP4:"REST",ARP_STEP6:"TIE"}],
  ],
  Motion: [
    ["Bent Weather", ["TRI", 77], ["SAW", 30, {COARSE:12}], [21,44,80,34], ["MOOG",47,26,22], "CUTOFF", ["Phaser",17,19], {SHAPE:"S&GLIDE"}],
    ["Envelope Radio", ["PULSE", 82, {WIDTH:31}], ["SINE", 27], [5,40,68,25], ["BIQUAD",61,18,16], "OSC1_WIDTH", ["Delay",16,284], {ENV3_LOOP:"AD"}],
    ["Magnet Sand", ["FM 2OP", 77, {P1:30,P2:35}], ["TRI", 29, {COARSE:-12}], [4,35,57,20], ["BIQUAD",73,14,18], "OSC1_P2", null, {NOISE_LEVEL:8,NOISE_COLOR:22,SHAPE:"S&H"}],
    ["Clipped Beacon", ["SAW", 75], ["TRI", 31, {COARSE:-12}], [7,40,74,23], ["BIQUAD",66,15,16], "DIST_INTENSITY", null, {DIST_TYPE:"LIGHT",DIST_INTENSITY:32,DIST_MIX:44}],
    ["Glass Vapour", ["FORMANT", 77, {P1:35,P2:48}], null, [24,43,81,39], ["BIQUAD",71,11,13], "OSC1_P2", ["Classic",17,57], {POLY:4}],
    ["Low Sideband", ["SINE", 79], ["SINE", 27, {COARSE:12,FINE:17}], [6,34,69,26], ["BIQUAD",74,21,14], "F1_FM_AMT", null, {F1_FM_SRC:"OSC2",F1_FM_AMT:9,POLY:4,RING_LEVEL:15,RING_MIX:30}],
    ["Dimmer Switch", ["PULSE", 79, {WIDTH:35}], ["TRI", 29, {COARSE:12}], [14,41,74,33], ["BIQUAD",67,14,14], "F3_CUTOFF", null, {F3_ENABLE:"ON",F3_MODEL:"BIQUAD",F3_CUTOFF:64,F3_ENV:17,ENV5_ATTACK:22}],
    ["Tidal Memory", ["SAW BLEND", 78, {P1:35,P2:32}], ["SINE", 25, {COARSE:12}], [23,45,79,37], ["BIQUAD",60,15,15], "OSC1_P1", ["Delay",19,370], {SHAPE:"S&GLIDE",DELAY_SPREAD:95}],
  ],
};

function routesFor(params, target, effect, advanced, variant) {
  const shapeAmount = target.endsWith("_FINE") ? 4 : target === "F1_FM_AMT" ? 4 : 9;
  const layer = (params.OSC2_LEVEL ?? 0) > 0;
  const movement = effect ? fxMix[effect[0]] : layer ? "OSC2_LEVEL" : "F1_ENV";
  return [
    ["VELOCITY", "CUTOFF", 14 + variant, "OFF", "EXP"],
    ["LFO1", target, shapeAmount, advanced ? "ENV3" : "OFF"],
    ["MOD WHEEL", "F1_ENV", 15],
    ["PRESSURE", target, shapeAmount + 2, advanced ? "LFO2" : "OFF"],
    ["KEY", "CUTOFF", 10],
    [advanced ? "LFO2" : "RANDOM", layer ? "OSC2_FINE" : "RESONANCE", layer ? 4 : 6,
      advanced ? "MOD WHEEL" : "OFF", advanced ? "STEP" : "LINEAR"],
    ["MACRO1", "CUTOFF", 19],
    ["MACRO2", target, shapeAmount + 4],
    ["MACRO3", movement, 13],
    ["MACRO4", advanced ? "FENV_DECAY" : "RESONANCE", advanced ? 15 : 10],
  ];
}

const snapshotPath = process.argv[2];
const bank = snapshotPath ? decodeBank(readFileSync(snapshotPath), schema) : Array(patchSlots).fill(null);
const retained = bank.slice(64);
const catalog = [
  "# Bank C · Showcase presets", "",
  "Draft for approval. The preview places the showcase in C000–C063.",
  "On approval, merge these slots into the live Bank C and retain C064–C127.", "",
  "All patches use ten modulation slots. On each patch, Macro 1 opens the filter, Macro 2 changes the featured target,",
  "Macro 3 increases the featured effect or layer, and Macro 4 adjusts resonance or filter-envelope decay.",
  "The wheel adds filter-envelope depth. Pressure changes the featured target.",
  "Layered matrices add a second LFO and three VIA routes, including an envelope that shapes the main LFO movement.", "",
  "## Estimated six-voice load", "",
  "The estimates use the historical six-note fixtures in [BUDGET.md](../../docs/BUDGET.md). Those logs show about",
  "19k ticks dry, about 47k with 42 sends, roughly 8–12k extra for one time effect, and about 139k at the device deadline.",
  "These are planning figures per 256-frame block at 44.1 kHz. No new CPU measurements were made.", "",
  "- Light (roughly 30–55k ticks at six notes) covers simple oscillators and one per-voice filter.",
  "- Moderate (roughly 45–80k) covers an extra oscillator, heavier waveform, more involved control or one output stage.",
  "- Capped covers dual filters, physical strings, formants or audio-rate cross-modulation. These use four or five",
  "  patch voices, with less headroom expected for an uncapped six-note version. The ranges do not predict attack peaks or xruns.",
  "- Mono and arp patches are marked by their actual play mode. Chord arps can sound several notes.",
];
const manifest = [];
const titles = new Set();
for (const [family, entries] of Object.entries(families)) {
  catalog.push("", `## ${family}`, "", "| Slot | Name | Oscillators / filter | Stage | Matrix | Estimated load |", "| --- | --- | --- | --- | --- | --- |");
  for (const [variant, [name, first, second, amp, filter, target, effect, extras]] of entries.entries()) {
    assert(/^[ -~]{1,16}$/.test(name) && !titles.has(name.toLowerCase()), name);
    titles.add(name.toLowerCase());
    const index = manifest.length;
    const slot = `C${String(index).padStart(3, "0")}`;
    const advanced = variant === 1 || variant === 4 || (family === "Motion" && variant >= 6);
    const [ATTACK, DECAY, SUSTAIN, RELEASE] = amp;
    const [F1_MODEL, CUTOFF, RESONANCE, F1_ENV] = filter;
    const slow = family === "Pad" || family === "Motion";
    const params = {
      POLY:6, LEVEL: family === "Pluck" ? 45 : 36,
      ATTACK, DECAY, SUSTAIN, RELEASE, F1_MODEL, CUTOFF, RESONANCE, F1_ENV,
      FENV_DECAY:slow ? 44 : 33, FENV_SUSTAIN:slow ? 30 : 12, AMP_VEL:37,
      SHAPE:variant % 2 ? "TRI" : "SINE", RATE:(slow ? 14 : 27) + variant * 2, DEPTH:82,
      ...osc(1, ...first),
      ...(second ? osc(2, ...second) : {}),
      ...(family === "Arp" ? {ARP_ON:"ON"} : {}),
    };
    if (advanced) Object.assign(params, {
      LFO2_SHAPE:"TRI", LFO2_RATE:32 + variant * 2, LFO2_DEPTH:72,
      ENV3_ATTACK:slow ? 31 : 9, ENV3_DECAY:42, ENV3_SUSTAIN:57, ENV3_RELEASE:25,
    });
    if (name === "Envelope Radio") Object.assign(params, {ENV3_ATTACK:18,ENV3_DECAY:27,ENV3_SUSTAIN:0});
    if (effect) {
      const [type, mix, character] = effect;
      const control = {Delay:"DELAY_TIME", Chorus:"CHORUS_RATE", Classic:"REVERB_DECAY", Phaser:"PHASER_RATE"}[type];
      Object.assign(params, {[fxMix[type]]:mix, [control]:character});
      if (type === "Delay") params.DELAY_FEEDBACK = 35;
      if (type === "Chorus") params.CHORUS_DEPTH = 39;
    }
    Object.assign(params, extras);
    const routes = routesFor(params, target, effect, advanced, variant);
    if (name === "Envelope Radio") routes[1] = ["ENV3", target, 18];
    for (const [i, [source, dest, amount, via = "OFF", curve = "LINEAR"]] of routes.entries()) {
      const prefix = `MOD${i + 1}_`;
      Object.assign(params, {
        [prefix + "SRC"]:source, [prefix + "DEST"]:dest, [prefix + "AMT"]:amount,
        [prefix + "VIA"]:via, [prefix + "CURVE"]:curve,
      });
    }
    const values = {};
    for (const [key, raw] of Object.entries(params)) {
      const field = fields.get(key);
      assert(field, key);
      const isDest = key.endsWith("_DEST");
      if (isDest) assert(fields.get(raw)?.mod, `${name}: ${raw} is not modulatable`);
      const value = typeof raw !== "string" ? raw : isDest ? fields.get(raw).id : field.enum.indexOf(raw);
      assert(Number.isInteger(value) && value >= field.min && value <= field.max, `${name} / ${key}: ${raw}`);
      values[field.id] = value;
    }
    const patch = normalizePatch({name, values}, schema);
    for (let route = 1; route <= 10; route++) {
      for (const key of ["SRC", "DEST", "AMT"]) assert(patch.values[fields.get(`MOD${route}_${key}`).id]);
    }
    bank[index] = patch;
    const stage = effect?.[0] ?? (params.F3_ENABLE ? "F3" : params.DIST_MIX ? "Distortion" : "Dry");
    const oscNames = [first[0], second?.[0], params.OSC3_MODEL].filter(Boolean).join(" + ");
    const load = params.POLY < 6 ? `Capped at ${params.POLY}` :
      params.VOICE_MODE ? "Mono" : family === "Arp" && params.ARP_TYPE !== "CHORD" ? "Arp" :
      (stage !== "Dry" || advanced || params.FM_2_1 || first[0] === "FM 2OP" || first[0] === "SAW BLEND") ? "Moderate" : "Light";
    manifest.push({slot, name, family, stage, target, advanced, load, routes});
    catalog.push(`| ${slot} | ${name} | ${oscNames} / ${F1_MODEL} | ${stage} | ${advanced ? "Layered" : "Expressive"} | ${load} |`);
  }
}
assert.equal(manifest.length, 64);
assert.deepEqual(bank.slice(64), retained);
const bytes = encodeBank(bank, schema);
assert.deepEqual(decodeBank(bytes, schema), bank);
mkdirSync("build/showcase", {recursive:true});
writeFileSync("build/showcase/bank-C-preview.prb", bytes);
writeFileSync("build/showcase/patches.json", JSON.stringify(manifest, null, 2) + "\n");
writeFileSync("build/showcase/SHOWCASE-PATCHES.md", catalog.join("\n") + "\n");
console.log(`Validated ${manifest.length} patches, ${manifest.filter(p => p.advanced).length} layered matrices, ${bytes.length} bytes`);
