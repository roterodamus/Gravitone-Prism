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
const folder=resolve("build/classic-fm");
// Name, ratio control, resting index, transient index increment, index decay,
// second carrier semitones, second level, feedback, amp sustain, release.
// P1=20/60/100 gives exact ratios 2/5/8. Offset ratios add beating.
const voices = [
["Thumbprint",20,13,56,19,0,42,8,66,8],
["Rubber Fret",7,24,32,31,-12,28,12,75,12],
["Night Courier",0,17,28,25,-12,52,4,91,9],
["Pop Rivet",60,5,62,12,12,19,6,48,7],
["Roundhouse",20,8,31,34,0,49,0,80,14],
["Wire Transfer",33,14,39,23,12,22,18,57,9],
["Cabinet Funk",20,29,44,16,-12,30,29,58,8],
["Low Rider",0,28,17,39,-12,38,10,87,15],
["Cork Heel",47,6,47,15,0,33,5,42,6],
["Fretless Rain",7,11,19,42,12,16,2,86,24],
["Slap Circuit",20,14,70,11,24,17,18,54,10],
["Square Deal",20,37,18,24,0,26,6,89,6],
["Velvet Sub",7,4,21,28,-12,58,0,94,15],
["Steel Wound",60,10,30,32,0,44,9,65,13],
["Jackhammer",33,27,52,17,-12,34,27,63,7],
["Paper Cone",7,31,23,21,12,26,24,47,10],
["Uptown Skip",20,17,36,26,19,13,5,52,6],
["Deep Current",0,12,40,44,-12,45,17,78,17],
["Chrome Pick",100,4,48,12,0,54,12,51,9],
["After Hours",20,9,29,37,12,12,7,72,19],
["Suitcase 85",20,3,22,36,12,18,0,16,32],
["Blue Tines",60,2,26,31,0,37,2,13,38],
["Dyno Velvet",20,7,39,25,24,15,7,22,30],
["Lobby Piano",7,4,17,45,0,44,0,9,41],
["Hard Felt",60,4,31,18,12,24,11,11,23],
["Pearl Chorus",20,5,19,49,0,49,1,29,46],
["Night Tuition",100,1,17,29,12,11,0,15,34],
["Bark Avenue",7,14,35,32,0,31,21,21,24],
["Reed Electric",20,19,18,31,12,23,14,43,29],
["Glass Hammer",73,3,38,20,19,16,4,7,42],
["Soft Pedals",20,2,12,47,-12,19,0,24,45],
["Chime Bar",87,4,32,44,24,19,3,5,55],
["Snap Clav",33,13,48,16,12,24,19,8,8],
["Wah Cabinet",20,23,41,23,0,26,23,36,12],
["Bamboo Keys",47,3,31,13,19,12,6,0,19],
["Kalimba Box",60,6,35,19,12,17,0,0,26],
["Vibe Motor",40,3,21,32,0,33,0,15,55],
["Temple Bronze",18,11,35,45,19,22,7,8,62],
["Ice Chapel",94,3,24,52,12,28,3,12,60],
["Music Casket",100,2,38,15,24,24,0,0,36],
["Gospel Bus",20,17,19,12,19,43,3,95,11],
["Drawbar Glow",7,12,16,15,12,55,7,100,14],
["Cathedral Air",20,8,8,40,-12,38,2,97,46],
["Chorus Reed",33,10,12,24,0,47,9,90,25],
["Silk Whistle",20,5,13,22,12,9,1,94,23],
["Breath Pipe",7,10,22,13,0,27,13,88,21],
["Fusion Wire",20,26,22,24,12,28,17,89,15],
["Lip Pressure",7,23,33,21,0,34,24,81,18],
["Tin Trumpet",33,15,21,32,12,20,18,86,15],
["Tenor Club",20,20,19,28,-12,17,25,79,22],
["Clarinet Line",20,31,12,24,0,22,1,98,14],
["Neon Flute",60,5,18,12,12,13,6,85,27],
["Laser Solo",0,34,40,18,-12,39,8,73,14],
["Bent Nickel",47,16,36,27,0,32,16,75,16],
["Fifth Avenue",20,13,27,23,7,29,9,91,23],
["Falling Star",100,5,41,33,12,17,4,50,37],
["Satin Bow",7,17,8,47,0,53,11,96,31],
["Octave Hero",20,22,34,24,-12,46,15,82,20],
["Voice Box",60,12,16,35,19,14,19,83,29],
["Jazz Slide",7,9,29,17,12,22,8,88,19],
["Arcade King",20,41,14,18,12,36,3,99,10],
["Sunset Horn",7,19,23,39,0,45,20,87,30],
["Crystal Air",73,4,29,26,24,13,1,61,41],
["Last Monorail",20,12,25,42,0,41,12,84,38]
];
for(const [i,[name,ratio,index,bite,fall,interval,layer,feedback,sustain,release]] of voices.entries()){
  const bass=i<20, lead=i>=44, organ=i>=40&&i<44, bell=i>=34&&i<40;
  const family=bass?"Bass":lead?"Lead":organ?"Organ":bell?"Mallet":"Keys";
  const vibrato=lead && ![46,52,55,58,60].includes(i);
  const wheel=vibrato?"OSC1_FINE":"OSC1_P2";
  const params={
    LEVEL:organ?18:[34,35,39].includes(i)?34:25,
    OSC1_MODEL:"FM 2OP",OSC1_P1:ratio,OSC1_P2:index,OSC1_P3:feedback,
    OSC2_LEVEL:layer,OSC2_COARSE:interval,OSC2_FINE:interval===0&&!bass?6:0,
    ATTACK:lead?[3,7,1,5,8,4,6,9,0,2,3,1,17,4,11,3,0,12,6,10][i-44]:i===42?19:0,
    DECAY:bass?fall+16:bell?fall+20:lead?48:Math.min(83,fall+32),
    SUSTAIN:sustain,RELEASE:release,AMP_VEL:bass?24:lead?19:43,
    ENV3_DECAY:fall,ENV3_SUSTAIN:0,ENV3_VEL:44,
    MOD1_SRC:"MOD WHEEL",MOD1_DEST:wheel,MOD1_AMT:vibrato?13:bass?31:22,
    MOD2_SRC:"ENV3",MOD2_DEST:"OSC1_P2",MOD2_AMT:bite,
    MOD3_SRC:"VELOCITY",MOD3_DEST:"OSC1_P2",MOD3_AMT:bass?12:lead?7:5,
    CUTOFF:bass?79:94,REVERB_MIX:bass?0:bell?24:organ?18:13,
  };
  if(bass||lead) Object.assign(params,{VOICE_MODE:"LEGATO",GLIDE_MS:lead?43+fall:bass&&[1,7,9,17].includes(i)?76:0});
  if(lead) Object.assign(params,{DELAY_MIX:12,DELAY_TIME:324,DELAY_FEEDBACK:24});
  if(vibrato) Object.assign(params,{MOD1_VIA:"LFO1",RATE:44,DEPTH:100,MOD4_SRC:"MOD WHEEL",MOD4_VIA:"LFO1",MOD4_DEST:"OSC2_FINE",MOD4_AMT:13});
  if(!bass&&!lead&&!bell) Object.assign(params,{CHORUS_MIX:interval===0?25:15,CHORUS_RATE:17});
  // Parallel operator pair for the tine, drawbar or attack layer.
  if((i>=20&&i<44)||[3,5,10,16,18,46,49,54,57].includes(i))
    Object.assign(params,{OSC2_MODEL:"FM 2OP",OSC2_P1:interval===0?60:20,OSC2_P2:organ?12:3,
      MOD5_SRC:"ENV3",MOD5_DEST:"OSC2_P2",MOD5_AMT:bell?38:21});
  if([9,17,32,33,46,48,53,61].includes(i))
    Object.assign(params,{OSC3_COARSE:12,FM_3_1:6,MOD6_SRC:"ENV3",MOD6_DEST:"FM_3_1",MOD6_AMT:15});
  const controls=["OSC1_P3","OSC2_LEVEL",bass?"SUB_LEVEL":"CHORUS_MIX",bass?"CUTOFF":"REVERB_MIX"];
  controls.forEach((key,k)=>{
    params[`MAC${k+1}_1_DEST`]=key;
    params[`MAC${k+1}_1_AMT`]=[27,31,35,bass?-38:29][k];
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
  patches.push({...patch,slot,family,wheel:vibrato?"Vibrato":"FM index",controls});
}
assert.equal(patches.length,64);
const old=readFileSync(resolve(folder,"before.prb"));
decodeBank(old,schema);
const first=Buffer.from(encodeBank([...patches,...Array(64).fill(null)],schema));
function splitAt64(buf){
  let offset=264;
  for(let i=0;i<64;i++) offset+=buf.readUInt16LE(8+i*2);
  return offset;
}
old.copy(first,136,136,264);
const binary=Buffer.concat([first,old.subarray(splitAt64(old))]);
assert(binary.length<=patchRoom);
assert.deepEqual(binary.subarray(splitAt64(binary)),old.subarray(splitAt64(old)));
const decoded=decodeBank(binary,schema);
for(const [i,p] of patches.entries()){
  assert.deepEqual(decoded[i],{...normalizePatch(p,schema),tags:[]});
  assert.equal(decoded[i].values[350],14);
}
const metadata = Object.fromEntries(patches.map(p => [p.slot, {tags:p.tags}]));
const manifest = { format:"prism-bank", version:1, metadata };
const archive = zip([{name:"bank-B.prb", data:binary}, {name:"banks.json", data:utf8(JSON.stringify(manifest))}]);
const files = await unzip(archive);
assert.deepEqual(files.find(f => f.name === "bank-B.prb").data, new Uint8Array(binary));

mkdirSync(folder, {recursive:true});
writeFileSync(resolve(folder, "bank-B.prb"), binary);
writeFileSync(resolve(folder, "gravitone-bank-b.zip"), archive);
writeFileSync(resolve(folder, "patches.json"), JSON.stringify(patches, null, 2) + "\n");
writeFileSync(resolve(folder,"GUIDE.md"),["# Classic FM","Panel numbers shown. The ZIP restores all of Bank B including the preserved second half.","","| Panel | Name | Family | Wheel | K1 | K2 | K3 | K4 |","|---|---|---|---|---|---|---|---|",...patches.map((p,i)=>"| B"+String(i).padStart(3,"0")+" | "+[p.name,p.family,p.wheel,...p.controls].join(" | ")+" |"),""].join("\n"));
