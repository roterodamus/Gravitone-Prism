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
