// SPDX-License-Identifier: GPL-3.0-only
import assert from "node:assert/strict";
import { readFileSync, readdirSync } from "node:fs";
import { runInNewContext, Script } from "node:vm";
import { decodeBank } from "../web/patch-format.js";
import { logicalImage } from "../third_party/fm1-base/web/fm1pkg.js";

const path = name => new URL(`../${name}`, import.meta.url);
const read = name => readFileSync(path(name), "utf8");
const html = read("build/site/install/index.html");
const footer = /<footer\b[^>]*>([\s\S]*?)<\/footer>/.exec(html)[1];
assert(footer.includes("Black hole image by Jean-Pierre Luminet"));
assert(read("build/site/CREDITS.md").includes("Jean-Pierre Luminet"));
for (const contributor of ["Charles Vestal", "Leo Kuroshita", "Chris Farrell", "Henri David", "Kerem Kilic"]) {
  assert(footer.includes(contributor), `installer footer is missing ${contributor}`);
  assert(html.includes(`Copyright (C) 2026 ${contributor}`) || contributor === "Kerem Kilic",
    `upstream notice for ${contributor} was lost`);
}
for (const document of ["CREDITS.md", "LICENSING.md", "licences/MPL-2.0.txt"]) {
  assert(footer.includes(`href="../${document}"`));
  assert(read(`build/site/${document}`).length > 100);
}
assert(read("build/site/docs/COPIED-CODE.md").includes("## Beta installer"));
const js = [...html.matchAll(/<script>([\s\S]*?)<\/script>/g)].map(match => match[1]).join("\n");
assert(js.length > 1000, "the install script must be executed by the startup test");
const ids = new Map([...html.matchAll(/\bid="([\w-]+)"/g)].map(([,id]) =>
  [id, {checked:false, events:{}, append() {}, addEventListener(event, callback) { this.events[event] = callback; }}]));
