// SPDX-License-Identifier: GPL-3.0-only
import { crc32, frame, decode } from "../third_party/fm1-base/web/companion/companion.js";

export const patchSlots = 128;
export const patchRoom = 32736;
const patchMax = 2304;
const bankHead = 8 + 2 * patchSlots;
const patchMagic = 0x31505250;
const bankMagic = 0x31425250;
const patchView = bytes => new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
const patchName = name => String(name ?? "").normalize("NFKD").replace(/[^ -~]/g, "").trim().slice(0, 16) || "INIT";

export function normalizePatch(input, schema) {
  if (!input || typeof input !== "object" || !input.values || typeof input.values !== "object" ||
      Array.isArray(input.values) || (input.format != null && input.format !== "prism-patch") ||
      (input.version != null && input.version !== 1))
    throw new Error("Invalid patch");
  const values = {};
  for (const [key, raw] of Object.entries(input.values)) {
    const id = Number(key);
    if (!Number.isInteger(id) || id < 1 || id >= 32768 || !Number.isInteger(raw) || raw < -32768 || raw > 32767)
      throw new Error("Invalid parameter entry");
    const p = schema.get(id);
    if (p?.group === "PERFORMANCE" || p?.group === "PERF OPTIONS") continue;
    let value = p ? Math.min(p.max, Math.max(p.min, raw)) : raw;
    if (p?.key.endsWith("_DEST") && value && !schema.get(value)?.mod) value = 0;
    if (!p || value !== p.default) values[id] = value;
  }
  if (Object.keys(values).length > (patchMax - 32) / 4) throw new Error("Patch exceeds the entry limit");
  return { name: patchName(input.name), values, flags: Number(input.flags ?? 0) & 65535,
    tags: Array.isArray(input.tags) ? input.tags.filter(t => typeof t === "string").slice(0, 12).map(t => t.trim().slice(0, 32)).filter(Boolean) : [],
    rating: Math.min(5, Math.max(0, Math.trunc(Number(input.rating) || 0))),
    published: input.published === true };
}

export function encodePatch(input, schema) {
  const patch = normalizePatch(input, schema);
  const entries = Object.entries(patch.values).map(([id, x]) => [Number(id), x]).sort((a, b) => a[0] - b[0]);
  const bytes = new Uint8Array(32 + 4 * entries.length);
  const v = patchView(bytes);
  v.setUint32(0, patchMagic, true);
  v.setUint16(4, 1, true);
  v.setUint16(6, patch.flags, true);
  bytes.set(new TextEncoder().encode(patch.name), 8);
  v.setUint16(24, entries.length, true);
  for (const [i, [id, value]] of entries.entries()) {
    v.setUint16(28 + i * 4, id, true);
    v.setInt16(30 + i * 4, value, true);
  }
  v.setUint32(bytes.length - 4, crc32(bytes.subarray(0, -4)), true);
  return bytes;
}

export function decodePatch(bytes, schema) {
  const v = patchView(bytes);
  if (bytes.length < 32 || bytes.length > patchMax || v.getUint32(0, true) !== patchMagic ||
      v.getUint16(4, true) !== 1 || v.getUint16(26, true) || 32 + 4 * v.getUint16(24, true) !== bytes.length ||
      v.getUint32(bytes.length - 4, true) !== crc32(bytes.subarray(0, -4)) ||
      bytes.subarray(8, 24).some(x => x && (x < 32 || x > 126))) throw new Error("Patch format or CRC check failed");
  const values = {};
  let previous = 0;
  for (let off = 28; off < bytes.length - 4; off += 4) {
    const id = v.getUint16(off, true);
    if (id <= previous || id >= 32768) throw new Error("Patch IDs must be sorted and unique");
    values[id] = v.getInt16(off + 2, true);
    previous = id;
  }
  return normalizePatch({ name: new TextDecoder().decode(bytes.subarray(8, 24)).split("\0")[0],
    flags: v.getUint16(6, true), values }, schema);
}

export function encodeBank(slots, schema) {
  if (slots.length !== patchSlots) throw new Error("Invalid bank slot count");
  const payloads = slots.map(p => p ? encodePatch(p, schema) : null);
  const length = payloads.reduce((n, p) => n + (p?.length ?? 0), bankHead);
  if (length > patchRoom) throw new Error(`Bank uses ${length} bytes. Device limit is ${patchRoom}`);
  const out = new Uint8Array(length), v = patchView(out);
  v.setUint32(0, bankMagic, true);
  v.setUint16(4, 1, true);
  v.setUint16(6, patchSlots, true);
  let at = bankHead;
  payloads.forEach((p, i) => {
    if (!p) return;
    v.setUint16(8 + i * 2, p.length, true);
    out.set(p, at);
    at += p.length;
  });
  return out;
}

export function decodeBank(bytes, schema) {
  if (!bytes.length) return Array(patchSlots).fill(null);
  const v = patchView(bytes);
  if (bytes.length < bankHead || bytes.length > patchRoom || v.getUint32(0, true) !== bankMagic ||
      v.getUint16(4, true) !== 1 || v.getUint16(6, true) !== patchSlots) throw new Error("Invalid bank header");
  let at = bankHead;
  const slots = Array.from({length: patchSlots}, (_, i) => {
    const n = v.getUint16(8 + 2 * i, true);
    if (!n) return null;
    if (n > bytes.length - at) throw new Error("Truncated bank");
    const p = decodePatch(bytes.subarray(at, at + n), schema);
    at += n;
    return p;
  });
  if (at !== bytes.length) throw new Error("Unexpected bank bytes");
  return slots;
}

export function patchSysex(p, schema) {
  return frame(0x71, encodePatch(p, schema));
}

export function readPatchSysex(bytes, schema) {
  const message = decode(bytes);
  if (!message || message.cmd !== 0x71) throw new Error("Invalid Gravitone patch SysEx");
  return decodePatch(message.body, schema);
}
