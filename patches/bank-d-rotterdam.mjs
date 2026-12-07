// SPDX-License-Identifier: GPL-3.0-only
import assert from "node:assert/strict";
import {mkdirSync, readFileSync, writeFileSync} from "node:fs";
import {decodeBank, encodeBank, normalizePatch, patchRoom} from "../web/patch-format.js";

const models = ["SINE", "TRI", "SAW", "PULSE", "SAW BLEND", "FORMANT", "STRING", "FM 2OP"];
const families = {
  Bass: [
    ["High Creek", "Hoogvliet", "Round sub bass", [0, -12], [1, 0, 20], [48, 5], [0, 31, 82, 12]],
    ["Oil Harbor", "Petroleumhaven", "Driven octave saw bass", [2, 0], [0, -12, 40], [43, 26, 34, 28], [0, 28, 63, 10]],
    ["East Flank", "Oosterflank", "Hollow pulse bass", [3, 0, 31], [1, -12, 25], [61, 14, 12], [0, 24, 77, 9]],
    ["Yard Point", "Heijplaat", "Rubbery resonant bass", [2, 0], null, [41, 52, 48, 24], [0, 26, 49, 8], {VOICE_MODE:"MONO LAST", FENV_DECAY:25}],
    ["River Mouth", "Schiemond", "Soft detuned analog bass", [4, -12, 27, 24], [1, 0, 31], [35, 18, 19], [2, 32, 70, 18]],
    ["Coal Harbor", "Kolenhaven", "Percussive FM bass", [7, -12, 34, 29], [0, -12, 30], [73, 4], [0, 26, 43, 12]],
    ["West Dike", "Westzeedijk", "Short square bass", [3, -12, 50], null, [58, 12, 21], [0, 18, 35, 8]],
    ["South Point", "Kop van Zuid", "Gliding sine and saw bass", [0, -12], [2, 0, 27], [42, 17], [1, 25, 82, 14], {VOICE_MODE:"LEGATO", GLIDE_MS:85, GLIDE_MODE:"LEGATO"}],
  ],
  Lead: [
    ["Spire", "Euromast", "Bright octave saw lead", [2, 0], [2, 12, 27, 5], [78, 20, 15], [2, 39, 78, 19], {DELAY_MIX:13}],
    ["Swan Bridge", "Erasmusbrug", "Narrow pulse solo lead", [3, 0, 24], [3, 0, 31, -8, 48], [76, 11], [1, 44, 75, 23], {DELAY_MIX:18}],
    ["White House", "Witte Huis", "Soft triangle portamento lead", [1, 0], [0, 12, 20], [77, 10], [4, 36, 90, 21], {VOICE_MODE:"LEGATO", GLIDE_MS:65, GLIDE_MODE:"LEGATO"}],
    ["Red Bridge", "Willemsbrug", "Cutting resonant saw lead", [2, 0], [3, 0, 35, 7, 37], [55, 42, 23, 18], [0, 30, 66, 14]],
    ["Crown Pier", "Wilhelminapier", "Octave blend lead with vibrato", [4, 0, 45, 37], [1, 12, 27], [68, 15], [5, 35, 87, 22], {MOD1_SRC:"LFO1", MOD1_DEST:"OSC1_FINE", MOD1_AMT:8, RATE:46, DEPTH:100}],
    ["East Gate", "Oostplein", "Bright glassy FM lead", [7, 0, 35, 33], [1, 0, 24], [83, 10], [0, 41, 58, 20], {DELAY_MIX:15}],
    ["Market Hall", "Markthal", "Vowel solo lead", [5, 0, 41, 58], [2, 0, 22, -4], [72, 17], [4, 35, 80, 19]],
    ["Sky Garden", "Luchtsingel", "Singing sine octave lead", [0, 0], [1, 12, 34], [86, 5], [8, 30, 89, 29], {DELAY_MIX:21, DELAY_TIME:370}],
  ],
  Keys: [
    ["North Island", "Noordereiland", "Soft tine electric piano", [7, 0, 22, 38], [0, -12, 17], [81, 5, 15], [0, 41, 23, 27], {CHORUS_MIX:14}],
    ["Museum Park", "Museumpark", "Warm reed electric piano", [1, 0], [3, 0, 32, 3, 22], [63, 20, 25], [0, 42, 28, 24], {FENV_DECAY:28}],
    ["Park Lane", "Parklaan", "Chorused soft poly keys", [1, 0], [2, 0, 26, -7], [58, 12, 25], [2, 39, 44, 22], {CHORUS_MIX:24}],
    ["Library Steps", "Centrale Bibliotheek", "Bright digital electric piano", [7, 0, 34, 47], [0, 12, 24], [88, 8, 9], [0, 48, 20, 32]],
    ["Bottle Dock", "Flessenhaven", "Glass electric piano", [0, 0], [1, 19, 28], [83, 13], [1, 36, 34, 31], {FM_2_1:16, REVERB_MIX:13}],
    ["Cool Harbor", "Coolhaven", "Muted electric grand", [4, 0, 27, 22], [1, 12, 31], [48, 15, 31], [0, 39, 23, 26], {F1_KEY:34}],
    ["Maple Court", "Esdoornlaan", "Short clavinet", [3, 0, 29], [2, 0, 24, 2], [62, 33, 25, 12], [0, 27, 26, 9]],
    ["Tea Pavilion", "Theetuin De Smidse", "Soft woody keys", [1, 0], [7, 0, 24, -2], [55, 9], [1, 46, 31, 25]],
  ],
  Organ: [
    ["Old Church", "Oude Kerk Charlois", "Flute pipe organ", [0, 0], [1, 12, 37], [88, 3], [4, 25, 96, 13]],
    ["Great Church", "Grote of Sint-Laurenskerk", "Octave pipe organ", [1, 0], [3, 12, 26, 0, 33], [72, 6], [4, 28, 98, 21], {OSC3_MODEL:"SINE", OSC3_COARSE:-12, OSC3_LEVEL:24, REVERB_MIX:15}],
    ["Old North", "Oude Noorden", "Bright drawbar organ", [0, 0], [0, 19, 32], [93, 5], [0, 21, 100, 8], {OSC3_MODEL:"SINE", OSC3_COARSE:12, OSC3_LEVEL:39}],
    ["City Triangle", "Stadsdriehoek", "Thin transistor combo organ", [3, 0, 38], [3, 12, 34, 2, 47], [72, 19], [0, 26, 98, 10]],
    ["Prince Mill", "Prinsemolenpark", "Soft rotor organ", [1, 0], [0, 7, 29], [65, 9], [4, 28, 100, 14], {CHORUS_MIX:28}],
    ["Seven Fields", "Zevenkamp", "Octave divider organ", [3, 0, 50], [1, -12, 46], [67, 13], [0, 25, 100, 8]],
    ["Mill Head", "Molen De Distilleerketel", "Reedy chapel organ", [5, 0, 24, 39], [0, 12, 37], [59, 9], [3, 30, 91, 23], {REVERB_MIX:17}],
    ["Silent Dock", "St. Jobshaven", "Muted jazz organ", [0, 0], [1, 7, 22], [52, 4], [0, 25, 95, 10], {OSC3_MODEL:"SINE", OSC3_COARSE:-12, OSC3_LEVEL:26}],
  ],
  Brass: [
    ["Wheat Ward", "Tarwewijk", "Classic synth brass", [2, 0], [2, 0, 37, -8], [38, 17, 47], [8, 38, 80, 17], {FENV_ATTACK:10, FENV_DECAY:40}],
    ["Copper Pier", "Kop van de Wilhelminapier", "Bright layered brass", [4, 0, 50, 37], [2, 12, 26], [46, 13, 37, 10], [6, 43, 81, 16], {FENV_ATTACK:9}],
    ["Reed Quarter", "Liskwartier", "Clarinet-like pulse reed", [3, 0, 50], [0, 0, 27], [55, 26], [6, 34, 88, 17], {F1_KEY:25}],
    ["Cat Reach", "Katendrecht", "Nasal double reed", [5, 0, 52, 66], [3, 0, 25, 4, 23], [61, 22, 20], [9, 37, 76, 18]],
    ["West Point", "Westpunt", "Muted horn", [1, 0], [2, 0, 39, -3], [32, 27, 40], [13, 38, 74, 20], {FENV_ATTACK:13}],
    ["Flower Court", "Bloemhof", "Soft flute", [0, 0], [1, 12, 24], [77, 7], [12, 39, 90, 22], {REVERB_MIX:11}],
    ["Lion Lane", "Leeuwenstraat", "Bright synth sax", [5, 0, 38, 44], [2, 0, 32, 3], [60, 27, 19], [5, 40, 85, 16]],
    ["Old Harbor", "Oude Haven", "Low brass ensemble", [2, 0], [4, -12, 34, 6], [39, 14, 37], [15, 47, 82, 25]],
  ],
  Strings: [
    ["Roof Park", "Dakpark", "Chorused string machine", [2, 0], [2, 0, 41, 9], [58, 10], [17, 45, 88, 37], {CHORUS_MIX:24}],
    ["Forest Lake", "Kralingse Plas", "Warm high strings", [4, 0, 38, 44], [1, 12, 30, -5], [62, 14], [23, 50, 91, 41], {REVERB_MIX:14}],
    ["River Island", "Eiland van Brienenoord", "Low cello ensemble", [2, 0], [1, -12, 34, 4], [39, 21, 16], [20, 46, 89, 35]],
    ["Blue Link", "Blauwe Verbinding", "Bright disco strings", [2, 0], [3, 12, 30, 6, 38], [67, 8], [10, 40, 91, 27], {CHORUS_MIX:18}],
    ["Water Garden", "Waterpark", "Slow detuned violins", [4, 0, 48, 27], [2, 0, 37, -9], [52, 11, 12], [32, 56, 87, 46]],
    ["North Mills", "Noordmolenswerf", "Soft bowed synth strings", [3, 0, 31], [1, 12, 25, 5], [53, 14], [27, 55, 83, 34], {CHORUS_MIX:12}],
    ["Queen Green", "Koninginnepark", "Dark octave string section", [4, 0, 29, 39], [2, -12, 23, -5], [43, 9], [21, 48, 96, 38], {REVERB_MIX:18}],
    ["Elm Lane", "Iepenlaan", "Fast pizzicato ensemble", [2, 0], [1, 12, 27], [66, 14, 28, 17], [0, 39, 23, 24], {FENV_DECAY:20}],
  ],
  Pad: [
    ["Low Lands", "Het Lage Land", "Dark analog pad", [4, 0, 29, 32], [1, -12, 31, -6], [38, 12, 14], [42, 48, 88, 55], {CHORUS_MIX:19}],
    ["Rose Keep", "Rozenburg", "Warm rising saw pad", [2, 0], [2, 0, 44, -11], [43, 15, 29], [45, 60, 83, 58], {FENV_ATTACK:43, REVERB_MIX:16}],
    ["Quiet Garden", "Trompenburg Tuinen", "Soft choir pad", [5, 0, 26, 52], [1, 0, 37, 6], [51, 11], [34, 48, 87, 53], {REVERB_MIX:19}],
    ["Between Dikes", "Tussendijken", "Wide pulse pad", [3, 0, 30], [3, 0, 36, 10, 62], [44, 15], [31, 52, 84, 45], {MOD1_SRC:"LFO1", MOD1_DEST:"OSC1_WIDTH", MOD1_AMT:24, RATE:18, DEPTH:100}],
    ["Dune Hook", "Hoek van Holland", "Airy glass pad", [7, 0, 23, 36], [0, 12, 24, -5], [64, 8], [38, 52, 84, 57], {REVERB_MIX:21}],
    ["Salt Flats", "Zoutziedersstraat", "Slow filter sweep pad", [2, 0], [1, -12, 32], [45, 28, 25, 16], [28, 49, 81, 48], {MOD1_SRC:"LFO1", MOD1_DEST:"CUTOFF", MOD1_AMT:24, RATE:12, DEPTH:100}],
    ["Park Island", "Park Zestienhoven", "Octave shimmer pad", [1, 0], [4, 12, 27, -7], [63, 12], [35, 44, 91, 51], {CHORUS_MIX:17}],
    ["Star Woods", "Sterrebos", "Soft fifths drone pad", [0, 0], [1, 7, 31, 5], [74, 7], [50, 44, 94, 63], {REVERB_MIX:22}],
  ],
  Poly: [
    ["Cube Court", "Kubuswoningen", "Classic analog poly saw", [2, 0], [2, 0, 34, 7], [56, 23, 28], [3, 38, 70, 21]],
    ["Happy Village", "Blijdorp", "Bright pulse chord synth", [3, 0, 37], [1, 12, 29], [64, 16, 20], [0, 32, 64, 17]],
    ["West Wharf", "Westerkade", "Thick octave poly", [4, 0, 47, 37], [2, -12, 25, -5], [52, 19, 33, 14], [3, 42, 67, 22]],
    ["South Square", "Zuidplein", "Fast house chord stab", [2, 0], [3, 0, 37, 8, 41], [54, 35, 40, 16], [0, 34, 42, 17], {FENV_DECAY:23, DELAY_MIX:11}],
    ["Central Hall", "Rotterdam Centraal", "Bright digital poly", [7, 0, 31, 43], [2, 0, 26, 3], [73, 21, 11], [2, 38, 74, 22]],
    ["Fish Market", "Vismarkt", "Sync-like resonant poly", [3, 0, 24], [0, 12, 31], [49, 36, 27], [1, 31, 64, 18], {FM_2_1:22}],
    ["Lime Tree", "Lindelaan", "Soft triangle chord synth", [1, 0], [3, 0, 24, -7, 29], [47, 17, 20], [5, 38, 63, 25], {CHORUS_MIX:17}],
    ["Wide Walk", "Brede Hilledijk", "Bright fifths stab", [2, 0], [2, 7, 28, 4], [61, 17, 27], [0, 28, 43, 19]],
  ],
  Pluck: [
    ["Harbor Rope", "Touwbaan", "Muted string pluck", [6, 0, 63, 39], [1, 0, 53], [84, 9, 0, 21], [0, 37, 29, 19]],
    ["Swing Bridge", "Koningshavenbrug", "Bright synthetic guitar", [6, 0, 69, 37], [1, 12, 39], [84, 12, 0, 17], [0, 39, 36, 24]],
    ["Pearl Street", "Parelstraat", "Triangle and octave pluck", [1, 0], [0, 12, 34], [76, 8, 16], [0, 27, 17, 18]],
    ["Quay Line", "Boompjes", "Resonant saw pluck", [2, 0], null, [49, 39, 47, 21], [0, 36, 25, 16], {FENV_DECAY:21, DELAY_MIX:16}],
    ["Lock Gate", "Parksluizen", "Tight digital pluck", [7, 0, 29, 39], [0, -12, 25], [70, 10], [0, 28, 13, 17]],
    ["Willow Court", "Wilgenplas", "Soft nylon-like pluck", [6, 0, 31, 73], [0, 0, 37], [70, 8, 0, 13], [0, 45, 24, 26], {REVERB_MIX:10}],
    ["Iron Quay", "IJzerstraat", "Bright harpsichord pluck", [3, 0, 21], [2, 12, 25], [73, 14, 22], [0, 34, 25, 11], {FENV_DECAY:19}],
    ["Dock Lantern", "Leuvehaven", "Echoing soft pluck", [1, 0], [3, 0, 27, -8, 30], [56, 27, 38, 15], [0, 33, 20, 20], {DELAY_MIX:24, DELAY_TIME:315, DELAY_FEEDBACK:41}],
  ],
  Bells: [
    ["Belfry", "Laurenstoren", "FM tubular bell", [7, 0, 44, 55], [0, -12, 22], [88, 5], [0, 52, 10, 46], {REVERB_MIX:19}],
    ["Glass Tower", "Delftse Poort", "Glass chime with high partials", [0, 0], [0, 19, 26], [91, 5], [0, 43, 16, 41], {FM_2_1:31, OSC3_MODEL:"SINE", OSC3_LEVEL:17, OSC3_COARSE:24}],
    ["Wood Wharf", "Houtlaan", "Soft marimba", [1, 0], [0, 12, 25], [67, 9, 17, 15], [0, 34, 13, 19]],
    ["Bell Court", "Klokkensteeg", "Bright FM glockenspiel", [7, 0, 58, 42], [1, 12, 22], [86, 10], [0, 36, 8, 33]],
    ["Sea Museum", "Maritiem Museum", "Soft vibraphone", [0, 0], [7, 0, 34, 2], [67, 7], [1, 48, 23, 39], {CHORUS_MIX:20}],
    ["Tin Yard", "Tinbergenlaan", "Metallic mallet", [7, 0, 64, 57], [1, 7, 17], [79, 14, 14, 16], [0, 38, 15, 24]],
    ["Gull Island", "Meeuwenplaat", "High sine chimes", [0, 0], [1, 19, 33], [81, 4], [0, 53, 22, 49], {DELAY_MIX:19, DELAY_TIME:365}],
    ["Round Lake", "Bergse Voorplas", "Low rounded bell", [1, 0], [7, -12, 35, -2], [55, 8], [1, 51, 19, 44], {REVERB_MIX:15}],
  ],
  Arp: [
    ["Ring Road", "Ring Rotterdam", "Upward analog eighth-note arp", [2, 0], [1, -12, 28], [44, 31, 40], [0, 28, 50, 14], {ARP_TYPE:"UP", ARP_DIV:"1/2 BEAT", ARP_OCT:2}],
    ["Water Taxi", "Watertaxi Leuvehaven", "Descending pulse sixteenth arp", [3, 0, 31], null, [63, 23, 26], [0, 26, 39, 11], {ARP_TYPE:"DOWN", ARP_GATE:43, DELAY_MIX:14}],
    ["East Rail", "Station Rotterdam Alexander", "Ping-pong two-octave arp", [4, 0, 34, 42], [0, 12, 21], [53, 18, 22], [0, 31, 49, 19], {ARP_TYPE:"UP DOWN", ARP_OCT:2}],
    ["Tunnel Light", "Maastunnel", "Swinging low sequence", [2, -12], [3, 0, 30, 2, 26], [49, 36, 43, 16], [0, 23, 33, 11], {ARP_SWING:35, ARP_GATE:46}],
    ["Ferry Steps", "Veerhaven", "Triplet triangle arp", [1, 0], [0, 12, 29], [71, 8], [0, 29, 30, 22], {ARP_DIV:"TRIPLET", ARP_OCT:2, DELAY_MIX:19}],
    ["Freeport", "Vrij Entrepot", "Random glass arp", [7, 0, 34, 51], null, [75, 10], [0, 27, 30, 20], {ARP_TYPE:"RANDOM", ARP_OCT:2, ARP_GATE:38, REVERB_MIX:12}],
    ["Harbor Line", "Havenspoorlijn", "Syncopated chord pulses", [3, 0, 45], [2, 0, 31, -5], [51, 25, 27], [0, 26, 52, 12], {ARP_TYPE:"CHORD", ARP_LENGTH:4, ARP_STEP2:"REST", ARP_STEP3:"ACCENT"}],
    ["Night Ferry", "Veer Maassluis–Rozenburg", "Slow played-order arp", [1, 0], [4, 0, 25, -7], [47, 12], [6, 31, 65, 26], {ARP_TYPE:"PLAYED", ARP_DIV:"1 BEAT", ARP_GATE:78, DELAY_MIX:18}],
  ],
  "Percussion and FX": [
    ["Mud Dock", "Sluisjesdijk", "Pitch-drop synth kick", [0, -12], null, [77, 6], [0, 24, 0, 10], {MOD1_SRC:"AMP", MOD1_DEST:"OSC1_COARSE", MOD1_AMT:37}],
    ["Steel Span", "Van Brienenoordbrug", "Metal FM strike", [7, 0, 73, 67], [3, 7, 24, 3, 23], [78, 12], [0, 23, 7, 19]],
    ["Echo Tunnel", "Maastunnel fietstunnel", "Dub synth hit", [3, 0, 23], [0, -12, 31], [51, 30, 47, 16], [0, 30, 12, 13], {DELAY_MIX:26, DELAY_TIME:405, DELAY_FEEDBACK:51}],
    ["Signal Mast", "Seinpostduin", "Ringy electronic tom", [1, -12], [0, 0, 27], [68, 13, 0, 15], [0, 25, 9, 17], {FM_2_1:25, MOD1_SRC:"AMP", MOD1_DEST:"OSC1_COARSE", MOD1_AMT:21}],
    ["Sand Engine", "Maasvlakte 2", "Slow resonant sweep", [2, 0], [3, -12, 29, 4, 22], [43, 45, 47, 18], [39, 54, 60, 35], {FENV_ATTACK:41, FENV_DECAY:54}],
    ["Harbor Horn", "Havenhoofd Hoek van Holland", "Low detuned signal swell", [5, -12, 40, 52], [2, -12, 35, -9], [54, 19, 28, 17], [25, 42, 91, 39], {REVERB_MIX:18}],
    ["Crane Yard", "RDM-werf", "Clanging synthetic percussion", [7, 0, 66, 74], [0, 19, 23], [74, 24, 22], [0, 30, 5, 27], {FM_2_1:26}],
    ["Beacon Hill", "Vuurbaakduin", "Repeating high signal ping", [0, 0], [1, 12, 36], [81, 13, 0, 16], [0, 29, 17, 29], {DELAY_MIX:32, DELAY_TIME:265, DELAY_FEEDBACK:54}],
  ],
};

