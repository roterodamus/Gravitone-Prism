// SPDX-License-Identifier: GPL-3.0-only
import assert from "node:assert/strict";
import { mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { resolve } from "node:path";
import { encodeBank, decodeBank, patchRoom, patchSlots, normalizePatch } from "../web/patch-format.js";
import { zip, unzip } from "../third_party/fm1-base/web/companion/zip.js";

const rows = JSON.parse(readFileSync(new URL("../web/params.json", import.meta.url))).parameters;
const fields = new Map(rows.map(p => [p.key, p]));
const schema = new Map(rows.map(p => [p.id, p]));
const utf8 = text => new TextEncoder().encode(text);
const patches = [];
const folder=resolve("build/numbered-b");
// Each row selects eight carriers for one instrument design. Shuffle designs
// within each group of sixteen so neighbouring slots take different paths.
const carriers=[
  "d247e3c9","f5491b63","670ac8d5","ce32b754",
  "a6e357cf","53f2db94","7d0bc918","6f507ac2",
  "830ed47b","471c9fb5","f36dc82a","9a73e2c6",
  "5cb047df","d3ae8527","6b7091fc","f5d6e74a"
];
let seed=39127;
function draw(n){
  seed=(Math.imul(seed,1664525)+1013904223)>>>0;
  return Math.floor(seed/4294967296*n);
}
for(let j=0;j<8;j++){
  const order=carriers.map((_,i)=>i);
  for(let k=15;k>0;k--){
    const r=draw(k+1);
    [order[k],order[r]]=[order[r],order[k]];
  }
  for(const kind of order){
    const name=String(patches.length).padStart(3,"0");
    const m=parseInt(carriers[kind][j],16);
    const color=["OSC2_LEVEL","OSC1_P1","CUTOFF","OSC1_WIDTH","OSC1_P2","OSC1_P1","OSC1_P2","OSC1_P2",
      "OSC1_P1","OSC1_P2","OSC1_P1","OSC1_P1","OSC1_P1","OSC1_P1","OSC1_P1","OSC1_P3"][m];
    const params={
      OSC1_MODEL:m,OSC1_P1:m===7?[20,60,7,33,0,47,100,20][j]:12+draw(52),
      OSC1_P2:15+draw(42),OSC1_P3:m===15?51:draw(22),OSC1_WIDTH:20+draw(38),
      OSC2_MODEL:draw(8),OSC2_LEVEL:18+draw(25),OSC2_COARSE:[0,12,-12,7,19,0,-5,24][j],
      OSC2_FINE:draw(17)-8,AMP_VEL:20+draw(32),DECAY:23+draw(38),SUSTAIN:45+draw(43),
      RELEASE:12+draw(23),F1_MODEL:draw(5),CUTOFF:54+draw(21),RESONANCE:9+draw(23),
      RATE:12+draw(34),DEPTH:82,SHAPE:draw(8),REVERB_MIX:8+draw(12)
    };
    const set=p=>Object.assign(params,p);
    const route=(n,src,dest,amt)=>set({[`MOD${n}_SRC`]:src,[`MOD${n}_DEST`]:dest,[`MOD${n}_AMT`]:amt});
    const envelope=(dest,amt,time)=>{
      set({ENV3_DECAY:time,ENV3_SUSTAIN:0});
      route(3,"ENV3",dest,amt);
    };
    const echo=(time,mix)=>set({DELAY_TIME:time,DELAY_MIX:mix,DELAY_FEEDBACK:31+draw(31)});
    const dual=(model,mode)=>set({FILTER_ROUTE:mode,F2_MODEL:model,F2_CUTOFF:36+draw(49),F2_RESONANCE:26+draw(24)});
    let wheel=color, amount=36, movement="CUTOFF", depth=13;
    switch(kind){
      case 0: // Elastic bass with a short pitch scoop
        set({VOICE_MODE:"LEGATO",GLIDE_MS:38+draw(83),SUB_LEVEL:40,F1_MODEL:2,CUTOFF:39+draw(17),F1_ENV:38,FENV_DECAY:24,FENV_SUSTAIN:0,RELEASE:9});
        envelope("OSC1_COARSE",j%2?-8:19,10+j);
        wheel="F1_ENV"; break;
      case 1: // Slowly exchanging stereo layers
        set({ATTACK:32+draw(24),RELEASE:61,RATE:7+j,CHORUS_MIX:28,REVERB_MIX:34,OSC2_LEVEL:48});
        dual(j%2?5:6,"STEREO"); movement="F2_CUTOFF"; depth=-29;
        wheel="OSC2_LEVEL"; break;
      case 2: // Struck ceramic and wire
        set({SUSTAIN:0,OSC2_MODEL:0,OSC2_COARSE:[19,24,7,16,12,22,10,0][j],RING_LEVEL:12,REVERB_MIX:24});
        envelope("RING_LEVEL",53,11+j*3); wheel="FM_2_1"; amount=21; break;
      case 3: // Sliding solo, wheel brings in vibrato and overtones
        set({VOICE_MODE:"LEGATO",GLIDE_MS:46+draw(122),RATE:42,SHAPE:0,MOD1_VIA:"LFO1",SUSTAIN:89});
        echo(270+j*21,19); wheel="OSC1_FINE"; amount=17;
        route(3,"MOD WHEEL",color,24); depth=4; break;
      case 4: // Uneven accents against a repeating echo
        set({ARP_ON:1,ARP_LENGTH:[5,7,11,13,8,6,9,15][j],ARP_DIV:2+j%3,ARP_TYPE:j%7,ARP_OCT:2,
          ARP_STEP1:2,ARP_STEP3:0,ARP_STEP5:j%2?3:2,ARP_GATE:22+draw(44),SUSTAIN:14,RELEASE:14,DELAY_CLOCK:1,DELAY_DIV:2});
        echo(250,24); wheel="DELAY_FEEDBACK"; amount=23; break;
      case 5: // Vowel choir with a second resonator
        set({F1_MODEL:5,F1_SHAPE:22,ATTACK:26,RELEASE:52,OSC2_MODEL:5,RATE:9+j,PHASER_MIX:21});
        dual(6,"PARALLEL"); movement="F1_SHIFT"; depth=38; wheel="F1_SHAPE"; amount=66; break;
      case 6: // Two-stage FM tine
        set({OSC2_MODEL:7,OSC2_P1:20,OSC2_P2:6,OSC2_LEVEL:41,OSC2_COARSE:j%2?12:0,SUSTAIN:12,DECAY:57,CHORUS_MIX:23});
        envelope("OSC2_P2",47,24+j*3); route(4,"VELOCITY","FM_2_1",13); wheel="FM_2_1"; amount=18; break;
      case 7: // Plucked resonator, moving excitation
        set({F1_MODEL:6,F1_KEY:82,NOISE_LEVEL:4,SUSTAIN:16,RELEASE:41,REVERB_MIX:28});
        envelope("NOISE_LEVEL",39,9+j); movement="OSC2_FINE"; wheel="RESONANCE"; break;
      case 8: // Grit bass with an octave anchor
        set({VOICE_MODE:"MONO LOW",SUB_LEVEL:46,OSC2_COARSE:-12,RELEASE:8,DIST_TYPE:[2,4,5,6,8,9,3,7][j],DIST_MIX:21,DIST_INTENSITY:49});
        envelope("CUTOFF",29,18+j); wheel="DIST_MIX"; amount=52; movement=color; break;
      case 9: // Swelling split chorale
        set({ATTACK:26+draw(24),RELEASE:54,OSC2_LEVEL:52,OSC2_FINE:-11,RATE:10,CHORUS_MIX:31,REVERB_MIX:25});
        dual(3,"SPLIT"); set({F2_MODE:"HP",F2_CUTOFF:34}); movement="OSC2_LEVEL";depth=32;wheel="F2_CUTOFF";break;
      case 10: // Sample-and-hold filter rhythm
        set({LFO1_CLOCK:1,LFO1_DIV:3+j%3,SHAPE:j%2?5:2,RESONANCE:43,PHASER_MIX:14});
        echo(110+j*39,23);depth=31;wheel="PHASER_FEEDBACK";amount=32;break;
      case 11: // Clocked stabs, alternate notes acquire a different partial
        set({ARP_ON:1,ARP_TYPE:j%2?6:5,ARP_LENGTH:6+j,ARP_STEP2:0,ARP_STEP4:2,ARP_STEP6:0,ARP_SWING:17+j*3,
          ARP_GATE:36,ARP_DIV:1+j%3,RELEASE:16,F1_ENV:33,FENV_DECAY:21,FENV_SUSTAIN:0});
        route(3,"RANDOM","OSC2_LEVEL",32);wheel="RING_LEVEL";break;
      case 12: // Breath-controlled solo
        set({VOICE_MODE:"LEGATO",GLIDE_MS:81,ATTACK:7,NOISE_LEVEL:3,F1_MODEL:5,F1_SHAPE:32,REVERB_MIX:21});
        envelope("NOISE_LEVEL",19,12);route(4,"PRESSURE","F1_SHIFT",34);
        movement="OSC1_FINE";depth=8;wheel="F1_SHAPE";break;
      case 13: // Filter FM and parallel clean signal
        dual(3,"PARALLEL");set({F1_FM_SRC:j%2?"OSC2":"RING",F1_FM_AMT:13,RING_LEVEL:18,DRIVE:29,FM_TYPE_2_1:"XMOD",FM_2_1:11});
        wheel="F1_FM_AMT";movement="FM_2_1";depth=10;break;
      case 14: // Echoing shards, pitch drops out of the attack
        set({SUSTAIN:0,RELEASE:39,REVERB_MIX:26,REVERB_SIZE:81,OSC2_MODEL:6});
        envelope("OSC1_COARSE",j%2?25:-19,8+j*2);echo(137+j*47,28);wheel="OSC2_LEVEL";break;
      case 15: // Long, unstable soundscapes
        set({ATTACK:37,RELEASE:66,REVERB_MIX:37,RATE:6+j,SHAPE:6,LFO2_RATE:9,LFO2_DEPTH:80,OSC2_MODEL:5});
        route(3,"LFO2","OSC2_P1",36);echo(490,21);movement=color;depth=28;wheel="RING_LEVEL";break;
    }
    route(1,"MOD WHEEL",wheel,amount);
    route(2,"LFO1",movement,depth);
    const controls=[color,"CUTOFF","OSC2_LEVEL","CHORUS_MIX","REVERB_MIX","RING_LEVEL","PHASER_MIX"]
      .filter((key,i,a)=>key!==wheel&&a.indexOf(key)===i).slice(0,4);
    controls.forEach((key,i)=>{
      params[`MAC${i+1}_1_DEST`]=key;
      params[`MAC${i+1}_1_AMT`]=key==="CUTOFF"?-29:32;
    });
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
    patches.push(normalizePatch({name,values},schema));
  }
}
const count=128;
assert.equal(patches.length, count);
assert.equal(new Set(patches.map(p => p.name)).size, count);
assert.equal(new Set(patches.map(p => JSON.stringify(p.values))).size, count);
const slots = [...patches, ...Array(patchSlots - patches.length).fill(null)];
const binary = encodeBank(slots, schema);
assert(binary.byteLength <= patchRoom);
const decoded = decodeBank(binary, schema);
for (const [i,p] of decoded.entries()) {
  assert.equal(p.name,String(i).padStart(3,"0"));
  const targets=new Set();
  for(let k=1;k<=4;k++){
    const dest=p.values[fields.get(`MAC${k}_1_DEST`).id];
    assert(schema.get(dest)?.mod && p.values[fields.get(`MAC${k}_1_AMT`).id]);
    targets.add(dest);
  }
  assert.equal(targets.size,4);
  assert.equal(p.values[350], fields.get("MOD1_SRC").enum.indexOf("MOD WHEEL"));
  assert(schema.get(p.values[351])?.mod && p.values[352]);
}
for (const [i, patch] of decoded.entries())
  assert.deepEqual(patch, i < count ? { ...normalizePatch(slots[i], schema), tags: [] } : null);

const manifest = { format:"prism-bank", version:1, metadata:{} };
const archive = zip([{name:"bank-B.prb", data:binary}, {name:"banks.json", data:utf8(JSON.stringify(manifest))}]);
const files = await unzip(archive);
assert.deepEqual(files.find(f => f.name === "bank-B.prb").data, binary);

mkdirSync(folder, {recursive:true});
writeFileSync(resolve(folder, "bank-B.prb"), binary);
writeFileSync(resolve(folder, "gravitone-bank-b.zip"), archive);
console.log(binary.length);
