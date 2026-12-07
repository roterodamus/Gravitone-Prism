// SPDX-License-Identifier: GPL-3.0-only

import { F_WRITE } from "../companion/companion.js";
function equalBank(a, b) {
  return a.length === b.length && a.every((byte, i) => byte === b[i]);
}

export async function installFactoryBank(client, data, onProgress) {
  const bank = (await client.files()).find(file => file.name === "bank-A" && file.kind === "bank");
  if (!bank || !(bank.flags & F_WRITE) || data.length > bank.room)
    throw new Error("Bank A is unavailable");
  await client.write(bank.index, data, onProgress, { chunk: 336 });
  if (!equalBank(await client.read(bank.index), data))
    throw new Error("Bank A verification failed");
  return "factorydone";
}