const fields = new Map(JSON.parse(readFileSync("web/params.json")).parameters.map(p => [p.key, p]));
const schema = new Map([...fields.values()].map(p => [p.id, p]));
const snapshot = process.argv[2] ?? "build/pulse-width/bank-D.saved";
const bank = decodeBank(readFileSync(snapshot), schema);
assert(bank.slice(0, 96).every(patch => patch === null), "Target range contains existing patches");
const retained = bank.slice(96);
const titles = new Set(bank.filter(Boolean).map(p => p.name.toLowerCase()));
const manifest = [];
const catalog = [
  "# Bank D · Rotterdam presets",
  "",
  "Draft for approval. D000–D095 contain the new presets. D096–D127 are carried over from the saved Bank D snapshot.",
];
function oscillator(params, number, recipe) {
  const [model, coarse, a, b, e] = recipe;
  const prefix = `OSC${number}_`;
  params[prefix + "MODEL"] = models[model];
  params[prefix + "COARSE"] = coarse;
  params[prefix + "LEVEL"] = number === 1 ? 76 : a;
  if (number === 2) {
    if (b !== undefined) params[prefix + "FINE"] = b;
    if (e !== undefined) params[prefix + "WIDTH"] = e;
  } else if (model === 3) {
    params[prefix + "WIDTH"] = a;
  } else if (a !== undefined) {
    params[prefix + "P1"] = a;
    params[prefix + "P2"] = b;
  }
}

