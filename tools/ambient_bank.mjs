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
const folder=resolve("build/ambient-b");
// Primary and satellite oscillators, interval palette, two drifting
// destinations and the wheel gesture. Interleave eight takes of each scene.
const scenes=[
  ["f",5,[0,7,12,19],"OSC1_P1","OSC2_P1","OSC1_P3",{OSC1_P3:34,OSC1_P2:61,CHORUS_MIX:20}],
  ["5",1,[-12,0,7,12],"F1_SHIFT","OSC1_P1","F1_SHAPE",{F1_MODEL:5,F1_SHAPE:22,NOISE_LEVEL:5}],
  ["6",0,[19,24,12,7],"CUTOFF","OSC2_LEVEL","RESONANCE",{F1_MODEL:6,F1_KEY:76,NOISE_LEVEL:8,ATTACK:11,RELEASE:74}],
  ["7",7,[0,12,19,-12],"OSC1_P2","OSC2_P2","FM_2_1",{OSC1_P2:14,OSC2_P2:11,OSC2_P1:60}],
  ["4",2,[0,0,7,-12],"F2_CUTOFF","CUTOFF","OSC2_LEVEL",{FILTER_ROUTE:7,F2_MODEL:4,F2_CUTOFF:48,CHORUS_MIX:28}],
  ["9",5,[-12,-5,7,0],"OSC1_P1","OSC2_P2","NOISE_LEVEL",{SUB_LEVEL:23,PHASER_MIX:26,PHASER_RATE:4}],
  ["1",6,[12,19,24,7],"OSC2_LEVEL","OSC1_FINE","RING_LEVEL",{OSC2_LEVEL:26,DELAY_SPREAD:79,REVERB_MODEL:1}],
  ["d",0,[-12,0,12,-5],"OSC1_P1","RESONANCE","F1_FM_AMT",{F1_FM_SRC:2,F1_FM_AMT:4,OSC1_P1:22,CUTOFF:44}],
  ["f",6,[7,12,19,24],"OSC1_P3","OSC1_P2","OSC2_LEVEL",{OSC1_P3:65,ATTACK:21,DELAY_FEEDBACK:58,NOISE_LEVEL:4}],
  ["c",3,[0,-12,7,12],"OSC2_WIDTH","OSC1_P1","F2_CUTOFF",{FILTER_ROUTE:4,F2_MODEL:6,F2_CUTOFF:38,F2_RESONANCE:35}],
  ["0",7,[7,14,19,24],"FM_2_1","OSC2_P2","RING_LEVEL",{FM_2_1:9,OSC2_P2:18,OSC2_P1:20,REVERB_MODEL:5}],
  ["b",5,[0,12,-5,7],"OSC2_P1","NOISE_COLOR","OSC2_LEVEL",{NOISE_LEVEL:11,CHORUS_MIX:21,CHORUS_RATE:5}],
  ["e",1,[-12,-5,0,12],"OSC1_P1","PHASER_MIX","CUTOFF",{CUTOFF:37,PHASER_MIX:31,PHASER_RATE:6,PHASER_FEEDBACK:-42}],
  ["8",6,[19,12,7,0],"OSC1_P1","OSC2_LEVEL","F1_SHIFT",{F1_MODEL:5,ATTACK:16,REVERB_MODEL:4,REVERB_MIX:29}],
  ["3",4,[0,7,-12,0],"OSC1_WIDTH","F2_CUTOFF","OSC2_LEVEL",{FILTER_ROUTE:6,F2_MODE:2,F2_CUTOFF:42,OSC1_WIDTH:39,CHORUS_MIX:22}],
  ["a",0,[24,19,12,7],"OSC1_P1","RING_LEVEL","OSC1_LEVEL",{OSC1_LEVEL:32,OSC2_LEVEL:64,RING_LEVEL:8,CUTOFF:47,DELAY_MIX:29}]
];
let seed=23071;
function pick(n){
  seed=(Math.imul(seed,1664525)+1013904223)>>>0;
  return Math.floor(seed/4294967296*n);
}
for(let take=0;take<8;take++){
  const pool=scenes.slice();
  while(pool.length){
    const [model,second,intervals,a,b,wheel,scene]=pool.splice(pick(pool.length),1)[0];
    const name=String(patches.length).padStart(3,"0");
    const amount=key=>({FM_2_1:9,OSC1_FINE:8,RING_LEVEL:9,RESONANCE:12,NOISE_COLOR:48}[key]??(15+pick(14)));
    const params={
      OSC1_MODEL:parseInt(model,16),OSC1_P1:model==="7"?[0,7,20,33,47,60,73,100][take]:15+pick(63),
      OSC2_MODEL:second,OSC2_LEVEL:21+pick(26),OSC2_COARSE:intervals[take%4],OSC2_FINE:pick(25)-12,
      ATTACK:26+pick(33),RELEASE:49+pick(25),SUSTAIN:61+pick(37),AMP_VEL:21,
      CUTOFF:46+pick(36),RESONANCE:10+pick(23),F1_MODEL:pick(5),
      RATE:2+pick(12),SHAPE:[0,1,6,7][take%4],DEPTH:82,
      LFO2_RATE:7+pick(17),LFO2_SHAPE:[7,6,0,1,5,7,0,6][take],LFO2_DEPTH:74,
      MOD1_SRC:"MOD WHEEL",MOD1_DEST:wheel,MOD1_AMT:wheel==="FM_2_1"?19:wheel==="NOISE_LEVEL"?23:39,
      MOD2_SRC:"LFO1",MOD2_DEST:a,MOD2_AMT:amount(a),
      MOD3_SRC:"LFO2",MOD3_DEST:b,MOD3_AMT:amount(b),
      REVERB_MODEL:take%2?5:2,REVERB_MIX:28+pick(17),REVERB_SIZE:68+pick(30),REVERB_DECAY:60+pick(25),
      DELAY_TIME:235+pick(310),DELAY_MIX:12+pick(13),DELAY_FEEDBACK:33+pick(27),...scene
    };
    if(take>=4) Object.assign(params,{OSC3_LEVEL:11+pick(10),OSC3_COARSE:[-12,7,12,19][take-4]});
    const knobs=[wheel==="CUTOFF"?"RESONANCE":"CUTOFF",wheel==="OSC2_LEVEL"?"SUB_LEVEL":"OSC2_LEVEL","RATE","REVERB_MIX"];
    knobs.forEach((key,k)=>{
      params[`MAC${k+1}_1_DEST`]=key;
      params[`MAC${k+1}_1_AMT`]=[params.CUTOFF>60?-32:27,29,25,26][k];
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
