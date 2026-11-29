// SPDX-License-Identifier: GPL-3.0-only
import {execFileSync} from "node:child_process";
import assert from "node:assert/strict";
import { startEmu } from "../third_party/fm1-base/tests/emu_harness.mjs";

const emu = await startEmu("firmware/build/emu");
if (process.argv.includes("--performance")) {
  emu.run(700);
  emu.send({type:"buttons", mask:1 << 5});
  emu.run(40);
  emu.send({type:"buttons", mask:0});
  emu.run(40);
  for (const [role, n] of [[0,4], [4,1], [5,1]]) {
    emu.send({type:"enc", role, n});
    emu.run(50);
  }
  emu.send({type:"keys", mask:1 << 7});
  const halfPeak = emu.run(150);
  assert(halfPeak > 0.1 && halfPeak < 0.3, "Global Performance half-rate renders a bounded note");
  emu.send({type:"keys", mask:0});
  emu.run(250);
  assert.equal(emu.run(50), 0);
  console.log("WebAssembly worklet: half-rate voice playback and release passed");
  process.exit(0);
}
assert.equal(emu.run(700), 0);
const framebuffer = new Uint16Array(emu.ex.memory.buffer, emu.ex.web_fb(), 240 * 240);
assert(framebuffer.some(pixel => pixel !== 0), "panel rendered");
emu.send({ type: "keys", mask: 1 << 7 });
const peak = emu.run(150);
assert(peak > 0.1 && peak < 0.3, "panel key produces a bounded sine tone");
emu.send({ type: "keys", mask: (1 << 7) | (1 << 11) });
assert(emu.run(150) > peak * 1.4, "two panel keys add two voices");
emu.send({ type: "keys", mask: 1 << 11 });
emu.run(80);
assert(emu.run(50) > 0.1, "releasing one key leaves the other sounding");
emu.send({ type: "keys", mask: 0 });
emu.run(200);
assert.equal(emu.run(50), 0);
console.log("WebAssembly worklet: panel, two-voice audio and independent note release passed");

const ENC = { SELECT: 0, K1: 3, K2: 4, K4: 6 };
const tapSeq = () => {
  emu.send({ type: "buttons", mask: 1 << 9 });
  emu.run(40);
  emu.send({ type: "buttons", mask: 0 });
  emu.run(40);
};
const turn = (role, n) => {
  emu.send({ type: "enc", role, n });
  emu.run(50);
};
const channelPeak = (channel) => Math.max(...emu.out[channel].map(Math.abs));

const tap = (button) => {
  emu.send({ type: "buttons", mask: 1 << button });
  emu.run(40);
  emu.send({ type: "buttons", mask: 0 });
  emu.run(40);
};

tap(10); // PLAY opens Chord.
emu.send({ type: "keys", mask: 1 << 7 });
const single = emu.run(120);
emu.send({ type: "keys", mask: 0 });
emu.run(80);
emu.send({ type: "keys", mask: 1 << 20 }); // Upper A, a chord form.
emu.run(40);
emu.send({ type: "keys", mask: 0 });
emu.run(40);
emu.send({ type: "keys", mask: 1 << 7 });
assert(emu.run(120) > single * 1.4, "Chord form adds notes to a white root key");
emu.send({ type: "keys", mask: 0 });
emu.run(80);
assert.equal(emu.run(60), 0);
tap(10);
tap(8); // ARP opens its first page.
emu.send({ type: "enc", role: ENC.K1, n: 1 });
emu.run(50);
emu.send({ type: "keys", mask: 1 << 7 });
assert(emu.run(35) > 0.1, "Arp plays its first step");
emu.run(45);
assert.equal(emu.run(30), 0, "Arp gates a held key between steps");
emu.send({ type: "keys", mask: 0 });
emu.run(200);
assert.equal(emu.run(45), 0, "Arp stops after releasing its keys");
turn(ENC.K1, -1); // Restore direct note playback for the effects tests.
console.log("WebAssembly worklet: chord voicing and arpeggiator gate passed");

tapSeq();
tapSeq();
turn(ENC.K1, -100); // F2 cutoff at its minimum
tapSeq();
turn(ENC.K1, 7); // F1 left, F2 right
emu.send({ type: "keys", mask: 1 << 7 });
emu.run(200);
assert(channelPeak(0) > 0.1 && channelPeak(1) < 0.005, "stereo routing separates F1 and F2");
const dryPeak = emu.run(100);
tapSeq();
turn(ENC.K1, 4); // Hard distortion
turn(ENC.K2, 90);
assert(emu.run(150) > 1.10 * dryPeak, "global distortion changes the rendered signal");
tapSeq();
turn(ENC.K1, -100); // F3 cutoff at its minimum
turn(ENC.SELECT, 1);
turn(ENC.K4, 1); // Enable F3
emu.run(400);
assert(emu.run(50) < 0.01, "global F3 filters the distorted voices");
console.log("WebAssembly worklet: stereo F1/F2, global distortion and F3 passed");

turn(ENC.K4, -1); // Leave the earlier F3 test bypassed.
emu.send({ type: "keys", mask: 0 });
emu.run(250);
const tapFx = () => {
  emu.send({ type: "buttons", mask: 1 });
  emu.run(40);
  emu.send({ type: "buttons", mask: 0 });
  emu.run(40);
};
tapFx();
tapFx();
tapFx();
turn(ENC.K1, 100); // Fully wet delay at the stock 250 ms.
emu.send({ type: "keys", mask: 1 << 7 });
assert(emu.run(85) < 0.01, "fully wet delay waits before it outputs audio");
emu.send({ type: "keys", mask: 0 });
assert(emu.run(300) > 0.025, "delay sounds after the key is released");
console.log("WebAssembly worklet: FX bookmark and delay tail passed");

execFileSync(process.execPath, [process.argv[1], "--performance"], {stdio:"inherit"});
