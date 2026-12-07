// SPDX-License-Identifier: GPL-3.0-only
import assert from "node:assert/strict";
import { mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { decodeBank, encodeBank, normalizePatch } from "../web/patch-format.js";

// Model letters: saw, pulse, triangle, sine, saw blend.
// Each layer is a model plus optional pitch in semitones, level and shape.
const models = { S:"SAW", P:"PULSE", T:"TRI", N:"SINE", B:"SAW BLEND" };
const filters = { M:"MOOG", D:"DIODE", B:"BIQUAD", P:"POLYVOX", K:"SALLEN-KEY" };
const effects = {
  C:["CHORUS_MIX", "CHORUS_RATE", 18, 19],
  D:["DELAY_MIX", "DELAY_TIME", 15, 290],
  P:["PHASER_MIX", "PHASER_RATE", 14, 17],
  R:["REVERB_MIX", "REVERB_DECAY", 15, 53],
};

// Name, carrier, layer, filter [model, cutoff, resonance, env depth],
// amp [attack, decay, sustain, release], optional effect and patch controls.
const families = {
  Bass: [
    ["Under Current", ["S"], ["N",-12,32], ["M",48,19,30], [0,34,72,13], null, {SUB_LEVEL:12}],
    ["Acid Contact", ["S"], null, ["D",44,49,46], [0,27,64,10], null, {VOICE_MODE:"LEGATO",GLIDE_MS:85,FENV_DECAY:23,DRIVE:18}],
    ["Cavity Pulse", ["P",0,86,30], ["T",-12,29], ["B",61,16,19], [0,31,76,15]],
    ["Brown Tape", ["B",0,82,32], ["N",-12,27], ["K",47,27,22], [2,35,81,18], null, {DRIVE:18}],
    ["Rubber Diaphragm", ["P",0,84,38], ["S",0,24], ["D",50,39,39], [0,26,52,12], null, {FENV_DECAY:24}],
    ["Octave Socket", ["S"], ["P",12,24,41], ["P",55,19,25], [0,32,69,12]],
    ["Soft Subfloor", ["T",0,88], ["P",0,24,49], ["M",45,13,16], [2,41,85,18], null, {SUB_LEVEL:22}],
    ["Step Voltage", ["B",0,82,41], ["T",-12,28], ["B",55,22,25], [1,37,77,14], null, {VOICE_MODE:"MONO LOW",GLIDE_MS:108,GLIDE_TYPE:"STEP"}],
  ],
  Lead: [
    ["Redline Solo", ["S"], ["S",12,30], ["M",70,19,20], [2,35,80,21], "D", {VOICE_MODE:"LEGATO",GLIDE_MS:94}],
    ["Ribbon Pulse", ["P",0,85,28], ["T",0,30], ["K",65,21,20], [4,36,82,22], "R"],
    ["Triode Flute", ["T",0,90], ["N",12,28], ["B",76,10,12], [8,42,90,25], "D", {NOISE_LEVEL:5}],
    ["Saffron Wire", ["B",0,83,45], ["P",0,25,38], ["D",59,28,21], [1,39,77,19], null, {VOICE_MODE:"MONO HIGH",GLIDE_MS:145,GLIDE_TYPE:"EXP"}],
    ["Pocket Trumpet", ["P",0,82,44], ["S",12,24], ["P",57,23,33], [8,42,81,23], "P", {FENV_ATTACK:12}],
    ["Neon Fifth", ["S"], ["T",7,30], ["B",70,16,17], [4,34,78,22], "D"],
    ["Volt Whistle", ["N",0,79], ["P",12,21,25], ["B",81,26,11], [7,41,86,27], "R", {FILTER_MODE:"BP"}],
    ["Brass Glide", ["S"], ["P",0,34,39], ["M",56,23,30], [8,37,82,21], null, {VOICE_MODE:"LEGATO",GLIDE_MS:104,FENV_ATTACK:10}],
  ],
  Keys: [
    ["Carbon Clav", ["P",0,84,26], ["S",0,23], ["D",61,22,31], [0,34,27,14]],
    ["Felt Oscillator", ["T",0,88], ["P",12,18,42], ["M",55,14,24], [2,52,25,27], "R"],
    ["Reed Electric", ["P",0,77,37], ["T",0,35], ["B",65,17,18], [2,48,38,24], "P"],
    ["Tape Mallet", ["T",0,89], ["N",19,24], ["B",74,11,17], [0,42,9,26], "D"],
    ["Soft Vox Keys", ["B",0,78,32], ["T",0,34], ["K",57,23,22], [3,46,49,25], "C"],
    ["Square Octaves", ["P",0,79,50], ["P",-12,35,47], ["B",65,14,12], [1,37,88,16]],
    ["Velvet Wurl", ["T",0,81], ["P",0,33,24], ["K",64,21,23], [1,49,42,25], "C"],
    ["Porch Organ", ["N",0,79], ["P",12,31,44], ["B",76,10,6], [3,34,96,18], "C", {SUB_LEVEL:16}],
  ],
  Pluck: [
    ["Bakelite Pick", ["P",0,85,22], ["T",0,26], ["M",53,27,34], [0,37,20,19]],
    ["Damped Copper", ["T",0,87], ["P",12,22,33], ["B",67,23,23], [0,44,13,22], "R"],
    ["Wooden Clock", ["T",0,89], ["N",12,33], ["B",69,11,18], [0,38,10,18], null, {AMP_SLOPE_D:41}],
    ["Resonant Drop", ["S"], null, ["D",51,49,43], [0,34,21,17], "D", {FENV_DECAY:24}],
    ["Nylon Voltage", ["T",0,84], ["P",0,27,32], ["K",58,16,23], [1,43,21,27], "R"],
    ["Harpsichord Bus", ["P",0,88,19], ["S",12,22], ["B",72,16,25], [0,35,19,15]],
    ["Dry Zither", ["B",0,82,27], ["T",12,28], ["M",57,21,28], [0,45,19,25], "P"],
    ["Coin Spring", ["P",0,82,35], ["N",19,29], ["B",71,17,21], [0,35,14,23], "D", {RING_LEVEL:14,RING_MIX:30}],
  ],
  Pad: [
    ["Curtain Drift", ["S"], ["S",0,40], ["M",49,13,16], [43,54,86,52], "C", {OSC2_FINE:10}],
    ["Pillow Voltage", ["P",0,80,31], ["P",0,38,62], ["B",52,14,15], [37,50,87,46], "C", {OSC2_FINE:-9}],
    ["Sodium Haze", ["B",0,79,36], ["T",12,26], ["K",53,17,21], [39,53,85,49], "P"],
    ["Airborne Fifth", ["N",0,80], ["T",7,36], ["B",72,8,11], [45,54,93,55], "D"],
    ["Cinematic Reed", ["P",0,76,37], ["S",0,32], ["P",50,16,24], [42,51,83,50], "R", {OSC2_FINE:-8,FENV_ATTACK:40}],
    ["Ice Linen", ["T",0,84], ["B",12,28,34], ["B",63,13,13], [32,48,86,44], "C"],
    ["Low Ceiling", ["S"], ["T",-12,31], ["M",45,18,18], [47,54,82,54], null, {FENV_ATTACK:44}],
    ["Warm Footage", ["P",0,79,44], ["N",-12,31], ["B",57,11,15], [34,48,91,49], "R"],
  ],
  Poly: [
    ["West Coast Poly", ["B",0,85,38], ["T",0,31], ["K",61,17,24], [4,41,77,22], "P"],
    ["June Strings", ["S"], ["P",0,35,40], ["B",58,14,19], [15,43,86,31], "C", {OSC2_FINE:7}],
    ["Brass Section", ["S"], ["S",12,24], ["P",56,19,36], [11,39,80,23], null, {FENV_ATTACK:13}],
    ["Metro Stab", ["S"], ["P",0,28,33], ["D",56,34,42], [0,31,39,17], "D", {FENV_DECAY:22}],
    ["Parlor Chords", ["T",0,86], ["P",-12,32,41], ["B",60,18,21], [6,41,81,25], "R"],
    ["Ladder Ensemble", ["S"], ["B",0,32,31], ["M",54,17,25], [8,43,82,28], null, {OSC2_FINE:-7}],
    ["Window Split", ["P",0,82,35], ["T",12,31], ["B",59,15,20], [6,40,78,23], null, {POLY:5,FILTER_ROUTE:"SPLIT",F2_MODEL:"BIQUAD",F2_MODE:"BP",F2_CUTOFF:73}],
    ["Twin Channel", ["T",0,85], ["P",0,33,43], ["B",58,17,18], [7,43,81,25], null, {POLY:5,FILTER_ROUTE:"STEREO",F2_MODEL:"BIQUAD",F2_CUTOFF:76,OSC2_FINE:6}],
  ],
  Arp: [
    ["Relay Walker", ["S"], ["T",-12,25], ["M",55,27,34], [0,29,53,14], "D", {ARP_TYPE:"UP",ARP_OCT:2,MOD_TEMPO:113}],
    ["Broken Switch", ["P",0,84,30], null, ["D",58,32,39], [0,26,42,13], null, {ARP_TYPE:"PLAYED",ARP_SWING:35,SUB_LEVEL:22}],
    ["Lunar Counter", ["T",0,86], ["N",12,33], ["B",75,10,16], [0,33,42,21], "D", {ARP_TYPE:"UP DOWN",ARP_DIV:"TRIPLET",ARP_OCT:2}],
    ["Contact Shuffle", ["B",0,82,43], ["P",0,25,39], ["K",59,22,24], [1,33,49,16], "P", {ARP_TYPE:"RANDOM",ARP_GATE:43}],
    ["Square Chopper", ["P",0,82,42], ["S",0,25], ["B",58,19,22], [1,31,56,15], null, {ARP_TYPE:"CHORD",ARP_LENGTH:4,ARP_STEP2:"REST",ARP_STEP3:"ACCENT"}],
    ["Tidal Switch", ["S"], ["T",12,26], ["B",67,17,22], [1,32,53,20], "R", {ARP_TYPE:"DOWN UP",ARP_DIV:"1/2 BEAT",ARP_OCT:2}],
    ["Spark Register", ["P",0,87,27], ["N",-12,26], ["M",56,27,31], [0,31,44,15], null, {ARP_TYPE:"DOWN",ARP_LENGTH:6,ARP_STEP2:"ACCENT",ARP_STEP4:"REST",ARP_STEP6:"TIE"}],
    ["Three Phase", ["B",0,83,33], ["T",7,28], ["B",66,15,23], [0,31,43,19], "D", {ARP_TYPE:"PLAYED",ARP_DIV:"TRIPLET",ARP_GATE:67}],
  ],
  Motion: [
    ["Weather Coil", ["P",0,80,31], ["S",0,28], ["M",51,28,21], [19,43,79,33], "P", {SHAPE:"S&GLIDE"}],
    ["Filter Pendulum", ["S"], ["T",-12,29], ["D",49,37,33], [14,41,72,30], null, {ENV3_LOOP:"AD"}],
    ["Pulse Telescope", ["P",0,82,26], ["P",12,28,58], ["B",66,18,16], [11,43,78,30], "D", {SHAPE:"S&H"}],
    ["Dust Circuit", ["T",0,81], ["P",0,28,37], ["B",67,16,17], [17,45,74,31], null, {NOISE_LEVEL:10,NOISE_COLOR:-23}],
    ["Magnetic Bell", ["N",0,80], ["T",19,32], ["B",75,12,16], [3,43,34,30], "R", {RING_LEVEL:29,RING_MIX:43}],
    ["Switched Copper", ["S"], ["P",-12,30,40], ["B",61,15,21], [7,43,73,28], null, {DIST_TYPE:"SOFT",DIST_INTENSITY:29,DIST_MIX:36}],
    ["Second Horizon", ["B",0,80,39], ["T",0,31], ["B",65,13,15], [22,47,82,37], null, {F3_ENABLE:"ON",F3_MODEL:"BIQUAD",F3_CUTOFF:68,F3_ENV:21,ENV5_ATTACK:28}],
    ["Slow Chopper", ["P",0,83,35], ["T",12,30], ["K",59,19,19], [12,47,77,35], "D", {SHAPE:"SQ"}],
  ],
};

const fields = new Map(JSON.parse(readFileSync("web/params.json")).parameters.map(p => [p.key, p]));
const schema = new Map([...fields.values()].map(p => [p.id, p]));
const base = process.argv[2] ?? "build/showcase/bank-C-preview.prb";
const bank = decodeBank(readFileSync(base), schema);
const retained = bank.slice(0, 64);
const names = new Set(retained.filter(Boolean).map(p => p.name.toLowerCase()));
const manifest = [];
const catalog = [
  "# Bank C · Analog showcase", "",
  "Draft for approval. C064–C127 contain the new patches. The preview carries over the showcase in C000–C063.",
  "Each patch has ten matrix assignments, two global LFOs, and four VIA routes.", "",
  "Macro 1 opens the filter. Macro 2 adds filter-envelope depth and fades in a second movement. Macro 3 raises the effect or layer.",
  "Macro 4 changes resonance, envelope depth or the featured secondary stage. The wheel and channel pressure",
  "control movement and expression. Open the matrix or see the JSON manifest for each patch's routing.", "",
  "## Estimated load", "",
  "The [six-note budget fixtures](../../docs/BUDGET.md) show about 19k ticks dry, 47k with 42 sends,",
  "and around 8–12k additional output ticks for a single time effect against a 139k-tick deadline.",
  "These patches use simple waveforms, global LFOs and at most one global effect or filter stage.",
  "Most use a single voice filter. The two dual-filter patches request five voices.",
  "Plan for roughly 35–80k ticks at six notes for the ordinary poly patches, with the dry simple patches",
  "toward the lower end and ladder or wet patches toward the higher end. These are estimates based on",
  "prior fixtures. Attack peaks and xrun behavior on the FM-1 remain unverified.",
];

function addOsc(params, n, [model, coarse = 0, level = 100, shape]) {
  const prefix = `OSC${n}_`;
  Object.assign(params, {[prefix + "MODEL"]: models[model], [prefix + "COARSE"]: coarse,
    [prefix + "LEVEL"]: level});
  if (shape !== undefined) params[prefix + (model === "P" ? "WIDTH" : "P1")] = shape;
}

function matrix(params, wet, family, i) {
  const hasLayer = (params.OSC2_LEVEL ?? 0) > 0;
  const pulse = params.OSC1_MODEL === "PULSE" ? "OSC1_WIDTH" :
    params.OSC2_MODEL === "PULSE" ? "OSC2_WIDTH" : null;
  const color = pulse ?? (params.OSC1_MODEL === "SAW BLEND" ? "OSC1_P1" :
    params.OSC2_MODEL === "SAW BLEND" ? "OSC2_P1" : "CUTOFF");
  const secondary = params.FILTER_ROUTE ? "F2_CUTOFF" : params.F3_ENABLE ? "F3_CUTOFF" :
    params.DIST_MIX ? "DIST_INTENSITY" : params.RING_LEVEL ? "RING_LEVEL" :
    params.NOISE_LEVEL ? "NOISE_LEVEL" : i % 2 ? "F1_ENV" : "RESONANCE";
  const layer = hasLayer ? "OSC2_LEVEL" : params.SUB_LEVEL ? "SUB_LEVEL" : "F1_ENV";
  const wobble = family === "Motion" || family === "Arp";
  return [
    ["VELOCITY", "CUTOFF", 14 + i, "OFF", "EXP"],
    ["LFO1", color, pulse ? 13 : 10, "ENV3"],
    ["LFO2", hasLayer ? "OSC2_FINE" : "OSC1_FINE", 4, "MOD WHEEL"],
    ["ENV3", secondary, 11, "VELOCITY"],
    [wobble ? "LFO2" : "RANDOM", color, wobble ? 8 : 5, "MACRO2", wobble ? "STEP" : "LINEAR"],
    ["PRESSURE", color, pulse ? 15 : 12],
    ["MACRO1", "CUTOFF", 19],
    ["MACRO2", "F1_ENV", 12],
    ["MACRO3", wet ? effects[wet][0] : layer, 12],
    ["MACRO4", secondary, 12],
  ];
}

for (const [family, entries] of Object.entries(families)) {
  catalog.push("", `## ${family}`, "", "| Slot | Name | Oscillators / filter | Stage | Play mode |", "| --- | --- | --- | --- | --- |");
  for (const [i, [name, first, second, filter, amp, wet, extras]] of entries.entries()) {
    assert(/^[ -~]{1,16}$/.test(name) && !names.has(name.toLowerCase()), name);
    names.add(name.toLowerCase());
    const [model, CUTOFF, RESONANCE, F1_ENV] = filter;
    const [ATTACK, DECAY, SUSTAIN, RELEASE] = amp;
    const slow = family === "Pad" || family === "Motion";
    const params = {
      ATTACK, DECAY, SUSTAIN, RELEASE, F1_MODEL:filters[model], CUTOFF, RESONANCE, F1_ENV,
      DEPTH:79, LFO2_DEPTH:66,
      ...(slow ? {ENV3_ATTACK:29} : {}),
      ...(family === "Pad" ? {RATE:17 + i} : {}),
      ...(["Bass", "Pluck"].includes(family) ? {FENV_SUSTAIN:24} : {}),
    };
    addOsc(params, 1, first);
    if (second) addOsc(params, 2, second);
    if (wet) {
      const [mixKey, control, amount, setting] = effects[wet];
      params[mixKey] = amount;
      if (wet === "D" || family === "Pad") params[control] = setting;
    }
    if (family === "Arp") params.ARP_ON = "ON";
    if (name === "Filter Pendulum") Object.assign(params, {ENV3_DECAY:30,ENV3_SUSTAIN:0});
    Object.assign(params, extras);
    if (!params.VOICE_MODE && (family !== "Arp" || params.ARP_TYPE === "CHORD")) params.POLY ??= 6;
    const routes = matrix(params, wet, family, i);
    for (const [j, [source, dest, amount, via = "OFF", curve = "LINEAR"]] of routes.entries()) {
      const prefix = `MOD${j + 1}_`;
      Object.assign(params, {[prefix + "SRC"]:source, [prefix + "DEST"]:dest, [prefix + "AMT"]:amount,
        [prefix + "VIA"]:via, [prefix + "CURVE"]:curve});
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
    const index = 64 + manifest.length;
    bank[index] = patch;
    const slot = `C${String(index).padStart(3, "0")}`;
    const stage = wet ? {C:"Chorus",D:"Delay",P:"Phaser",R:"Classic reverb"}[wet] :
      params.F3_ENABLE ? "F3" : params.DIST_MIX ? "Distortion" : "Dry";
    const mode = family === "Arp" ? "Arp" : params.VOICE_MODE ?? `Poly ${params.POLY ?? fields.get("POLY").default}`;
    const oscillators = [params.OSC1_MODEL, params.OSC2_MODEL].filter(Boolean).join(" + ");
    manifest.push({slot,name,family,stage,mode,routes});
    catalog.push(`| ${slot} | ${name} | ${oscillators} / ${params.F1_MODEL} | ${stage} | ${mode} |`);
  }
}
assert.equal(manifest.length, 64);
assert.deepEqual(bank.slice(0, 64), retained);
const bytes = encodeBank(bank, schema);
assert.deepEqual(decodeBank(bytes, schema), bank);
mkdirSync("build/analog", {recursive:true});
writeFileSync("build/analog/bank-C-preview.prb", bytes);
writeFileSync("build/analog/patches.json", JSON.stringify(manifest, null, 2) + "\n");
writeFileSync("build/analog/ANALOG-PATCHES.md", catalog.join("\n") + "\n");
console.log(`Validated ${manifest.length} new presets, ${retained.filter(Boolean).length} retained, ${bytes.length} bytes`);
