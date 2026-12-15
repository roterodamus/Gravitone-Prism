// SPDX-License-Identifier: GPL-3.0-only
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";

const parameters = JSON.parse(readFileSync("web/params.json")).parameters;
const index = key => parameters.findIndex(p => p.key === key);
const page = readFileSync("build/site/patches.html", "utf8");
const encoded = page.match(/const sculptWasm = "([A-Za-z0-9+/=]+)"/)[1];
const { instance } = await WebAssembly.instantiate(Buffer.from(encoded, "base64"), {});
const { memory, sculpt_buffer, sculpt_run, sculpt_estimate, _initialize } = instance.exports;
_initialize();
const input = slot => new Int32Array(memory.buffer, sculpt_buffer(slot), parameters.length);
const a = Int32Array.from(parameters, p => p.default);
const b = a.slice();
a[index("TUNE")] = -100;
b[index("TUNE")] = 100;
b[index("OSC1_MODEL")] = 5;
b[index("MOD1_DEST")] = 42;
b[index("GLOBAL_MPE")] = 1;
b[index("GLOBAL_OCT_BEND")] = 7;
function run(operation, depth, seed = 42) {
  input(0).set(a);
  input(1).set(b);
  assert.equal(sculpt_run(operation, depth, seed), 1);
  return input(2).slice();
}
assert.deepEqual(run(0, 0), a);
assert.deepEqual(run(2, 0), a);
assert.equal(run(2, 49)[index("OSC1_MODEL")], a[index("OSC1_MODEL")]);
assert.equal(run(2, 50)[index("OSC1_MODEL")], b[index("OSC1_MODEL")]);
assert.equal(run(2, 50)[index("TUNE")], 0);
assert.equal(run(2, 50)[index("MOD1_DEST")], 42);
assert.equal(run(2, 100)[index("GLOBAL_OCT_BEND")], a[index("GLOBAL_OCT_BEND")]);
assert.equal(run(2, 100)[index("GLOBAL_MPE")], a[index("GLOBAL_MPE")]);
for (const operation of [0, 1]) {
  const x = run(operation, 100);
  assert.deepEqual(run(operation, 100), x);
  assert.equal(x[index("OSC2_LEVEL")], 0);
  assert.equal(x[index("UNISON")], a[index("UNISON")]);
  assert.equal(x[index("POLY")], a[index("POLY")]);
  for (const [k,p] of parameters.entries()) assert(x[k] >= p.min && x[k] <= p.max, p.key);
  if (operation === 1) assert(Math.abs(x[index("OSC1_FINE")] - a[index("OSC1_FINE")]) <= 3);
}
for (const model of [0, 5, 6, 7]) {
  for (let k = 1; k <= 3; k++) {
    a[index(`OSC${k}_MODEL`)] = model;
    a[index(`OSC${k}_LEVEL`)] = 40;
  }
  a[index("UNISON")] = 3;
  for (let seed = 0; seed < 16; seed++) {
    input(0).set(a);
    const before = [sculpt_estimate(0, 0), sculpt_estimate(0, 1)];
    sculpt_run(0, 100, seed);
    assert(sculpt_estimate(2, 0) >= before[0]);
    assert(sculpt_estimate(2, 1) >= before[1]);
  }
}
console.log("Offline sculpt module passed depth, deterministic edits, morph endpoints and discrete values");