for (const [family, entries] of Object.entries(families)) {
  catalog.push("", `## ${family}`, "", "| Slot | Patch name | Rotterdam place | Sound |", "| --- | --- | --- | --- |");
  for (const [name, place, sound, first, second, filter, amp, extras] of entries) {
    const index = manifest.length;
    const slot = `D${String(index).padStart(3, "0")}`;
    assert(/^[ -~]{1,16}$/.test(name) && !titles.has(name.toLowerCase()), name);
    titles.add(name.toLowerCase());
    const [CUTOFF, RESONANCE, F1_ENV = 0, DRIVE = 0] = filter;
    const [ATTACK, DECAY, SUSTAIN, RELEASE] = amp;
    const params = {
      POLY: 6, ATTACK, DECAY, SUSTAIN, RELEASE, CUTOFF, RESONANCE, F1_ENV, DRIVE,
      ...(family === "Arp" ? {ARP_ON: "ON"} : {}), ...extras,
    };
    oscillator(params, 1, first);
    if (second) oscillator(params, 2, second);
    const values = {};
    for (const [key, raw] of Object.entries(params)) {
      const field = fields.get(key);
      assert(field, key);
      const value = typeof raw !== "string" ? raw : key.endsWith("_DEST")
        ? fields.get(raw)?.id : field.enum.indexOf(raw);
      assert(Number.isInteger(value) && value >= field.min && value <= field.max, `${name} / ${key}: ${raw}`);
      if (key.endsWith("_DEST")) assert(fields.get(raw).mod, `${name}: ${raw} is not modulatable`);
      values[field.id] = value;
    }
    bank[index] = normalizePatch({name, values}, schema);
    manifest.push({slot, name, place, family, sound});
    catalog.push(`| ${slot} | ${name} | ${place} | ${sound} |`);
  }
}
assert.equal(manifest.length, 96);
assert.deepEqual(bank.slice(96), retained);
const encoded = encodeBank(bank, schema);
assert(encoded.length <= patchRoom);
assert.deepEqual(decodeBank(encoded, schema), bank);
catalog.push("", "Place references include the [City of Rotterdam neighbourhoods](https://www.rotterdam.nl/wijkregisseurs), [Rotterdam City Archives street names](https://stadsarchief.rotterdam.nl/straatnamen), [Rotterdam parks](https://www.rotterdam.nl/parken), and the [Port of Rotterdam](https://www.portofrotterdam.com/nl/binnenvaart/ligplaatsen/faciliteiten). English preset names are adaptations.");
mkdirSync("build/rotterdam", {recursive: true});
writeFileSync("build/rotterdam/bank-D-preview.prb", encoded);
writeFileSync("build/rotterdam/patches.json", JSON.stringify(manifest, null, 2) + "\n");
writeFileSync("build/rotterdam/ROTTERDAM-PATCHES.md", catalog.join("\n") + "\n");
console.log(`Validated ${manifest.length} new presets, ${retained.filter(Boolean).length} retained, ${encoded.length} bytes`);
