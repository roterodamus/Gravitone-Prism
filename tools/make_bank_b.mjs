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
const folder = resolve("build/bank-b");
// Model numbers follow OSC1_MODEL. Rows group related sounds.
const sets = [
 ["Bass","023418cd","Bilge Pump|Knee Deep|Rubber Sole|Night Ferry|Black Tar|Round Trip|Oil Slick|Underpass"],
 ["Bass","7e52ba93","Rivet Gun|Ratchet|Gargoyle|Acid Raincoat|Loam|Bit Crusher|Basement Organ|Pulse Jet"],
 ["Lead","235741bc","Beacon Hill|Needlepoint|Call Me|Flux Pen|Red Kite|Sugar Glass|Bent Wire|Heat Stroke"],
 ["Lead","da980ef6","Hot Diode|Arcade Ace|Pipe Crown|Sun Flare|Whistler|Split Tongue|Fire Trail|Silver Bow"],
 ["Poly","42319234","Broad Shoulders|Valve Section|Velvet Rope|Soft Pedal|Cathedral Steps|Parade Float|Clavinet Club|String Lights"],
 ["Poly","6fb854ce","Rosin Cloud|Choir Loft|Blue Linen|Reed Garden|Brass Mouth|Orchid Hall|Tilted Keys|Big Top"],
 ["Keys","071986bc","Porcelain|Tine Machine|Felt Tip|Sunday School|Amber Clav|Wire Harp|Ivory Dust|Electric Cork"],
 ["Pluck","637ad5e2","Koto Pond|Woodpecker|Ice Pick|Pixel Rain|Copper Thumb|Hollow Fruit|Skipjack|Baroque Pop"],
 ["Pad","4f159b63","Slow Harbour|Snow Globe|Blue Hour|Choir Mist|Halo Rings|Silk Road|Frost Line|Night Bloom"],
 ["Pad","87c2fd41","Lithograph|Moon Pool|Light Leak|Cathedral Fog|Sea Spray|Solar Wind|Long Exposure|Pale Dawn"],
 ["Pad","5e96","Breathing Room|Parallax|Cloud Chapel|Endless Bow"],
 ["Digital","070d","Tin Ceiling|Quartz Tower|Nickel Rain|Broken Compass"],
 ["Digital","7d8ca0b7","Cobalt Alloy|Short Circuit|Chrome Birds|False Mirror|Eight Bit Sun|Bell Foundry|Steel Petals|Binary Star"],
 ["Arp","32a7e6bc","Lockstep|Running Lights|Coin Return|Rush Hour|Crosswalk|Harp Relay|Jump Cut|Spiral Stairs"],
 ["Arp","459d18f2","Roller Disco|Word Processor|Clock Choir|Night Shift|Paper Chase|Pinwheel|Meteor Shower|Last Train"],
 ["Percussion","0176a3d8","Floor Drop|Clay Pot|Anvil Tap|Bamboo Stick|Toy Soldier|Dust Snare|Metal Lid|Sand Shaker"],
 ["FX","f5da6c7e","Deep Radar|Lost Language|Power Failure|Data Leak|Loose Cable|Warp Tunnel|Satellite Echo|Ghost Traffic"]
];
for (const [family, models, names] of sets) {
  for (const [j,name] of names.split("|").entries()) {
    const n = patches.length, m = parseInt(models[j],16), v = (n*13+j*4)%23;
    const bass=n<16, lead=n>=16&&n<32, pad=family==="Pad", arp=family==="Arp";
    const hit=family==="Percussion", fx=family==="FX", metal=family==="Digital";
    const short=hit||arp||family==="Pluck", slow=pad||fx;
    const params = {
      OSC1_MODEL:m, OSC1_P1:18+v*3, OSC1_P2:74-v*2, OSC1_WIDTH:20+v,
      OSC2_MODEL:metal?0:[1,2,0,3,5,1,0,4][j], OSC2_LEVEL:hit?0:18+v,
      OSC2_COARSE:metal?[12,19,24,7,16,22,12,24][j]:bass?-12:[0,0,12,7,-12,0,19,12][j],
      OSC2_FINE:j%2?7:-5, AMP_VEL:18+v,
      ATTACK:slow?22+v:short||bass?0:j, DECAY:hit?15+v:32+v,
      SUSTAIN:short?0:family==="Keys"?16:metal?28:65+v, RELEASE:slow?48+v:hit?11:12+v,
      CUTOFF:bass?39+v:55+v, RESONANCE:8+v, F1_MODEL:[0,2,3,4,0,1,3,4][(j+Math.floor(n/8))%8],
      F1_ENV:slow?18:32, FENV_DECAY:23+v,FENV_SUSTAIN:0,
      REVERB_MIX:bass?0:slow?28:10+j, DRIVE:bass?15+v:5,
    };
    if (bass||lead) Object.assign(params,{VOICE_MODE:j%2?"LEGATO":"MONO LAST",GLIDE_MS:15+v*4});
    if (bass) Object.assign(params,{SUB_LEVEL:32,RESONANCE:j===3?55:20+v});
    if (lead&&j%3===0) Object.assign(params,{UNISON:2,DETUNE:18+v,SPREAD:55});
    if (lead||arp||fx) Object.assign(params,{DELAY_MIX:13+j,DELAY_TIME:165+v*9});
    if (pad||family==="Poly") Object.assign(params,{CHORUS_MIX:22+v,OSC1_DRIFT:9+j,ATTACK:pad?30+v:4+j*2});
    if (slow) Object.assign(params,{MOD2_SRC:"LFO1",MOD2_DEST:fx?"OSC1_COARSE":"CUTOFF",MOD2_AMT:fx?8+j:14,DEPTH:65,RATE:fx?24+v:6+j,SHAPE:fx?j:j%2,PHASER_MIX:12+j});
    if (metal) Object.assign(params,{FM_2_1:9+v,MOD2_SRC:"ENV3",MOD2_DEST:"FM_2_1",MOD2_AMT:21,ENV3_DECAY:24+j*3,ENV3_SUSTAIN:0});
    if (arp) Object.assign(params,{ARP_ON:1,ARP_TYPE:j%7,ARP_OCT:1+j%3,ARP_DIV:[3,2,4,3,1,3,3,5][j],ARP_GATE:30+v*2,ARP_LENGTH:n<104?8:5+j,ARP_STEP1:2,ARP_STEP3:j%2,ARP_STEP5:j%3,ARP_SWING:v});
    if (hit) Object.assign(params,{NOISE_LEVEL:j<4?4:20+j*6,MOD2_SRC:"ENV3",MOD2_DEST:"OSC1_COARSE",MOD2_AMT:65-j*7,ENV3_DECAY:9+j,ENV3_SUSTAIN:0,OSC1_COARSE:j<2?-12:7});
    const wheel=hit&&j%4===1?"NOISE_LEVEL":metal?"FM_2_1":lead&&j%2?"OSC1_FINE":["CUTOFF","OSC2_LEVEL","DIST_MIX","RESONANCE"][n%4];
    const vibrato=wheel==="OSC1_FINE";
    if(wheel==="DIST_MIX") Object.assign(params,{DIST_TYPE:j===2?"SOFT":"HARD",DIST_MIX:0,DIST_INTENSITY:65});
    if(hit) params.LEVEL=55;
    if([19,31,40,47,79,83,90].includes(n)) params.LEVEL=40;
    if(n===112) params.CUTOFF=26;
    Object.assign(params,{MOD1_SRC:"MOD WHEEL",MOD1_DEST:wheel,MOD1_AMT:vibrato?14:wheel==="RESONANCE"?28:40});
    if(vibrato) Object.assign(params,{MOD1_VIA:"LFO1",RATE:44,DEPTH:100});
    const controls=[wheel==="CUTOFF"?"RESONANCE":"CUTOFF",hit?"NOISE_LEVEL":"SUB_LEVEL",slow?"PHASER_MIX":"CHORUS_MIX",bass?"DELAY_MIX":"REVERB_MIX"];
    controls.forEach((key,i)=>{
      params[`MAC${i+1}_1_DEST`]=key;
      params[`MAC${i+1}_1_AMT`]=[26,35,38,28][i];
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
    const patch = normalizePatch({ name, values, tags: [family] }, schema);
    const slot = "B" + String(patches.length + 1).padStart(3, "0");
    patches.push({...patch,slot,family,cue:fields.get("OSC1_MODEL").enum[m],wheel:vibrato?"Vibrato":wheel,controls});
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
for (const p of decoded) {
  assert.equal(p.values[350], fields.get("MOD1_SRC").enum.indexOf("MOD WHEEL"));
  assert(schema.get(p.values[351])?.mod && p.values[352]);
}
for (const [i, patch] of decoded.entries())
  assert.deepEqual(patch, i < count ? { ...normalizePatch(slots[i], schema), tags: [] } : null);

const metadata = Object.fromEntries(patches.map(p => [p.slot, {tags:p.tags}]));
const manifest = { format:"prism-bank", version:1, metadata };
const archive = zip([{name:"bank-B.prb", data:binary}, {name:"banks.json", data:utf8(JSON.stringify(manifest))}]);
const files = await unzip(archive);
assert.deepEqual(files.find(f => f.name === "bank-B.prb").data, binary);

mkdirSync(folder, {recursive:true});
writeFileSync(resolve(folder, "bank-B.prb"), binary);
writeFileSync(resolve(folder, "gravitone-bank-b.zip"), archive);
writeFileSync(resolve(folder, "patches.json"), JSON.stringify(patches, null, 2) + "\n");
writeFileSync(resolve(folder,"PATCH-GUIDE.md"),["# Bank B","Panel 000–127 corresponds to manager 001–128. Hold chords for Arp and Pad sounds. Start with low notes for bass and percussion.","","| Panel | Manager | Name | Family | Voice | Wheel | K1 | K2 | K3 | K4 |","|---|---|---|---|---|---|---|---|---|---|",...patches.map((p,i)=>"| "+[String(i).padStart(3,"0"),p.slot,p.name,p.family,p.cue,p.wheel,...p.controls].join(" | ")+" |"),""].join("\n"));
console.log(binary.length);
