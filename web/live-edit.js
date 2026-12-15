// SPDX-License-Identifier: GPL-3.0-only
// Keep one write in flight and retain the newest unsent value for each control.
function liveEdits(report) {
  const pending = new Map();
  let active, draining;
  async function drain() {
    while (pending.size) {
      const [id, edit] = pending.entries().next().value;
      pending.delete(id);
      active = id;
      try {
        const applied = await edit.send();
        if (!pending.has(id)) edit.accept(applied);
      } catch (error) {
        report(error.message || String(error));
      }
    }
    active = draining = undefined;
  }
  return {
    write(id, send, accept) {
      pending.set(id, {send, accept});
      draining ??= Promise.resolve().then(drain);
    },
    owns: id => active === id || pending.has(id),
    flush: () => draining
  };
}

function bindRange(slider, number, edit) {
  let editing = false;
  slider.oninput = () => {
    number.value = slider.value;
    if (edit(slider.value, !editing)) editing = true;
  };
  slider.onchange = () => {
    slider.oninput();
    editing = false;
  };
  slider.onblur = slider.onpointercancel = () => { editing = false; };
}
