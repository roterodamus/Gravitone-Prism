// SPDX-License-Identifier: GPL-3.0-only
(() => {
  "use strict";
  const el = id => document.getElementById(id);
  const letters = "ABCD";
  const schema = new Map([...prismParameterRows, ...performanceRows].map(p => [p.id, p]));
  const patchIds = prismParameterRows.map(p => p.id);
  const groups = [...new Set([...prismParameterRows].sort((a, b) => a.page - b.page).map(p => p.group))];
  const targets = prismParameterRows.filter(p => p.mod);
  const empty = () => Array(patchSlots).fill(null);
  const init = () => normalizePatch({name: "INIT", values: {[prismParameterRows.find(p => p.key === "POLY").id]: 8}}, schema);
  const clone = x => structuredClone(x);
  const command = (id, fn) => el(id).addEventListener("click", () => task(fn));
  const report = text => { el("status").textContent = text; };
  const edits = liveEdits(report);
  const key = "prism-local-banks-v1";
  let banks = Array.from({length: 4}, empty), bank = 0, slot = 0, dirty = false;
  let draft = init(), undo = [], clipboard = null;
  let compare = null, morph = null, sculptModule = null;
  const devicePerformance = new Map();
  let client = null, candidates = [], epoch = 0, busy = false, waitingFile, updating = false;
  try {
    const saved = JSON.parse(localStorage.getItem(key) || "null");
    if (saved?.length === 4 && saved.every(b => b.length === patchSlots))
      banks = saved.map(b => b.map(p => p ? normalizePatch(p, schema) : null));
  } catch (e) {
    report("Local banks could not be read. Import a backup to recover them.");
  }
  const saveLocal = () => {
    try { localStorage.setItem(key, JSON.stringify(banks)); }
    catch (_) { report("Browser storage is unavailable. Export a ZIP to keep changes."); }
  };
  const slotName = (b = bank, s = slot) => letters[b] + String(s + 1).padStart(3, "0");
  function disabled() {
    document.querySelectorAll("[data-device]").forEach(node => { node.disabled = !client || busy; });
    el("connect").disabled = busy;
    el("device").disabled = busy;
    el("live").disabled = !client || busy;
    const preview = Boolean(compare || morph);
    ["import", "store", "copy", "paste", "clear", "init", "randomize", "mutate", "undo"].forEach(id => {
      el(id).disabled = busy || preview;
    });
    for (const id of ["name", "tags", "rating", "published", "audition", "current", "send-slot"])
      el(id).disabled ||= preview;
    for (const id of ["name", "tags", "rating", "published"]) el(id).disabled = busy || preview;
    el("morph").disabled = busy || preview;
    el("compare").disabled = busy || Boolean(morph);
    el("live").disabled ||= preview;
    el("connect").disabled ||= preview;
    el("device").disabled ||= preview;
  }
  async function task(fn) {
    if (busy) return;
    busy = true; disabled();
    try { await edits.flush(); await fn(); }
    catch (error) { report(error.message || String(error)); }
    finally { busy = false; disabled(); }
  }
  function acceptDiscard() {
    if (compare || morph) return false;
    return !dirty || confirm("Discard unsaved changes to the current edit?");
  }
  function pushUndo() {
    undo.push(clone(draft));
    if (undo.length > 32) undo.shift();
  }
  function renderBanks() {
    el("banks").replaceChildren();
    for (let b = 0; b < 4; b++) {
      const button = document.createElement("button");
      button.textContent = "Bank " + letters[b];
      button.setAttribute("aria-pressed", b === bank);
      button.onclick = () => { if (!busy && b !== bank && acceptDiscard()) select(b, 0); };
      el("banks").append(button);
    }
    const pieces = document.createDocumentFragment(), scroll = el("slots").scrollTop;
    let bytes = 8 + 2 * patchSlots, occupied = 0;
    banks[bank].forEach((p, i) => {
      if (p) { bytes += encodePatch(p, schema).length; occupied++; }
      const button = document.createElement("button"), number = document.createElement("span"), label = document.createElement("span");
      button.className = p ? "slot" : "slot empty";
      button.draggable = !!p;
      button.setAttribute("aria-pressed", i === slot);
      number.textContent = slotName(bank, i);
      label.textContent = p?.name || "Empty";
      button.title = p?.name || "Empty slot";
      button.append(number, label);
      button.onclick = () => { if (!busy && i !== slot && acceptDiscard()) select(bank, i); };
      button.ondragstart = e => e.dataTransfer.setData("application/x-prism-slot", String(i));
      button.ondragover = e => e.preventDefault();
      button.ondrop = e => {
        e.preventDefault();
        const payload = e.dataTransfer.getData("application/x-prism-slot");
        if (busy || !/^\d+$/.test(payload) || !acceptDiscard()) return;
        const from = Number(payload);
        if (from < patchSlots && from !== i) {
          [banks[bank][from], banks[bank][i]] = [banks[bank][i], banks[bank][from]];
          saveLocal(); select(bank, i);
        }
      };
      pieces.append(button);
    });
    el("slots").replaceChildren(pieces);
    el("slots").scrollTop = scroll;
    el("usage").textContent = `${occupied} of ${patchSlots} slots · ${bytes.toLocaleString()} of ${patchRoom.toLocaleString()} device bytes`;
  }
  function select(b, i) {
    bank = b; slot = i;
    draft = clone(banks[b][i] || init());
    compare = null; morph = null; undo = []; dirty = false;
    el("compare").setAttribute("aria-pressed", "false");
    el("morph-controls").hidden = true;
    renderBanks(); renderEditor();
  }
  function assignValue(p, v) {
    if (v === p.default) delete draft.values[p.id];
    else draft.values[p.id] = v;
  }
  function changed(id, value) {
    const p = schema.get(id);
    if (!p) return;
    if (!updating) assignValue(p, value);
    const box = el("p-" + id), slider = el("r-" + id);
    if (box && document.activeElement !== box) box.value = value;
    if (slider && document.activeElement !== slider) slider.value = value;
    if (/^OSC[123]_MODEL$/.test(p.key) && (el("search").value.trim() || el("group").value.endsWith("SHP")))
      renderParameters();
  }
  function setParam(p, raw, snapshot = true) {
    if (busy || compare || morph) return;
    const v = Math.max(p.min, Math.min(p.max, Math.round(Number(raw) || 0)));
    if (v === (draft.values[p.id] ?? p.default)) return;
    if (snapshot) pushUndo();
    dirty = true; changed(p.id, v);
    if (client && el("live").checked) {
      const owner = client, target = draft;
      edits.write(p.id, () => owner.set(p.id, v), applied => {
        if (client === owner && draft === target && !compare && !morph && (draft.values[p.id] ?? p.default) === v) changed(p.id, applied);
      });
    }
    return true;
  }
  function option(value, text) {
    const o = document.createElement("option");
    o.value = value; o.textContent = text;
    return o;
  }
  function renderParameters() {
    const shown = compare || morph?.blend || draft;
    const query = el("search").value.toLowerCase().trim();
    const group = el("group").value, list = document.createDocumentFragment();
    for (const p of prismParameterRows) {
      let name = p.name;
      const shape = /^(OSC[123])_(WIDTH|P[123])$/.exec(p.key);
      if (shape) {
        const model = prismParameterRows.find(row => row.key === shape[1] + "_MODEL");
        const selected = model.enum[(shown.values[model.id] ?? model.default) - model.min];
        const pulse = selected === "PULSE";
        name = model.shape_labels?.[selected]?.[Number(shape[2][1]) - 1] ?? name;
        if (name === "-") continue;
        if (pulse !== (shape[2] === "WIDTH")) continue;
      }
      if (query ? !`${p.group} ${name} ${p.id}`.toLowerCase().includes(query) : p.group !== group) continue;
      const row = document.createElement("div"), label = document.createElement("label");
      row.className = "param"; label.htmlFor = "p-" + p.id;
      label.textContent = query ? p.group + " · " + name : name;
      const value = p.key === "REVERB_MODEL" ? (shown.values[p.id] || p.default) : (shown.values[p.id] ?? p.default);
      if (p.enum.length || p.key.endsWith("_DEST")) {
        const input = document.createElement("select");
        input.id = label.htmlFor;
        input.disabled = Boolean(compare || morph);
        if (p.enum.length) p.enum.forEach((item, i) => {
          if (p.key !== "REVERB_MODEL" || i) input.append(option(i + p.min, item));
        });
        else {
          input.append(option(0, "OFF"));
          targets.forEach(t => input.append(option(t.id, t.group + " · " + t.name)));
        }
        input.value = value; input.onchange = () => setParam(p, input.value);
        row.append(label, input);
      } else {
        const slider = document.createElement("input"), number = document.createElement("input");
        slider.type = "range"; slider.id = "r-" + p.id;
        number.type = "number"; number.id = label.htmlFor;
        slider.setAttribute("aria-label", `${p.group} ${p.name}`);
        for (const node of [slider, number]) {
          node.disabled = Boolean(compare || morph);
          node.min = p.min; node.max = p.max; node.value = value;
        }
        number.onchange = () => { setParam(p, number.value); number.value = slider.value = draft.values[p.id] ?? p.default; };
        bindRange(slider, number, (value, snapshot) => setParam(p, value, snapshot));
        if (p.unit) number.title = p.unit;
        row.append(label, slider, number);
      }
      list.append(row);
    }
    el("params").replaceChildren(list);
  }
  function renderEditor() {
    el("edit-title").textContent = "Patch editor · " + slotName();
    const shown = compare || morph?.blend || draft;
    el("name").value = shown.name;
    el("tags").value = shown.tags.join(", ");
    el("rating").value = shown.rating;
    el("published").checked = shown.published;
    renderParameters();
  }
  function draftFrom(p) {
    pushUndo();
    draft = normalizePatch(p, schema);
    dirty = true;
    renderEditor();
  }
  async function audition(patch = draft) {
    if (!client) return;
    const wanted = new Map(prismParameterRows.map(p => [p.id, patch.values[p.id] ?? p.default]));
    const live = await client.get(patchIds);
    updating = true;
    try {
      for (const [id, value] of wanted) if (live.get(id) !== value) {
        const applied = await client.set(id, value);
        if (patch === draft) assignValue(schema.get(id), applied);
      }
    } finally { updating = false; }
    renderParameters();
    report("Live sound updated");
  }
  function download(name, data, mime = "application/octet-stream") {
    const address = URL.createObjectURL(new Blob([data], {type: mime}));
    const link = document.createElement("a");
    link.href = address; link.download = name;
    link.click();
    setTimeout(() => URL.revokeObjectURL(address), 1000);
  }
  function chooseFile() {
    return new Promise(resolve => {
      const input = el("file");
      input.value = "";
      waitingFile = resolve;
      input.click();
    });
  }
  el("file").onchange = () => { waitingFile?.(el("file").files[0]); waitingFile = null; };
  el("file").oncancel = () => { waitingFile?.(null); waitingFile = null; };
  function pickMetadata(raw) {
    return new TextEncoder().encode(JSON.stringify(raw, null, 2));
  }
  async function readArchive(file) {
    if (file.size > 2 * 1024 * 1024) throw new Error("ZIP exceeds the import limit");
    const bytes = new Uint8Array(await file.arrayBuffer());
    const view = patchView(bytes);
    let end = bytes.length - 22;
    while (end >= 0 && view.getUint32(end, true) !== 0x06054b50) end--;
    if (end < 0) throw new Error("Invalid patch ZIP");
    const count = view.getUint16(end + 10, true);
    if (count > 517) throw new Error("ZIP contains too many files");
    let off = view.getUint32(end + 16, true), total = 0;
    for (let i = 0; i < count; i++) {
      if (off + 46 > end || view.getUint32(off, true) !== 0x02014b50) throw new Error("Damaged ZIP");
      const unpacked = view.getUint32(off + 24, true), packed = view.getUint32(off + 20, true);
      total += unpacked;
      if (view.getUint16(off + 10, true) !== 0 || packed !== unpacked)
        throw new Error("Use an uncompressed ZIP exported by Gravitone Patch Manager");
      if (unpacked > 256 * 1024 || total > 4 * 1024 * 1024 || !packed && unpacked)
        throw new Error("ZIP contents are too large");
      off += 46 + view.getUint16(off + 28, true) + view.getUint16(off + 30, true) + view.getUint16(off + 32, true);
    }
    const entries = await unzip(bytes);
    const map = new Map(entries.map(x => [x.name, x.data]));
    if (map.size !== entries.length) throw new Error("Duplicate ZIP entries");
    return map;
  }
  function bankZip(bankList, manifest) {
    return zip([{name: "banks.json", data: pickMetadata(manifest)},
      ...bankList.map(([b, bytes]) => ({name: "bank-" + letters[b] + ".prb", data: bytes}))]);
  }
  function decodeZipBanks(files) {
    return [...files].flatMap(([name, bytes]) => {
      const match = /^bank-([A-D])\.prb$/.exec(name);
      return match ? [[letters.indexOf(match[1]), bytes, decodeBank(bytes, schema)]] : [];
    });
  }
  async function importFile(file) {
    if (file.size > 2 * 1024 * 1024) throw new Error("File exceeds the import limit");
    const name = file.name.toLowerCase();
    if (name.endsWith(".json")) draftFrom(JSON.parse(await file.text()));
    else if (name.endsWith(".syx")) draftFrom(readPatchSysex(new Uint8Array(await file.arrayBuffer()), schema));
    else if (name.endsWith(".prb")) {
      banks[bank] = decodeBank(new Uint8Array(await file.arrayBuffer()), schema); saveLocal(); select(bank, 0);
    } else if (name.endsWith(".zip")) {
      const files = await readArchive(file), data = decodeZipBanks(files);
      if (data.length) {
        const sidecar = files.get("banks.json");
        if (sidecar) {
          const meta = JSON.parse(new TextDecoder().decode(sidecar)).metadata || {};
          for (const [b, , slots] of data)
            slots.forEach((patch, i) => {
              const tags = meta[slotName(b, i)];
              if (patch && tags) slots[i] = normalizePatch({...tags, ...patch, tags: tags.tags,
                rating: tags.rating, published: tags.published}, schema);
            });
        }
        const next = banks.slice();
        if (data.length === 1) next[bank] = data[0][2];
        else for (const [b, , slots] of data) next[b] = slots;
        banks = next; saveLocal(); select(bank, 0);
      } else {
        const manifest = JSON.parse(new TextDecoder().decode(files.get("pack.json")));
        if (manifest.format !== "prism-pack" || manifest.version !== 1 || !manifest.patches?.length)
          throw new Error("No Gravitone banks or patches in the ZIP");
        const patches = manifest.patches.map(item => normalizePatch(JSON.parse(new TextDecoder().decode(files.get(item.file))), schema));
        const next = banks[bank].slice();
        const space = [slot, ...next.keys()].filter((i, at) => (at === 0 || i !== slot) && !next[i]);
        if (space.length < patches.length) throw new Error("The local bank has too few free slots");
        patches.forEach((p, i) => { next[space[i]] = p; });
        banks[bank] = next; saveLocal(); select(bank, space[0]);
      }
    } else throw new Error("Choose a Gravitone JSON, SysEx or ZIP file");
    report("Imported " + file.name);
  }
  async function attach(index) {
    if (client) { try { await client.watch(false); } catch (_) {} client.close(); }
    client = null;
    el("performance").hidden = true;
    el("live").checked = false;
    const device = candidates[index];
    if (!device) return;
    const link = new Companion(device.input, device.output);
    try {
      const info = await link.hello();
      if (info.extras?.patches !== "prism/1") throw new Error("This FM-1 needs Gravitone M6 or later");
      const perf = await link.get(performanceRows.map(p => p.id));
      const controls = el("performance-controls");
      controls.replaceChildren();
      for (const p of performanceRows) {
        if (!perf.has(p.id)) continue;
        const label = document.createElement("label"), input = document.createElement("select");
        label.append(p.name + " ", input);
        input.id = "performance-" + p.id;
        const choices = p.enum.map((name, i) => ({name, value: i + p.min}));
        if (p.key === "GLOBAL_CEILING") choices.sort((a, b) => Number(a.name) - Number(b.name));
        choices.forEach(({name, value}) => {
          if (p.key !== "GLOBAL_CEILING" || Number(name) <= 8) input.append(option(value, name));
        });
        input.value = perf.get(p.id);
        input.dataset.device = "";
        input.onchange = () => task(async () => {
          try {
            const applied = await link.set(p.id, Number(input.value));
            perf.set(p.id, applied);
            devicePerformance.set(p.id, applied);
          } finally { input.value = perf.get(p.id); }
        });
        controls.append(label);
      }
      el("performance").hidden = !perf.size;
      devicePerformance.clear();
      for (const [id, value] of perf) devicePerformance.set(id, value);
      client = link;
      const generation = ++epoch;
      link.onchange = (id, v) => {
        if (client === link && generation === epoch && el("live").checked && !updating) {
          if (perf.has(id)) {
            perf.set(id, v);
            devicePerformance.set(id, v);
            el("performance-" + id).value = v;
            return;
          }
          if (!compare && !morph && !edits.owns(id)) { changed(id, v); dirty = true; }
        }
      };
      report("Connected to " + device.name);
    } catch (e) { link.close(); throw e; }
  }
  async function bankFile(b) {
    const file = (await client.files()).find(x => x.name === "bank-" + letters[b]);
    if (!file) throw new Error("The device bank is unavailable");
    return file;
  }
  async function pullBank(b) {
    const file = await bankFile(b);
    return file.size ? client.read(file.index) : new Uint8Array();
  }
  async function sendBank(b, bytes) {
    const file = await bankFile(b);
    if (bytes.length > file.room) throw new Error("Bank is too large for device flash");
    await client.write(file.index, bytes, (at, n) => report(`Writing bank ${letters[b]} · ${at} / ${n} bytes`));
    const read = await client.read(file.index);
    if (read.length !== bytes.length || read.some((x, i) => x !== bytes[i])) throw new Error("Bank readback differs");
  }
  async function sculptPatch(operation, depth, a, b = a) {
    if (!sculptModule) {
      const bytes = Uint8Array.from(atob(sculptWasm), ch => ch.charCodeAt(0));
      sculptModule = (await WebAssembly.instantiate(bytes, {})).instance.exports;
      sculptModule._initialize();
    }
    const { memory, sculpt_buffer, sculpt_run } = sculptModule;
    const buffer = index => new Int32Array(memory.buffer, sculpt_buffer(index), sculptSchema.length);
    for (const [index, endpoint] of [a, b].entries()) {
      buffer(index).set(sculptSchema.map(([id, fallback]) =>
        devicePerformance.get(id) ?? endpoint.values[id] ?? fallback));
    }
    const seed = Math.floor(Math.random() * 0x100000000);
    if (!sculpt_run(operation, depth, seed)) throw new Error("No edit retained the starting voice budget");
    const result = {};
    const values = buffer(2);
    sculptSchema.forEach(([id, fallback], i) => {
      if (schema.has(id) && patchIds.includes(id) && values[i] !== fallback) result[id] = values[i];
    });
    return {...clone(a), values: result};
  }
  async function morphPreview() {
    if (!morph) return;
    const target = Number(el("morph-target").value);
    const b = banks[Math.floor(target / patchSlots)][target % patchSlots] || init();
    morph.blend = await sculptPatch(2, Number(el("morph-amount").value), morph.a, b);
    if (el("live").checked) await audition(morph.blend);
    renderEditor();
    report(`Morph ${el("morph-amount").value}% · ${b.name}`);
  }
  for (const g of groups) el("group").append(option(g, g));
  el("group").value = "OSC 1";
  el("group").onchange = renderParameters;
  el("search").oninput = renderParameters;
  for (const field of ["name", "tags", "rating", "published"]) el(field).onchange = () => {
    pushUndo();
    draft = normalizePatch({...draft, name: el("name").value, tags: el("tags").value.split(","),
      rating: Number(el("rating").value), published: el("published").checked}, schema);
    dirty = true; renderEditor();
  };
  command("connect", async () => {
    if (!navigator.requestMIDIAccess) throw new Error("Use Chrome or Edge with Web MIDI enabled");
    const access = await navigator.requestMIDIAccess({sysex: true});
    candidates = await findCompanions(access);
    el("device").replaceChildren(...candidates.map((p, i) => option(i, p.name)));
    el("device").hidden = candidates.length < 2;
    if (!candidates.length) throw new Error("No FM-1 answered over USB MIDI");
    await attach(0);
  });
  el("device").onchange = () => task(() => attach(Number(el("device").value)));
  el("live").onchange = () => task(async () => {
    if (!client) return;
    await client.watch(el("live").checked);
    if (el("live").checked) {
      const vals = await client.get(patchIds);
      for (const [id, v] of vals) changed(id, v);
      dirty = true; renderEditor();
    }
  });
  command("store", () => { banks[bank][slot] = clone(draft); saveLocal(); select(bank, slot); report("Stored " + slotName()); });
  command("copy", () => { clipboard = clone(draft); report("Copied " + draft.name); });
  command("paste", () => { if (clipboard) draftFrom(clipboard); });
  command("clear", () => {
    if (!confirm("Clear local slot " + slotName() + "?")) return;
    banks[bank][slot] = null; saveLocal(); select(bank, slot); report("Cleared " + slotName());
  });
  command("init", async () => { draftFrom(init()); if (el("live").checked) await audition(); });
  for (const [operation, id] of ["randomize", "mutate"].entries()) command(id, async () => {
    const next = await sculptPatch(operation, Number(el("random-depth").value), draft);
    if (JSON.stringify(next.values) !== JSON.stringify(draft.values)) draftFrom(next);
    if (el("live").checked) await audition();
  });
  command("undo", async () => { if (undo.length) {draft = undo.pop(); dirty = true; renderEditor(); if (el("live").checked) await audition();} });
  command("compare", async () => {
    compare = compare ? null : clone(banks[bank][slot] || init());
    el("compare").setAttribute("aria-pressed", Boolean(compare));
    if (el("live").checked) await audition(compare || draft);
    renderEditor();
    report(compare ? "B · Stored sound. Toggle to return to the edit." : "A · Current edit");
  });
  command("morph", async () => {
    const choices = [];
    banks.forEach((slots, b) => slots.forEach((p, i) => {
      if (p) choices.push(option(b * patchSlots + i, `${slotName(b, i)} ${p.name}`));
    }));
    if (!choices.length) choices.push(option(bank * patchSlots + slot, "INIT"));
    el("morph-target").replaceChildren(...choices);
    el("morph-amount").value = 0;
    morph = {a: clone(draft), blend: clone(draft)};
    el("morph-controls").hidden = false;
    await morphPreview();
  });
  for (const id of ["morph-target", "morph-amount"])
    el(id).onchange = () => task(morphPreview);
  command("morph-apply", async () => {
    await morphPreview();
    draftFrom(morph.blend);
    morph = null; el("morph-controls").hidden = true;
    renderEditor();
  });
  command("morph-cancel", async () => {
    morph = null; el("morph-controls").hidden = true;
    renderEditor();
    if (el("live").checked) await audition();
  });
  command("current", async () => {
    const vals = await client.get(patchIds);
    draftFrom({...draft, values: Object.fromEntries(vals)});
    report("Read the current live sound into the editor");
  });
  command("audition", audition);
  command("json", () => download(patchName(draft.name) + ".json", JSON.stringify({format: "prism-patch", version: 1, ...draft}, null, 2), "application/json"));
  command("syx", () => download(patchName(draft.name) + ".syx", patchSysex(draft, schema)));
  command("import", async () => {
    const file = await chooseFile();
    if (file && acceptDiscard() && (!/\.(zip|prb)$/i.test(file.name) || confirm("Import slots from this file into the local banks?")))
      await importFile(file);
  });
  command("bank-zip", () => {
    const metadata = {};
    banks[bank].forEach((p, i) => {if (p) metadata[slotName(bank, i)] = {tags: p.tags, rating: p.rating, published: p.published};});
    download("gravitone-bank-" + letters[bank] + ".zip", bankZip([[bank, encodeBank(banks[bank], schema)]],
      {format: "prism-bank", version: 1, metadata}));
  });
  command("pack", () => {
    const patches = [], files = [];
    banks.forEach((slots, b) => slots.forEach((p, i) => {
      if (!p?.published) return;
      const file = "patches/" + slotName(b, i) + ".json";
      patches.push({file, name: p.name, tags: p.tags, rating: p.rating});
      files.push({name: file, data: pickMetadata(p)});
    }));
    if (!patches.length) throw new Error("Flag patches for publishing and store them in a local slot first");
    download("gravitone-published-pack.zip", zip([{name: "pack.json", data: pickMetadata({format: "prism-pack", version: 1, patches})}, ...files]));
  });
  command("read-slot", async () => {
    if (!acceptDiscard()) return;
    const remote = decodeBank(await pullBank(bank), schema);
    banks[bank][slot] = remote[slot]; saveLocal(); select(bank, slot); report("Read device slot " + slotName());
  });
  command("send-slot", async () => {
    if (!confirm("Replace device slot " + slotName() + " with the current edit?")) return;
    const remote = decodeBank(await pullBank(bank), schema);
    remote[slot] = clone(draft);
    await sendBank(bank, encodeBank(remote, schema)); report("Sent and verified device slot " + slotName());
  });
  command("clear-device-slot", async () => {
    if (!confirm("Clear device slot " + slotName() + "?")) return;
    const remote = decodeBank(await pullBank(bank), schema);
    remote[slot] = null;
    await sendBank(bank, encodeBank(remote, schema)); report("Cleared and verified device slot " + slotName());
  });
  command("read-bank", async () => {
    if (!acceptDiscard() || !confirm("Replace this local bank with the device bank?")) return;
    banks[bank] = decodeBank(await pullBank(bank), schema); saveLocal(); select(bank, 0);
    report("Read device bank " + letters[bank]);
  });
  command("send-bank", async () => {
    if (!confirm("Replace device bank " + letters[bank] + " with its stored local slots?")) return;
    await sendBank(bank, encodeBank(banks[bank], schema)); report("Sent and verified bank " + letters[bank]);
  });
  command("backup", async () => {
    const output = [];
    for (let b = 0; b < 4; b++) {
      const bytes = await pullBank(b);
      decodeBank(bytes, schema);
      output.push([b, bytes.length ? bytes : encodeBank(empty(), schema)]);
    }
    download("gravitone-device-banks.zip", bankZip(output, {format: "prism-device-banks", version: 1}));
    report("Backed up device banks A–D");
  });
  command("restore", async () => {
    const file = await chooseFile();
    if (!file) return;
    const data = decodeZipBanks(await readArchive(file));
    if (!data.length) throw new Error("The ZIP has no Gravitone banks");
    if (!confirm("Replace device banks " + data.map(x => letters[x[0]]).join(", ") + "?")) return;
    const done = [];
    try {
      for (const [b, bytes] of data) {
        await sendBank(b, bytes);
        done.push(letters[b]);
      }
      report("Restored and verified " + done.join(", "));
    } catch (e) {
      throw new Error((done.length ? "Restored " + done.join(", ") + ". " : "") + e.message);
    }
  });
  select(0, 0); disabled();
})();
