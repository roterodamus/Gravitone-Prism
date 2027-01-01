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
const folder=resolve("build/fx-b");
// Four takes per effect. Rows specify carrier, pitch, noise, filter,
// primary motion, secondary motion and the wheel gesture.
const scenes=[
  // Rotor blades, turbine, piston and flyby
  [3,-24,67,43,"NOISE_LEVEL",65,"OSC1_LEVEL",48,"RATE",{SHAPE:3,RATE:49,LFO1_SYM:21,OSC1_WIDTH:13}],
  [0,12,52,60,"OSC1_FINE",28,"CUTOFF",18,"OSC1_COARSE",{ATTACK:41,FILTER_MODE:1,RESONANCE:48}],
  [14,-21,23,48,"CUTOFF",35,"OSC1_P1",24,"RATE",{SHAPE:2,RATE:39,DIST_TYPE:3,DIST_INTENSITY:55}],
  [4,-12,43,58,"OSC1_COARSE",-23,"NOISE_COLOR",41,"OSC1_COARSE",{RATE:8,SHAPE:4,ATTACK:32,RELEASE:44,PHASER_MIX:42}],
  // Dry crack, blast, ricochet and metal strike
  [0,-19,94,42,"CUTOFF",58,"OSC1_COARSE",72,"RESONANCE",{DECAY:16,ENV3_DECAY:6,OSC1_LEVEL:63,REVERB_MODEL:3}],
  [1,-24,92,32,"CUTOFF",47,"OSC1_COARSE",39,"NOISE_COLOR",{DECAY:48,ENV3_DECAY:13,REVERB_MIX:31,NOISE_COLOR:-55}],
  [0,17,14,86,"OSC1_COARSE",-78,"OSC1_FINE",93,"DELAY_MIX",{DECAY:31,ENV3_DECAY:21,DELAY_TIME:119,RESONANCE:8}],
  [7,-7,34,72,"FM_2_1",44,"RING_LEVEL",61,"OSC2_COARSE",{OSC2_COARSE:17,F1_MODEL:6,DECAY:29,ENV3_DECAY:14}],
  // Talking throat, vocoder, alien syllables and whisper
  [5,-12,8,66,"F1_SHAPE",49,"OSC1_P1",42,"F1_SHIFT",{SHAPE:6,RATE:33}],
  [2,-5,13,57,"F1_SHIFT",52,"F1_SHAPE",30,"RATE",{SHAPE:5,RATE:44,OSC2_MODEL:3,OSC2_LEVEL:26,OSC2_COARSE:7}],
  [5,7,5,72,"OSC1_COARSE",19,"F1_SHIFT",47,"OSC1_P2",{SHAPE:5,RATE:49,AMP_LOOP:1,ATTACK:6,DECAY:24,SUSTAIN:0}],
  [3,-12,85,70,"NOISE_COLOR",54,"F1_SHAPE",39,"F1_SHIFT",{OSC1_LEVEL:9,ATTACK:24,RELEASE:33}],
  // Growl, insect, howl and amphibian
  [13,-24,21,45,"OSC1_P1",34,"CUTOFF",23,"FM_2_1",{OSC2_COARSE:-17,SHAPE:6,RATE:46,DRIVE:46}],
  [3,22,6,89,"OSC1_LEVEL",64,"OSC1_COARSE",6,"RATE",{RATE:65,SHAPE:2,OSC1_WIDTH:9,LFO2_SHAPE:5}],
  [1,0,9,67,"OSC1_COARSE",9,"F1_SHIFT",29,"OSC1_COARSE",{F1_MODEL:5,ATTACK:35,RELEASE:49,RATE:13}],
  [12,-19,7,47,"CUTOFF",41,"OSC1_P1",32,"RATE",{AMP_LOOP:1,DECAY:22,ATTACK:8,SUSTAIN:0,RESONANCE:53}],
  // Blaster, tractor beam, sonar and jump drive
  [0,-9,4,91,"OSC1_COARSE",95,"FM_2_1",20,"RING_LEVEL",{DECAY:23,ENV3_DECAY:24,OSC2_COARSE:12}],
  [7,-12,7,80,"OSC1_P2",38,"OSC1_COARSE",14,"RATE",{PHASER_MIX:51,RATE:27,SHAPE:3}],
  [0,12,0,83,"OSC1_FINE",24,"RING_LEVEL",15,"DELAY_FEEDBACK",{DECAY:22,ENV3_DECAY:12,DELAY_TIME:517,DELAY_MIX:41,DELAY_FEEDBACK:45}],
  [15,-18,31,55,"OSC1_COARSE",43,"OSC1_P2",43,"OSC1_P3",{RATE:8,SHAPE:3,ATTACK:29,RELEASE:36}],
  // Thunder, rain, wind and bubbles
  [13,-24,95,34,"CUTOFF",31,"NOISE_LEVEL",-45,"DRIVE",{DECAY:64,ENV3_DECAY:12,NOISE_COLOR:-69,REVERB_MIX:39}],
  [6,12,76,71,"RESONANCE",25,"OSC1_LEVEL",20,"NOISE_COLOR",{OSC1_LEVEL:16,F1_MODEL:6,SHAPE:5,RATE:71,NOISE_COLOR:31}],
  [0,0,91,46,"CUTOFF",19,"NOISE_LEVEL",26,"RESONANCE",{OSC1_LEVEL:0,FILTER_MODE:1,RESONANCE:49,ATTACK:39,RATE:7,SHAPE:6}],
  [0,0,4,78,"OSC1_COARSE",33,"CUTOFF",22,"RATE",{SHAPE:5,RATE:43,AMP_LOOP:1,ATTACK:5,DECAY:12,SUSTAIN:0,DELAY_MIX:26}],
  // Corrupt data, radio tuning, relay and brownout
  [10,0,8,78,"OSC1_COARSE",45,"OSC1_P1",43,"RATE",{RATE:62,SHAPE:5,DIST_TYPE:8,DIST_INTENSITY:55}],
  [0,14,66,61,"OSC1_COARSE",35,"NOISE_LEVEL",42,"CUTOFF",{FILTER_MODE:1,RESONANCE:62,SHAPE:6,RATE:15}],
  [8,-9,42,69,"NOISE_LEVEL",48,"RING_LEVEL",43,"RATE",{AMP_LOOP:1,DECAY:10,SUSTAIN:0,SHAPE:2,RATE:37}],
  [2,-21,23,50,"OSC1_LEVEL",55,"FM_2_1",25,"DIST_INTENSITY",{SHAPE:2,RATE:56,DIST_TYPE:9,DIST_INTENSITY:34}],
  // Moving resonant cavity, liquid glass, tearing tape and unstable feedback
  [15,5,39,45,"OSC1_P3",41,"CUTOFF",34,"F1_SHAPE",{F1_MODEL:5,OSC1_P3:53,RELEASE:48}],
  [6,17,18,72,"RING_LEVEL",46,"OSC2_COARSE",37,"FM_2_1",{OSC2_MODEL:7,F1_MODEL:6,DELAY_MIX:31}],
  [11,-7,51,63,"OSC1_COARSE",-45,"NOISE_COLOR",62,"RATE",{SHAPE:4,DIST_TYPE:6,DIST_INTENSITY:48}],
  [13,0,16,61,"F1_FM_AMT",27,"OSC1_P1",41,"RESONANCE",{F1_FM_SRC:2,F1_MODEL:6,PHASER_MIX:38,DELAY_MIX:22}]
];
for(let take=0;take<4;take++){
  for(let n=0;n<32;n++){
    const i=(n*[13,19,23,11][take]+take*7)%32;
    const [model,pitch,noise,cut,a,x,b,y,wheel,extra]=scenes[i];
    const name=String(patches.length).padStart(3,"0");
    const hit=[4,5,6,7,16,18,20].includes(i);
    const params={
      LEVEL:21,OSC1_MODEL:model,OSC1_COARSE:pitch,OSC1_LEVEL:48,OSC1_KEYFOLLOW:[66,100,35,81][take],
      OSC1_P1:[20,62,34,79][take],OSC1_P2:[37,19,74,55][take],
      NOISE_LEVEL:noise,NOISE_COLOR:[-22,15,-52,48][take],CUTOFF:cut,RESONANCE:21,
      F1_MODEL:i>=8&&i<12?5:[3,2,4,1][take],AMP_VEL:27,RELEASE:hit?36:14,
      REVERB_MIX:[8,23,13,32][take],REVERB_SIZE:[31,83,56,94][take],
      MOD1_SRC:"MOD WHEEL",MOD1_DEST:wheel,MOD1_AMT:wheel==="RATE"?26:wheel==="OSC1_COARSE"?32:40,
      MOD2_SRC:hit?"ENV3":"LFO1",MOD2_DEST:a,MOD2_AMT:x,
      MOD3_SRC:hit?"ENV3":"LFO2",MOD3_DEST:b,MOD3_AMT:y,
      ...(hit?{SUSTAIN:0,ENV3_SUSTAIN:0}:{RATE:22,DEPTH:100,SHAPE:1,LFO2_RATE:[9,17,32,41][take],LFO2_DEPTH:86,LFO2_SHAPE:[6,0,5,3][take]}),
      ...extra
    };
    if(hit){
      params.DECAY+=take*3;
      params.ENV3_DECAY+=take*2;
      if(take===1) Object.assign(params,{DELAY_TIME:173,DELAY_MIX:21});
      if(take===2) Object.assign(params,{DIST_TYPE:4,DIST_INTENSITY:41,DIST_MIX:35});
      if(take===3) Object.assign(params,{F2_MODEL:6,FILTER_ROUTE:4,F2_CUTOFF:44});
    }else{
      params.RATE+=[0,-4,8,15][take];
      if(take===1) Object.assign(params,{DELAY_MIX:23,DELAY_TIME:147+i*9});
      if(take===2) Object.assign(params,{MOD4_SRC:"LFO2",MOD4_DEST:"RATE",MOD4_AMT:15});
      if(take===3) Object.assign(params,{FILTER_ROUTE:7,F2_MODEL:6,F2_CUTOFF:48,F2_RESONANCE:39});
    }
    const knobs=[hit?"ENV3_DECAY":"RATE","CUTOFF","NOISE_LEVEL","REVERB_MIX","RESONANCE"].filter(k=>k!==wheel).slice(0,4);
    knobs.forEach((key,k)=>{
      params[`MAC${k+1}_1_DEST`]=key;
      params[`MAC${k+1}_1_AMT`]=(params[key]>55?-1:1)*32;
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
