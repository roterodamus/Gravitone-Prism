# SPDX-License-Identifier: GPL-3.0-only
from concurrent.futures import ThreadPoolExecutor
import json
import wave
import numpy as np
import audition_bank_c as sim

import sys
base = sim.ROOT / (sys.argv[1] if len(sys.argv)>1 else "build/bank-b")
exe = sim.ROOT / "firmware/build/host/gravitone prism_host"
patches = json.loads((base / "patches.json").read_text())


def record(cc, velocity=96):
    folder = base / (str(cc) if velocity == 96 else f"velocity-{velocity}")
    folder.mkdir(exist_ok=True)
    bank = (base / "bank-B.prb").read_bytes()
    script = ["wait 800", *sim.usb_frames(exe, bank, "B"), "wait 100", "listen",
              "turn PRESET 1", "wait 30", "tap OCT+", "wait 30", "expect preset_bank 1"]
    for i, p in enumerate(patches):
        if i:
            script.extend(["turn PRESET 1", "wait 45"])
        notes = [36] if p["family"] in ("Bass", "Percussion") else [60, 67, 72]
        script.extend([f"expect patch_slot {128+i}", "said "+p["name"], sim.midi(176,1,cc),
                       "wait 40", f"usbwav {i}.wav", *[sim.midi(144,k,velocity) for k in notes],
                       "wait 1600", *[sim.midi(128,k) for k in notes], "wait 240",
                       "usbwavstop", sim.midi(176,120), "wait 250"])
    fixture = folder / "test.txt"
    fixture.write_text("\n".join(script)+"\n")
    with (folder / "log").open("w") as log:
        sim.subprocess.run([exe,fixture,folder],cwd=folder,stdout=log,stderr=-2,check=True)


with ThreadPoolExecutor(2) as pool:
    list(pool.map(record, [0,127]))
for i,p in enumerate(patches):
    clips = []
    for cc in (0,127):
        with wave.open(str(base / str(cc) / f"{i}.wav")) as f:
            clips.append(np.frombuffer(f.readframes(f.getnframes()),"<i2")/32768.)
    a,b = clips
    assert len(a)==len(b)
    assert min(np.std(a), np.std(b)) > .004 and np.max(np.abs(clips)) < .93, p["slot"]
    assert max(abs(c.mean()) for c in clips) < .02 and np.std(a-b) > .001, p["slot"]
    print(p["slot"],p["name"],*(round(float(x),6) for x in
          [min(np.std(a),np.std(b)),np.max(np.abs(clips)),max(abs(c.mean()) for c in clips),np.std(a-b)]))

if base.name == "classic-fm":
    for velocity in (45, 120):
        record(0, velocity)
    for i, patch in enumerate(patches):
        levels = []
        for velocity in (45, 120):
            with wave.open(str(base / f"velocity-{velocity}" / f"{i}.wav")) as f:
                samples = np.frombuffer(f.readframes(13230), "<i2") / 32768.
                assert np.max(np.abs(samples)) < .93
                levels.append(np.std(samples))
        assert levels[1] > levels[0], (patch["name"], levels)
