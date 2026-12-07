// SPDX-License-Identifier: GPL-3.0-only
import { Companion } from "../companion/companion.js";
import { fromDevice, toDevice } from "./parts/midi.js";
import { installFactoryBank } from "./factory-bank.js";

export async function loadEmulatorFactoryBank(onProgress) {
  const response = await fetch("../firmware/bank-A.prb");
  if (!response.ok) throw new Error("Could not load the factory bank file");
  const bank = new Uint8Array(await response.arrayBuffer());

  // Use this emulator's MIDI bridge directly, even with other emulator tabs open.
  const input = new EventTarget();
  const unsubscribe = fromDevice(data =>
    input.dispatchEvent(Object.assign(new Event("midimessage"), {data})));
  const client = new Companion(input, {send:toDevice});
  try {
    await installFactoryBank(client, bank, onProgress);
  } finally {
    client.close();
    unsubscribe();
  }
}