const startup = new Script(js);
const get = id => ids.get(id);
const browserNavigator = {};
startup.runInNewContext({
  document:{getElementById:get, querySelectorAll:() => [], documentElement:{}},
  atob, navigator:browserNavigator, window:{addEventListener() {}}, localStorage:{getItem() { return null; }},
});
assert.deepEqual([...html.matchAll(/type="checkbox" id="([^"]+)"/g)].map(match => match[1]), ["risk", "bakok", "factory"]);
assert.equal(get("go").disabled, true);
get("factory").checked = true;
get("risk").checked = true;
get("risk").events.change();
assert.equal(get("go").disabled, true);
get("bakok").checked = true;
get("bakok").events.change();
assert.equal(get("go").disabled, false);
await get("go").events.click();
assert.match(get("alert").textContent, /Chrome or Edge/);
let requestedMidi = false;
browserNavigator.requestMIDIAccess = async () => { requestedMidi = true; throw new Error("test denial"); };
await get("go").events.click();
assert(requestedMidi, "the offline firmware must validate before asking for MIDI");
assert.equal(get("go").disabled, false);
get("risk").checked = false;
get("risk").events.change();
assert.equal(get("go").disabled, true);

const meta = JSON.parse(/^const meta = (.*);$/m.exec(html)[1]);
assert.equal(meta.product, "FM-1_77476");
assert.equal(meta.version, process.env.GRAVITONE_VERSION ?? "1.0.0");
const pack = Buffer.from(meta.pkg, "base64");
const factory = Buffer.from(meta.factory, "base64");
assert.deepEqual(pack, readFileSync(path(`firmware/build/gravitone prism-${process.env.GRAVITONE_VERSION ?? "1.0.0"}.fwsc`)));
assert.deepEqual(factory, readFileSync(path("patches/factory/bank-A.prb")));
assert.deepEqual(factory, readFileSync(path("build/site/firmware/bank-A.prb")));
const schema = new Map(JSON.parse(read("web/params.json")).parameters.map(p => [p.id, p]));
assert(decodeBank(factory, schema).every(Boolean));
assert.equal(meta.boot, undefined);
assert(!readdirSync(path("build/site/firmware")).some(name => name.includes("m-bootloader")));
assert.doesNotMatch(html, /id="(?:mboot|stockgo|stockfile)"|up\.installBoot\(|meta\.boot/);
assert.match(html, /https:\/\/github\.com\/jvitkauskas\/m-flasher/);
assert.match(html, /type="checkbox" id="factory">/);

const libraries = ["fm1ports.js", "fm1pkg.js", "fm1ota.js", "companion/companion.js"].map(name =>
  read(`third_party/fm1-base/web/${name}`).replace(/^import .*$/gm, "").replace(/^export\s+/gm, ""));
const { PrismUpdater, installFactoryBank, F_WRITE, UPGRADE } = runInNewContext(
  [...libraries, read("web/installer-updater.js"), read("web/installer-presets.js"),
    read("web/factory-bank.js").replace(/^import .*$/gm, "").replace(/^export\s+/gm, ""),
    "({ PrismUpdater, installFactoryBank, F_WRITE, UPGRADE })"].join("\n"),
  { setTimeout: callback => callback() }
);

const up = new PrismUpdater({});
const sent = [];
const link = { send: data => sent.push(Array.from(data)), close() {} };
const image = logicalImage(pack);
up.serve = async (_link, _image, addr, _idle, _progress, options) => {
  assert.equal(addr, 0xF0000000);
  assert.equal(options.fast, false);
  return { finished: true };
};
const stages = [];
await up.write({id: {text:"ota-FM-1_900"}, link}, image, (stage, mode) => stages.push([stage, mode]));
assert.deepEqual(stages, [["mode", "classic"]]);
assert.deepEqual(sent, [Array.from(UPGRADE)]);
for (const [loader, payload] of [["ota-FM-1_016", image], ["ota-FM-1_999", image], ["ota-FM-1_900", new Uint8Array(32)]]) {
  sent.length = 0;
  await assert.rejects(up.write({id:{text:loader}, link}, payload, () => {}), {code:"foreign"});
  assert.equal(sent.length, 0);
}

const blank = Buffer.alloc(264);
Buffer.from([80,82,66,49,1,0,128,0]).copy(blank);
function clientFor(initial, { corrupt = false } = {}) {
  let bank = initial, writes = 0;
  return {
    get writes() { return writes; },
    async files() {
      return [
        { index:2, name:"bank-B", kind:"bank", flags:F_WRITE, room:32736 },
        { index:1, name:"bank-A", kind:"bank", flags:F_WRITE, room:32736 },
      ];
    },
    async read(index) { assert.equal(index, 1); return bank; },
    async write(index, data, _progress, options) {
      assert.equal(index, 1);
      assert.equal(options.chunk, 336);
      assert.deepEqual(data, factory);
      bank = corrupt ? Buffer.alloc(8) : data;
      writes++;
    },
  };
}

const populated = Buffer.from(factory);
populated[290] ^= 1;
for (const existing of [blank, Buffer.alloc(0), populated, factory]) {
  const client = clientFor(existing);
  assert.equal(await installFactoryBank(client, factory), "factorydone");
  assert.equal(client.writes, 1);
}
await assert.rejects(installFactoryBank(clientFor(blank, { corrupt:true }), factory), /verification failed/);

const run = /^async function run\([\s\S]+?^}/m.exec(html)[0];
async function runCase(option, failInstall = false, resumed = false) {
  let permitted = 0, uploaded = 0;
  const controls = {factory:{checked:option}, risk:{checked:true}, bakok:{checked:true}};
  const execute = runInNewContext(run + "\nrun", {
    $: id => controls[id] ??= {},
    navigator:{requestMIDIAccess:async () => ({})},
    atob, productOf: () => meta.product, logicalImage: () => image, checkUfw() {}, isPrismAppImage: () => true,
    writing:false, updateInstallButton() {}, remember() {}, sayK() {}, log() {},
    ufwEntries: () => ({}), meta,
    updater: () => ({
      find:async () => resumed && {link:{close() {}}},
      install:async () => { if (failInstall) throw new Error("failed"); permitted++; },
      resume:async () => !failInstall && ++permitted > 0,
    }),
    installFactoryPresets:async () => { uploaded++; return "factorydone"; },
  });
  await execute(meta.product);
  assert.equal(permitted, Number(!failInstall));
  assert.equal(uploaded, Number(option && !failInstall));
}
for (const option of [false,true]) {
  for (const failed of [false,true]) {
    for (const resumed of [false,true]) await runCase(option, failed, resumed);
  }
}
console.log("Installer app-only transfer, rejection of foreign loaders, three-checkbox startup, opt-in and verified Bank A overwrites passed");

assert(html.includes('id="factory-bank"'));
assert.equal(get("bank-only").disabled, false);
await get("bank-only").events.click();
assert.equal(get("bank-only").disabled, false);
const hub = JSON.parse(read("fmhub.json"));
assert(hub.what.length <= 300 && hub.cheat === "https://roterodamus.github.io/Gravitone-Prism/manual.html");
assert(read("build/site/manual.html").includes('href="install/index.html#factory-bank">Factory Patch Installer</a>'));
const labels = JSON.parse(read("web/installer-text.json"));
for (const lang of ["en", "ja"]) {
  for (const key of Object.keys(labels.en).filter(k => k.startsWith("bank")))
    assert(labels[lang][key] && html.includes(labels[lang][key]));
}
for (const [scenario, expected] of Object.entries({
  older:"bankdone", cancel:"bankcancel", foreign:"bankdevice", incompatible:"bankdevice",
  multiple:"bankdevice", emulator:"bankdevice", disconnected:"bankfail", corrupt:"bankfail",
})) {
  const mock = clientFor(blank, {corrupt:scenario === "corrupt"});
  let closed = false, writing = false;
  const port = {name:"Gravitone Prism", input:{id:scenario === "emulator" ? "fm1-emu-0" : "1", async open() {}},
    output:{async open() {}}};
  const controls = {"bank-status":{}, portpick:{}};
  const context = {
    meta, atob, Uint8Array:{from:(s, fn) => Buffer.from(Array.from(s, fn))}, installFactoryBank, writing, updateInstallButton() {},
    $:id => controls[id], t:key => key, log() {}, window:{confirm:() => scenario !== "cancel"},
    navigator:{requestMIDIAccess:async () => ({})}, pairs:() => scenario === "multiple" ? [port,port] : [port],
    Companion:class {
      async hello() { return {identity:scenario === "foreign" ? "FM-1_015" : meta.product,
        appVersion:"0.9.0", extras:{patches:scenario === "incompatible" ? "other" : "prism/1"}}; }
      files = mock.files;
      read = mock.read;
      async write(index, data, progress, options) {
        if (scenario === "disconnected") throw Error("disconnected");
        progress(data.length, data.length);
        return mock.write(index, data, progress, options);
      }
      close() { closed = true; }
    },
  };
  await runInNewContext(read("web/installer-presets.js") + "\ninstallBankOnly()", context);
  assert.equal(controls["bank-status"].textContent, expected, scenario);
  assert.equal(mock.writes, Number(["older","corrupt"].includes(scenario)));
  assert.equal(closed, !["multiple","emulator"].includes(scenario));
  assert.equal(context.writing, false);
}
console.log("Standalone Bank A compatibility, confirmation, isolation and readback passed");
