// SPDX-License-Identifier: GPL-3.0-only
import assert from "node:assert/strict";
import { mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { resolve } from "node:path";
import { encodeBank, patchRoom, patchSlots, normalizePatch } from "../web/patch-format.js";
import { zip } from "../third_party/fm1-base/web/companion/zip.js";

const rows = JSON.parse(readFileSync(new URL("../web/params.json", import.meta.url))).parameters;
const fields = new Map(rows.map(p => [p.key, p]));
const schema = new Map(rows.map(p => [p.id, p]));
const utf8 = text => new TextEncoder().encode(text);
const patches = [];
const folder=resolve("build/hard-leads-b");
// Carrier, layer, interval, distortion, wheel destination/depth and voicing.
// Keep part of the unprocessed attack in the mix even on the crushed leads.
const designs=[
  // Saw walls
  [4,2,0,4,"OSC1_P2",47,{OSC1_P1:72,OSC1_P2:29,UNISON:3}],
  [2,3,-12,6,"OSC2_WIDTH",56,{OSC2_WIDTH:17,PHASER_MIX:17,PHASER_RATE:8}],
  [2,2,0,5,"DETUNE",42,{UNISON:3,SPREAD:78,OSC2_FINE:17}],
  [4,4,12,3,"F1_FM_AMT",28,{F1_FM_SRC:2,OSC2_P1:68,F1_MODEL:2}],
  // Pick noise, plucked strings, harmonics and amp squeal
  [6,2,0,4,"FM_1_1",22,{OSC1_P1:74,OSC1_P2:68,OSC2_LEVEL:71}],
  [3,6,7,6,"RING_LEVEL",38,{OSC1_WIDTH:21,OSC2_P1:84,DRIVE:64}],
  [12,2,-12,4,"OSC1_P1",53,{OSC1_P1:29,OSC1_P2:78,NOISE_LEVEL:4}],
  [2,0,19,7,"OSC2_LEVEL",57,{OSC2_LEVEL:17,FM_2_1:9,DIST_MIX:46}],
  // Parallel fifths and octave stacks
  [2,2,7,4,"OSC3_LEVEL",43,{OSC3_MODEL:3,OSC3_COARSE:12,OSC3_LEVEL:27}],
  [9,3,-12,3,"OSC1_P2",51,{OSC1_P2:26,OSC2_WIDTH:35,SUB_LEVEL:22}],
  [4,2,-5,6,"OSC3_LEVEL",55,{OSC3_MODEL:2,OSC3_COARSE:7,OSC3_LEVEL:18}],
  [3,4,19,4,"OSC1_WIDTH",52,{OSC1_WIDTH:14,OSC3_MODEL:1,OSC3_COARSE:-12,OSC3_LEVEL:48}],
  // Resonance and wah
  [2,3,0,4,"CUTOFF",45,{F1_MODEL:2,CUTOFF:38,RESONANCE:58,F1_ENV:48}],
  [14,2,-12,6,"RESONANCE",34,{F1_MODEL:1,RESONANCE:44,CUTOFF:56,OSC1_P1:29}],
  [4,1,0,3,"F2_CUTOFF",47,{FILTER_ROUTE:4,F2_MODE:1,F2_CUTOFF:34,F2_RESONANCE:63}],
  [3,2,12,5,"CUTOFF",39,{F1_MODEL:4,FILTER_MODE:3,RESONANCE:57,CUTOFF:44,F1_ENV:-17}],
  // Metallic operators
  [7,0,12,4,"OSC1_P2",43,{OSC1_P1:20,OSC1_P2:37,OSC1_P3:13}],
  [0,7,19,6,"FM_2_1",31,{FM_2_1:24,OSC2_P1:20,OSC2_P2:19}],
  [11,3,7,5,"FM_2_1",27,{FM_TYPE_2_1:1,FM_2_1:17,OSC2_WIDTH:23}],
  [7,1,-12,4,"OSC1_P3",42,{OSC1_P1:60,OSC1_P2:23,FM_2_1:12}],
  // Bit edges and stepped waves
  [10,2,0,8,"OSC1_P1",57,{OSC1_P1:22,DIST_INTENSITY:49}],
  [14,3,-12,9,"DIST_MIX",44,{DIST_MIX:39,DIST_INTENSITY:52,OSC1_P1:65}],
  [8,2,12,5,"RING_LEVEL",46,{OSC1_P1:72,OSC2_LEVEL:43}],
  [12,7,0,8,"DIST_INTENSITY",30,{DIST_INTENSITY:42,DIST_MIX:58,OSC1_P2:79}],
  // Vowel sweeps
  [5,2,0,4,"OSC1_P1",67,{OSC1_P1:18,OSC1_P2:72}],
  [2,3,-12,6,"F1_SHAPE",68,{F1_MODEL:5,F1_SHAPE:14,OSC2_WIDTH:24}],
  [5,5,7,3,"OSC2_P1",69,{OSC1_P1:71,OSC2_P1:13,OSC2_LEVEL:64}],
  [13,2,0,5,"F1_SHIFT",83,{F1_MODEL:5,F1_SHIFT:-42,F1_SHAPE:63}],
  // Feedback, comb and cross modulation
  [13,1,-12,4,"OSC1_P1",46,{OSC1_P1:38,OSC1_P2:66}],
  [2,0,12,6,"F1_FM_AMT",37,{F1_FM_SRC:2,F1_FM_AMT:9,F1_MODEL:6,RESONANCE:39}],
  [4,7,7,5,"FM_1_1",27,{FM_1_1:8,OSC2_P1:20,OSC2_LEVEL:32}],
  [13,3,0,7,"FM_2_1",26,{FM_TYPE_2_1:1,FM_2_1:14,DIST_MIX:52,OSC1_P1:57}]
];
for(let pass=0;pass<4;pass++){
  for(let n=0;n<32;n++){
    const i=(n*[13,19,11,23][pass]+pass*9)%32;
    const [main,layer,interval,dist,wheel,amount,voice]=designs[i];
    const name=String(patches.length).padStart(3,"0");
    const j=i%4;
    // Tight retrigger, sliding solo, wide unison, then a short barking attack.
    const params={
      LEVEL:19,VOICE_MODE:["MONO LAST","LEGATO","UNI MONO","MONO HIGH"][pass],
      GLIDE_MS:[0,54+j*26,23,0][pass],UNISON:pass===2?3:1,
      OSC1_MODEL:main,OSC2_MODEL:layer,OSC2_COARSE:interval,OSC2_LEVEL:46+j*6,
      OSC2_FINE:[-4,9,-12,3][pass],AMP_VEL:17,DECAY:22+j*6,SUSTAIN:[86,94,83,63][pass],
      RELEASE:[7,19,12,5][pass],F1_MODEL:[2,0,4,1][pass],CUTOFF:61+j*6,
      RESONANCE:14+j*6,DRIVE:35+pass*8,F1_ENV:27,FENV_DECAY:[15,32,23,10][pass],FENV_SUSTAIN:0,
      DIST_TYPE:dist,DIST_INTENSITY:61+j*7,DIST_MIX:[72,63,76,84][pass],
      COMP_ON:1,COMP_THRESHOLD:-17,COMP_RATIO:6,COMP_ATTACK:8,COMP_RELEASE:83,
      MOD1_SRC:"MOD WHEEL",MOD1_DEST:wheel,MOD1_AMT:amount,...voice
    };
    if(params.UNISON>1) params.DETUNE=[14,23,31,9][pass];
    if(pass===1) Object.assign(params,{DELAY_TIME:285+j*24,DELAY_MIX:12});
    if(i>=4&&i<8 || pass===3){
      Object.assign(params,{ENV3_DECAY:6+j*2,ENV3_SUSTAIN:0,MOD2_SRC:"ENV3",
        MOD2_DEST:i<8?"NOISE_LEVEL":"OSC1_COARSE",MOD2_AMT:i<8?24:5+j});
    }
    if(pass===1||i>=24&&i<28){
      Object.assign(params,{MOD3_SRC:"LFO1",MOD3_DEST:i>=24&&i<28?(main===5?"OSC1_P1":"F1_SHAPE"):"OSC1_FINE",
        MOD3_AMT:13,DEPTH:93,RATE:42+j,LFO1_FADE:28});
    }
    const knobs=["CUTOFF","DIST_MIX","OSC2_LEVEL","RING_LEVEL","RESONANCE"].filter(k=>k!==wheel).slice(0,4);
    knobs.forEach((key,k)=>{
      params[`MAC${k+1}_1_DEST`]=key;
      params[`MAC${k+1}_1_AMT`]=params[key]>56?-35:32;
    });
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
    patches.push(normalizePatch({name,values},schema));
  }
}
const slots = [...patches, ...Array(patchSlots - patches.length).fill(null)];
const binary = encodeBank(slots, schema);
const manifest = { format:"prism-bank", version:1, metadata:{} };
const archive = zip([{name:"bank-B.prb", data:binary}, {name:"banks.json", data:utf8(JSON.stringify(manifest))}]);
mkdirSync(folder, {recursive:true});
writeFileSync(resolve(folder, "bank-B.prb"), binary);
writeFileSync(resolve(folder, "gravitone-bank-b.zip"), archive);
console.log(binary.length);
