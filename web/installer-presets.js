// SPDX-License-Identifier: GPL-3.0-only

function equalBank(a, b) {
  return a.length === b.length && a.every((byte, i) => byte === b[i]);
}

async function installFactoryBank(client, data, onProgress) {
  const bank = (await client.files()).find(file => file.name === "bank-A" && file.kind === "bank");
  if (!bank || !(bank.flags & F_WRITE) || data.length > bank.room)
    throw new Error("Bank A is unavailable");
  await client.write(bank.index, data, onProgress, { chunk: 336 });
  if (!equalBank(await client.read(bank.index), data))
    throw new Error("Bank A verification failed");
  return "factorydone";
}

async function installFactoryPresets(midi, updater, meta, onProgress) {
  const ports = pairs(midi).filter(pair => pair.name === updater.installedPort &&
    !String(pair.input.id).startsWith("fm1-emu-"));
  if (ports.length !== 1) throw new Error("Could not identify the FM-1 that just restarted");
  const {input, output} = ports[0];
  const factory = Uint8Array.from(atob(meta.factory), char => char.charCodeAt(0));
  await input.open();
  await output.open();
  const client = new Companion(input, output);
  try {
    const info = await client.hello();
    if (info.identity !== meta.product || info.appVersion !== meta.version || info.extras.patches !== "prism/1")
      throw new Error("The connected FM-1 does not report the expected Gravitone build");
    return await installFactoryBank(client, factory, onProgress);
  } finally {
    client.close();
  }
}
