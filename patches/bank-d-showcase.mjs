// SPDX-License-Identifier: GPL-3.0-only
import assert from "node:assert/strict";
import { mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { decodeBank, encodeBank, normalizePatch } from "../web/patch-format.js";

const fields = new Map(JSON.parse(readFileSync("web/params.json")).parameters.map(p => [p.key, p]));
const schema = new Map([...fields.values()].map(p => [p.id, p]));
const oscModels = {S:"SAW", P:"PULSE", T:"TRI", N:"SINE", B:"SAW BLEND", F:"FM 2OP", V:"FORMANT", K:"STRING"};
const filters = {M:"MOOG", B:"BIQUAD", D:"DIODE", P:"POLYVOX", K:"SALLEN-KEY"};
const fx = {
  C:["CHORUS_MIX","CHORUS_RATE",18,22],
  D:["DELAY_MIX","DELAY_TIME",17,305],
  R:["REVERB_MIX","REVERB_DECAY",17,54],
  P:["PHASER_MIX","PHASER_RATE",14,19],
};

// Carrier, optional layer, filter model/cutoff/resonance, amp ADSR and optional effect.
const showcase = {
  Bass: [
    ["Copper Rail",["S"],["N",-12,29],["M",49,18],[0,33,70,12]],
    ["Amber Acid",["S"],null,["D",40,52],[0,28,61,11],null,{VOICE_MODE:"LEGATO",GLIDE_MS:87,F1_ENV:45}],
    ["Submarine Reed",["P",0,87,27],["T",-12,34],["B",57,18],[2,34,81,15]],
    ["Torque Bell",["F",0,83,23,26],["N",-12,32],["B",74,9],[0,43,59,17]],
    ["Low Commutator",["T"],["P",0,28,41],["K",51,24],[0,35,74,14],null,{SUB_LEVEL:23}],
    ["Negative Space",["N"],["N",12,0],["B",77,9],[0,36,73,16],null,{FM_2_1:-29}],
    ["Ladder Smoke",["B",0,85,32,31],["T",-12,29],["M",43,24],[2,36,81,14],null,{DRIVE:18}],
    ["Rebound Bass",["P",0,81,39],["S",12,23],["P",52,31],[0,29,53,13],null,{VOICE_MODE:"MONO LOW"}],
  ],
  Lead: [
    ["Signal Ribbon",["S"],["T",12,26],["M",69,18],[2,36,83,21],"D",{VOICE_MODE:"LEGATO",GLIDE_MS:115}],
    ["Neon Oboe",["V",0,78,32,59],["N",0,24],["B",74,12],[9,39,85,25],"R",{POLY:4}],
    ["Arc Welder",["P",0,83,26],["S",0,35],["K",65,21],[2,36,79,21],"D",{OSC2_FINE:7}],
    ["Laser Paper",["N"],["N",19,0],["B",81,9],[2,34,75,20],"D",{FM_2_1:23,FM_TYPE_2_1:"XMOD",POLY:4}],
    ["Celluloid Flute",["N"],["T",12,30],["B",76,8],[10,36,91,24],"R",{NOISE_LEVEL:6}],
    ["Octave Valve",["B",0,82,42,37],["P",12,24,44],["D",60,22],[5,37,77,21],null,{GLIDE_MS:103,VOICE_MODE:"MONO HIGH"}],
    ["Aluminum Solo",["F",0,77,45,34],["T",0,29],["B",81,13],[2,38,61,23],"P"],
    ["Sirens at Noon",["S"],["P",7,24,35],["P",57,22],[7,40,82,24],"D",{FENV_ATTACK:13}],
  ],
  Keys: [
    ["Coral Tines",["F",0,86,24,25],["N",-12,25],["B",84,9],[0,54,24,30],"C"],
    ["Velvet Circuit",["T"],["P",0,33,29],["K",65,16],[2,49,39,24],"P"],
    ["Glasswood Keys",["N"],["F",12,29,37,26],["B",84,10],[0,48,20,28],"R"],
    ["Hard Clav",["P",0,89,22],["S",12,24],["D",66,25],[0,36,25,15],null,{DRIVE:20}],
    ["Sidewheel Organ",["T"],["N",12,33],["B",79,7],[3,32,96,16],"C",{OSC3_MODEL:"SINE",OSC3_LEVEL:27,OSC3_COARSE:19}],
    ["Brush Piano",["T"],["F",0,24,18,33],["M",61,14],[1,58,21,30],"R"],
    ["Pebble Console",["B",0,82,30,22],["T",12,33],["B",58,21],[4,47,45,24],"D"],
    ["Brasswood Reed",["P",0,84,38],["N",-12,31],["K",69,19],[1,43,58,22],"C"],
  ],
  Pluck: [
    ["Fret Lantern",["K",0,90,64,43],["T",0,48],["B",83,10],[0,39,27,23],"D",{POLY:4}],
    ["Coiled Nylon",["K",0,89,53,61],["N",0,42],["B",78,11],[0,47,24,25],null,{POLY:4}],
    ["Retrace Mallet",["T"],["N",19,33],["B",73,13],[0,40,11,23],"R"],
    ["Silver Plectrum",["F",0,85,42,36],["T",12,26],["B",83,10],[0,37,13,28],"D"],
    ["Pitched Clay",["P",0,81,31],["T",0,33],["M",51,30],[0,44,19,21],null,{F1_ENV:37}],
    ["Muted Zither",["B",0,86,36,21],["N",12,24],["K",60,18],[0,42,15,23],"P"],
    ["Spring Harp",["N"],["N",19,33],["B",80,9],[0,50,16,30],"R",{RING_LEVEL:25,RING_MIX:42}],
    ["Razor Pick",["S"],["P",12,26,23],["D",59,36],[0,31,20,17],null,{F1_ENV:34,FENV_DECAY:24}],
  ],
  Pad: [
    ["Stratosphere",["S"],["S",0,43],["M",49,13],[42,50,89,48],"C",{OSC2_FINE:11}],
    ["Half Lit Choir",["V",0,79,25,53],["T",0,31],["B",65,12],[34,49,87,51],"R",{POLY:4}],
    ["Orchid Film",["P",0,82,31],["P",0,38,62],["B",54,13],[37,48,86,47],"C",{OSC2_FINE:-8}],
    ["Late Refraction",["F",0,78,28,24],["N",12,30],["B",71,10],[39,50,91,53],"R"],
    ["Blue Dusk",["B",0,84,43,33],["T",-12,30],["K",52,16],[38,54,87,49],"P"],
    ["Swell Current",["S"],["N",7,33],["P",53,17],[44,54,85,51],null,{FENV_ATTACK:39,F1_ENV:24}],
    ["North Window",["T"],["B",12,29,31,25],["B",64,13],[33,51,89,46],"D"],
    ["Violet Chamber",["P",0,83,42],["T",-12,31],["B",59,13],[36,55,86,50],null,{F3_ENABLE:"ON",F3_MODEL:"BIQUAD",F3_CUTOFF:68,F3_ENV:21,ENV5_ATTACK:32}],
  ],
  Poly: [
    ["Window Circuit",["P",0,85,35],["S",0,30],["B",58,14],[6,42,80,24],null,{FILTER_ROUTE:"STEREO",F2_MODEL:"BIQUAD",F2_CUTOFF:78,POLY:5}],
    ["Brass Mains",["S"],["S",12,25],["P",56,18],[11,39,82,23],null,{FENV_ATTACK:13,F1_ENV:33}],
    ["Clock Ensemble",["B",0,81,42,36],["T",0,35],["K",62,17],[6,42,77,24],"P"],
    ["Tropic Stab",["P",0,84,29],["S",7,26],["D",53,34],[0,30,42,18],"D",{F1_ENV:33,FENV_DECAY:24}],
    ["Neutral Alloy",["T"],["P",12,32,46],["B",59,15],[7,44,82,22],null,{FILTER_ROUTE:"SPLIT",F2_MODEL:"BIQUAD",F2_MODE:"BP",F2_CUTOFF:71,POLY:5}],
    ["Satin Octaves",["F",0,79,31,22],["T",-12,31],["B",78,12],[4,42,75,24],"C"],
    ["Soft Rectifier",["S"],["P",0,29,40],["B",61,18],[6,43,77,24],null,{DIST_TYPE:"SOFT",DIST_INTENSITY:30,DIST_MIX:37}],
    ["Marine Keys",["T"],["S",-12,29],["M",53,17],[10,42,86,29],"R",{OSC2_FINE:8}],
  ],
  Arp: [
    ["Mercury Gate",["S"],["T",-12,25],["M",54,26],[0,28,51,14],"D",{ARP_TYPE:"UP",ARP_OCT:2,MOD_TEMPO:115}],
    ["Clockwork Bell",["F",0,81,41,29],["N",12,26],["B",84,10],[0,30,22,18],"R",{ARP_TYPE:"RANDOM",ARP_GATE:42}],
    ["Swing Shift",["P",0,86,29],null,["D",56,32],[0,27,46,13],null,{ARP_TYPE:"PLAYED",ARP_SWING:35,SUB_LEVEL:22}],
    ["Triolet Glass",["T"],["N",12,30],["B",74,12],[0,31,42,20],"D",{ARP_TYPE:"UP DOWN",ARP_DIV:"TRIPLET",ARP_OCT:2}],
    ["House Contact",["S"],["P",0,30,35],["B",58,20],[0,31,52,16],null,{ARP_TYPE:"CHORD",ARP_LENGTH:4,ARP_STEP2:"REST",ARP_STEP3:"ACCENT"}],
    ["Fifth Revolver",["B",0,82,37,29],["T",7,29],["K",61,18],[1,34,48,19],"P",{ARP_TYPE:"DOWN UP",ARP_GATE:60}],
    ["Phase Counter",["N"],["N",19,0],["B",82,10],[0,32,36,17],"D",{FM_2_1:24,ARP_TYPE:"DOWN",ARP_OCT:2}],
    ["Relay Accents",["P",0,83,36],["T",-12,24],["M",54,27],[0,30,45,14],null,{ARP_LENGTH:6,ARP_STEP2:"ACCENT",ARP_STEP4:"REST",ARP_STEP6:"TIE"}],
  ],
  Motion: [
    ["Sodium Weather",["P",0,79,31],["S",0,32],["M",51,25],[16,45,79,33],"P",{SHAPE:"S&GLIDE"}],
    ["Night Telegraph",["S"],["T",-12,30],["D",50,34],[11,42,73,28],null,{ENV3_LOOP:"AD"}],
    ["Airborne Sparks",["F",0,82,34,39],["T",0,24],["B",74,15],[5,36,61,22],null,{NOISE_LEVEL:10,SHAPE:"S&H"}],
    ["Pressure Vox",["V",0,79,34,45],null,["B",72,12],[22,44,84,34],"R",{POLY:4}],
    ["Steel Mandala",["N"],["T",19,34],["B",73,14],[5,47,46,34],"R",{RING_LEVEL:31,RING_MIX:47}],
    ["Flux Switch",["T"],["P",12,29,36],["B",63,18],[16,43,74,34],null,{F3_ENABLE:"ON",F3_MODEL:"BIQUAD",F3_CUTOFF:65,F3_ENV:17,ENV5_ATTACK:22}],
    ["Low Radio",["B",0,83,36,28],["N",-12,25],["K",57,20],[13,40,76,29],"D",{SHAPE:"SQ"}],
    ["Paper Eclipse",["N"],["N",12,24],["B",73,19],[7,39,71,26],null,{F1_FM_SRC:"OSC2",F1_FM_AMT:9,POLY:4}],
  ],
};

function addOsc(params, n, [model, coarse = 0, level = 84, p1, p2]) {
  const prefix = `OSC${n}_`;
  Object.assign(params, {[prefix+"MODEL"]:oscModels[model], [prefix+"COARSE"]:coarse, [prefix+"LEVEL"]:level});
  if (p1 !== undefined) params[prefix + (model === "P" ? "WIDTH" : "P1")] = p1;
  if (p2 !== undefined) params[prefix+"P2"] = p2;
}

function addRoutes(params, routes) {
  routes.forEach(([source, dest, amount, via = "OFF", curve = "LINEAR"], i) => {
    const prefix = `MOD${i + 1}_`;
    assert(fields.get(dest)?.mod, dest);
    Object.assign(params, {[prefix+"SRC"]:source, [prefix+"DEST"]:dest, [prefix+"AMT"]:amount,
      [prefix+"VIA"]:via, [prefix+"CURVE"]:curve});
  });
}

function showcasePatch(family, row, i) {
  const [name, first, second, [filter, CUTOFF, RESONANCE], [ATTACK, DECAY, SUSTAIN, RELEASE], effect, extra] = row;
  const slow = family === "Pad" || family === "Motion";
  const layered = slow || i % 3 === 1;
  const params = {
    LEVEL:37, POLY:6, ATTACK, DECAY, SUSTAIN, RELEASE,
    F1_MODEL:filters[filter], CUTOFF, RESONANCE, F1_ENV: family === "Bass" || family === "Pluck" ? 22 : 13,
    FENV_DECAY:slow ? 42 : 29, FENV_SUSTAIN:slow ? 34 : 19, AMP_VEL:37,
    RATE:slow ? 14 + i : 28 + i, DEPTH:77, SHAPE:i % 2 ? "TRI" : "SINE",
    ...extra,
  };
  addOsc(params, 1, first);
  if (second) addOsc(params, 2, second);
  if (family === "Arp") params.ARP_ON = "ON";
  if (effect) {
    const [mixKey, secondKey, mix, setting] = fx[effect];
    Object.assign(params, {[mixKey]:mix,[secondKey]:setting});
  }
  if (layered) Object.assign(params, {
    LFO2_DEPTH:65,LFO2_RATE:32 + i,ENV3_ATTACK:slow ? 21 : 8,ENV3_DECAY:36,ENV3_SUSTAIN:41,
    ...(extra?.ENV3_LOOP ? {ENV3_SUSTAIN:0} : {}),
  });
  const featured = params.FM_2_1 ? "FM_2_1" : params.F1_FM_AMT ? "F1_FM_AMT" :
    params.FILTER_ROUTE ? "F2_CUTOFF" : params.F3_ENABLE ? "F3_CUTOFF" : params.DIST_MIX ? "DIST_INTENSITY" :
    params.RING_LEVEL ? "RING_LEVEL" : first[0] === "P" ? "OSC1_WIDTH" : second?.[0] === "P" ? "OSC2_WIDTH" :
    first[0] === "B" || first[0] === "V" || first[0] === "K" ? "OSC1_P1" :
    first[0] === "F" ? "OSC1_P2" : family === "Lead" ? "OSC1_FINE" : "CUTOFF";
  const depth = featured.endsWith("_FINE") || featured === "F1_FM_AMT" ? 4 : 11;
  const layer = (params.OSC2_LEVEL ?? 0) > 0;
  addRoutes(params, [
    ["VELOCITY","CUTOFF",15 + i,"OFF","EXP"],
    ["LFO1",featured,depth,layered ? "ENV3" : "OFF"],
    ["MOD WHEEL","F1_ENV",16],
    ["PRESSURE",featured,depth,layered ? "LFO2" : "OFF"],
    ["KEY","CUTOFF",9],
    [layered ? "LFO2" : "RANDOM",layer ? "OSC2_FINE" : "RESONANCE",layer ? 4 : 6,
      layered ? "MOD WHEEL" : "OFF", slow && i % 2 ? "STEP" : "LINEAR"],
    ["MACRO1","CUTOFF",19],
    ["MACRO2",featured,depth + 4],
    ["MACRO3",effect ? fx[effect][0] : layer ? "OSC2_LEVEL" : "F1_ENV",14],
    ["MACRO4",layered ? "FENV_DECAY" : "RESONANCE",12],
  ]);
  return {name,params,detail:`${oscModels[first[0]]}${second ? " + " + oscModels[second[0]] : ""} · ${filters[filter]}`,
    cue:`Macro 1 opens the filter. Macro 2 changes ${fields.get(featured).name.toLowerCase()}.`,
    routes:10, note:family === "Bass" ? 36 : 60};
}

// Tuned for the MIDI note listed per group, with optional pitch-envelope bite.
const drums = [
  ["Kick",36,[
    ["Sub Pill Kick",["N",0,97],null,0,0,24,85,30],
    ["Short Room Kick",["T",0,95],null,3,-22,19,65,21],
    ["Hard Cone Kick",["N",0,96],["T",12,21],4,6,26,75,39,{DIST_TYPE:"SOFT",DIST_INTENSITY:27,DIST_MIX:32}],
    ["Long Sine Kick",["N",0,96],null,1,0,37,81,25],
  ]],
  ["Snare",50,[
    ["Dry Wire Snare",["T",0,71],["N",7,25],84,7,23,69,14],
    ["Tight Rim Snare",["P",0,53,20],["T",7,34],75,26,19,73,11],
    ["Deep Box Snare",["T",-5,82],["T",7,22],78,-23,27,59,16],
    ["Clapwire Snare",["N",0,35],null,97,35,25,81,0,{FILTER_MODE:"BP",RESONANCE:23}],
  ]],
  ["Closed Hat",72,[
    ["Fine Closed Hat",["N",0,0],null,96,53,11,79,0,{FILTER_MODE:"HP"}],
    ["Metal Closed Hat",["F",0,41,73,78],null,88,28,14,74,0,{FILTER_MODE:"HP"}],
    ["Brush Tick",["N",0,0],null,98,25,16,73,0,{FILTER_MODE:"HP"}],
    ["Pedal Chik",["P",12,26,18],null,93,42,13,82,0,{FILTER_MODE:"HP"}],
  ]],
  ["Open Hat",72,[
    ["Loose Open Hat",["N",0,0],null,99,38,33,75,0,{FILTER_MODE:"HP"}],
    ["Silver Open Hat",["F",0,31,64,78],null,92,32,39,82,0,{FILTER_MODE:"HP"}],
    ["Splash Hat",["P",12,26,23],null,95,16,42,72,0,{FILTER_MODE:"HP"}],
    ["Dark Half Hat",["F",0,25,61,64],null,98,-2,28,67,0,{FILTER_MODE:"HP"}],
  ]],
  ["Tom",48,[
    ["Low Skin Tom",["N",-5,96],["T",7,21],5,-4,30,72,14],
    ["Middle Skin Tom",["T",0,86],["N",7,33],6,-14,29,74,12],
    ["High Skin Tom",["T",5,83],["N",12,26],7,5,26,79,9],
    ["Resonant Floor",["N",-7,91],["T",2,28],4,4,36,69,22],
  ]],
  ["Clap and Rim",57,[
    ["Palm Crack",["N",0,0],null,100,26,24,67,0,{FILTER_MODE:"BP",RESONANCE:25}],
    ["Slap Echo",["N",0,0],null,100,18,24,64,0,{LEVEL:65,FILTER_MODE:"BP",RESONANCE:20,DELAY_TIME:28,DELAY_MIX:15,DELAY_FEEDBACK:24}],
    ["Wood Rim",["T",0,86],["P",19,34,24],11,6,18,78,3],
    ["Hard Stick",["P",12,75,22],["N",0,32],13,22,16,84,6],
  ]],
  ["Metal",63,[
    ["Analog Cowbell",["P",4,75,43],["P",11,45,44],0,0,31,76,0,{LEVEL:65,FILTER_MODE:"BP",RESONANCE:14}],
    ["Small Triangle",["F",12,76,72,67],["N",19,22],5,20,40,91,0],
    ["Bronze Cymbal",["F",0,48,68,72],null,94,12,52,69,0,{FILTER_MODE:"HP"}],
    ["Ride Bell",["F",0,79,61,65],["T",19,23],20,27,46,82,0],
  ]],
  ["Shaker and FX",60,[
    ["Dry Seed Shaker",["N",0,0],null,100,35,21,70,0,{ATTACK:7,FILTER_MODE:"HP"}],
    ["Sand Shaker",["N",0,0],null,100,9,25,63,0,{ATTACK:9,FILTER_MODE:"BP",RESONANCE:12}],
    ["Laser Zap",["T",0,95],["N",12,22],11,12,26,77,42,{DELAY_TIME:182,DELAY_MIX:14,DELAY_FEEDBACK:31}],
    ["Low Spring Hit",["F",-7,78,47,50],["N",0,30],7,4,28,74,20],
  ]],
];

function drumPatch(family, note, row) {
  const [name, first, second, NOISE_LEVEL, NOISE_COLOR, DECAY, CUTOFF, pitch, extra] = row;
  const params = {
    LEVEL:53,POLY:4,ATTACK:0,DECAY,SUSTAIN:0,RELEASE:Math.min(32, DECAY),AMP_VEL:49,
    NOISE_LEVEL,NOISE_COLOR,CUTOFF,F1_MODEL:"BIQUAD",...extra,
  };
  addOsc(params, 1, first);
  if (second) addOsc(params, 2, second);
  const routes = [["VELOCITY",NOISE_LEVEL ? "NOISE_LEVEL" : "OSC1_LEVEL",15]];
  if (pitch) {
    Object.assign(params,{ENV3_DECAY:Math.min(23, Math.round(DECAY / 2)),ENV3_SUSTAIN:0});
    routes.push(["ENV3","OSC1_COARSE",pitch,"OFF","EXP"]);
    if (second && family === "Tom") routes.push(["ENV3","OSC2_COARSE",Math.round(pitch / 2)]);
  } else {
    routes.push(["VELOCITY","CUTOFF",10]);
  }
  addRoutes(params,routes);
  return {name,params,detail:family,cue:`Try MIDI note ${note} at different velocities.`,note,routes:routes.length};
}

const source = process.argv[2] ?? "build/rotterdam/bank-D-preview.prb";
const bank = decodeBank(readFileSync(source),schema);
const retained = bank.slice(96);
const names = new Set(retained.filter(Boolean).map(p => p.name.toLowerCase()));
const manifest = [];
const guide = ["# Bank D · Showcase and percussion","",
  "D000–D063 are showcase sounds, D064–D095 are percussion, and D096–D127 carry over from the source bank.",
  "Showcase patches use ten matrix slots and assign all four macros. Percussion uses velocity, pitch envelopes",
  "and noise color where they suit the sound. Suggested percussion notes are starting points, and each patch plays chromatically.",
  "Ordinary melodic patches request six voices. Heavier patches have lower caps. This pack has no new device CPU measurements.",""];
function addPatch(family, data) {
  const {name,params,detail,cue,note,routes} = data;
  assert(/^[ -~]{1,16}$/.test(name) && !names.has(name.toLowerCase()),name);
  names.add(name.toLowerCase());
  const values = {};
  for (const [key,raw] of Object.entries(params)) {
    const field = fields.get(key);
    assert(field,key);
    const value = typeof raw !== "string" ? raw : key.endsWith("_DEST") ?
      fields.get(raw)?.id : field.enum.indexOf(raw);
    assert(Number.isInteger(value) && value >= field.min && value <= field.max,`${name} / ${key}: ${raw}`);
    values[field.id] = value;
  }
  const normalized = normalizePatch({name,values},schema);
  for (let i = 1; i <= routes; i++) {
    for (const key of ["SRC","DEST","AMT"]) assert(normalized.values[fields.get(`MOD${i}_${key}`).id]);
  }
  const index = manifest.length;
  bank[index] = normalized;
  const slot = `D${String(index).padStart(3,"0")}`;
  manifest.push({slot,name,family,detail,cue,note,routes});
  guide.push(`| ${slot} | ${name} | ${detail} | ${note} |`);
}
function heading(name) {
  guide.push("",`## ${name}`,"","| Slot | Patch | Voice | MIDI note |","| --- | --- | --- | --- |");
}
for (const [family, entries] of Object.entries(showcase)) {
  heading(family);
  entries.forEach((row,i) => addPatch(family,showcasePatch(family,row,i)));
}
assert.equal(manifest.length,64);
for (const [family,note,entries] of drums) {
  heading(family);
  entries.forEach(row => addPatch("Percussion and FX",drumPatch(family,note,row)));
}
assert.equal(manifest.length,96);
assert.deepEqual(bank.slice(96),retained);
const bytes = encodeBank(bank,schema);
assert.deepEqual(decodeBank(bytes,schema),bank);
mkdirSync("build/d-showcase",{recursive:true});
writeFileSync("build/d-showcase/bank-D.prb",bytes);
writeFileSync("build/d-showcase/patches.json",JSON.stringify(manifest,null,2)+"\n");
writeFileSync("build/d-showcase/PATCH-LIST.md",guide.join("\n")+"\n");
console.log(`Validated ${manifest.length} new slots, ${retained.filter(Boolean).length} retained, ${bytes.length} bytes`);
