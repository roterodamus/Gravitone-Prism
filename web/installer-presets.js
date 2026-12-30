// SPDX-License-Identifier: GPL-3.0-only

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

// A Hub install may be older than this page. Match the bank format and
// firmware family, without requiring the same release as the OTA package.
async function installBankOnly() {
  if (writing) return;
  const status = $("bank-status");
  const show = key => { status.textContent = t(key); };
  if (!navigator.requestMIDIAccess) return show("nomidi");
  writing = true;
  updateInstallButton();
  $("portpick").hidden = true;
  let failure = "denied";
  try {
    show("bankconnect");
    const midi = await navigator.requestMIDIAccess({sysex:true});
    failure = "bankdevice";
    const ports = pairs(midi).filter(p => /gravitone/i.test(p.name) &&
      !String(p.input.id).startsWith("fm1-emu-"));
    if (ports.length !== 1) return show(failure);
    const {input, output} = ports[0];
    await input.open();
    await output.open();
    const client = new Companion(input, output);
    try {
      const info = await client.hello();
      if (info.identity !== meta.product || info.extras?.patches !== "prism/1")
        return show(failure);
      if (!window.confirm(t("bankconfirm"))) return show("bankcancel");
      failure = "bankfail";
      const bank = Uint8Array.from(atob(meta.factory), c => c.charCodeAt(0));
      show("bankwrite");
      await installFactoryBank(client, bank, (at, total) => {
        status.textContent = t("bankwrite") + " " + Math.floor(100 * at / total) + "%";
      });
      show("bankdone");
    } finally {
      client.close();
    }
  } catch (error) {
    log(String(error));
    show(failure);
  } finally {
    writing = false;
    updateInstallButton();
  }
}
