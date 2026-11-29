// SPDX-License-Identifier: GPL-3.0-only
import assert from "node:assert/strict";
import { startEmu } from "../third_party/fm1-base/tests/emu_harness.mjs";

const emu = await startEmu("firmware/build/emu");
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

tapSeq();
tapSeq();
turn(ENC.K1, -20); // F2 cutoff at its minimum
tapSeq();
turn(ENC.K1, 7); // F1 left, F2 right
emu.send({ type: "keys", mask: 1 << 7 });
emu.run(200);
assert(channelPeak(0) > 0.1 && channelPeak(1) < 0.005, "stereo routing separates F1 and F2");
const dryPeak = emu.run(100);
tapSeq();
turn(ENC.K1, 4); // Hard distortion
turn(ENC.K2, 18);
assert(emu.run(150) > 1.10 * dryPeak, "global distortion changes the rendered signal");
tapSeq();
turn(ENC.K1, -20); // F3 cutoff at its minimum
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
turn(ENC.K1, 20); // Fully wet delay at the stock 250 ms.
emu.send({ type: "keys", mask: 1 << 7 });
assert(emu.run(85) < 0.01, "fully wet delay waits before it outputs audio");
emu.send({ type: "keys", mask: 0 });
assert(emu.run(300) > 0.025, "delay sounds after the key is released");
console.log("WebAssembly worklet: FX bookmark and delay tail passed");
