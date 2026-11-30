#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Exercise firmware parameters over the platform's real SysEx protocol."""
import json
import os
from pathlib import Path
import struct
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "third_party/fm1-base/tools"))
from fm1_companion import Client, ServeLink


def main(executable):
    os.chdir(executable.parent)
    link = ServeLink([str(executable), "--serve"])
    try:
        device = Client(link)
        link.run(800)
        info = device.hello()
        schema = json.loads((ROOT / "web/params.json").read_text())["parameters"]
        assert info["name"] == "Gravitone" and info["params"] == len(schema)
        assert info["files"] == 5
        params = device.params()
        assert len(params) == len(schema)
        for expected, got in zip(schema, params):
            for key in ("id", "name", "min", "max", "default", "group", "unit"):
                assert expected[key] == got[key], (key, expected, got)
            assert expected["enum"] == got["labels"]
        values = device.get([p["id"] for p in schema])
        assert values == {p["id"]: 8 if p["key"] == "POLY" else p["default"] for p in schema}
        level = next(p for p in schema if p["key"] == "LEVEL")
        pid = level["id"]
        assert device.set(pid, 5000) == level["max"]
        assert device.set(pid, -5000) == level["min"]
        link.cmd("buttons 128")
        link.run(100)
        link.cmd("buttons 0")
        link.run(100)
        settings = device.files()[0]
        assert settings["flags"] == 1 and settings["name"] == "settings"
        raw = device.read(settings["index"])
        assert raw[:4] == b"PRS0"
        assert dict(struct.iter_unpack("<Hh", raw[4:]))[pid] == level["min"]
        print(f"Companion: {len(schema)} schema entries, defaults, clamping and saved settings readback")
        fields = {p["key"]: p for p in schema}
        assert device.set(fields["GLOBAL_GUARD"]["id"], 0) == 0
        device.set(fields["POLY"]["id"], 8)
        for osc in range(1, 4):
            device.set(fields[f"OSC{osc}_LEVEL"]["id"], 100)
        for name, expected in (("SUPERSAW", 5), ("FORMANT", 5), ("STRING", 4)):
            for osc in range(1, 4):
                model = fields[f"OSC{osc}_MODEL"]
                device.set(model["id"], model["enum"].index(name) + model["min"])
            link.run(100)
            assert any(f"effective == {expected}" in line for line in link.cmd(f"expect effective {expected}"))
        print("Companion edits apply the raised Supersaw, Formant and String caps")
        changes = {"FILTER_ROUTE": 7, "F2_MODEL": 3, "F3_ENABLE": 1, "DIST_TYPE": 4,
                   "DIST_INTENSITY": 40, "FM_2_1": -75, "FM_TYPE_2_1": 1, "ENV5_TRIGGER": 2}
        updated = {fields[key]["id"]: value for key, value in changes.items()}
        for key, value in updated.items():
            assert device.set(key, value) == value
        assert device.get(list(updated)) == updated
        link.cmd("buttons 128")
        link.run(100)
        link.cmd("buttons 0")
        link.run(100)
        saved = dict(struct.iter_unpack("<Hh", device.read(settings["index"])[4:]))
        assert {key: saved[key] for key in updated} == updated
        assert device.set(fields["MOD1_DEST"]["id"], 1023) == 0
        for key, value in {"CUTOFF": 20, "MOD1_DEST": fields["CUTOFF"]["id"], "MOD1_SRC": 24,
                           "MOD1_AMT": 40, "MAC1_1_DEST": fields["CUTOFF"]["id"],
                           "MAC1_1_AMT": 30, "MACRO1": 100}.items():
            assert device.set(fields[key]["id"], value) == value
        link.run(100)
        for field, expected in (("mod_routes", 2), ("mod_cutoff", 90)):
            assert any(f"{field} == {expected}" in line for line in link.cmd(f"expect {field} {expected}"))
        assert device.get([fields["CUTOFF"]["id"]])[fields["CUTOFF"]["id"]] == 20
        for key, value in {"MOD1_SRC": 1, "MOD1_VIA": 14, "SHAPE": 2, "DEPTH": 100,
                           "RATE": 0, "MAC1_1_AMT": 0}.items():
            assert device.set(fields[key]["id"], value) == value
        link.cmd("midi USB B0 01 40")
        link.run(100)
        assert any("mod_cutoff == 40" in line for line in link.cmd("expect mod_cutoff 40"))
        print("M4 companion matrix, LFO via mod wheel, and macro routing preserve base values")
        for key, value in {"DELAY_MIX": 60, "DELAY_CLOCK": 1, "DELAY_DIV": 0,
                           "MOD_TEMPO": 80}.items():
            assert device.set(fields[key]["id"], value) == value
        link.run(100)
        assert any("fx_mask == 4" in line for line in link.cmd("expect fx_mask 4"))
        assert any("delay_ms == 550" in line for line in link.cmd("expect delay_ms 550"))
        print("M5 delay follows internal tempo and clamps synchronized times to the available pool")
        print("M3 routing, distortion, matrix and ENV5 settings round-trip over companion")
    finally:
        link.close()


if __name__ == "__main__":
    main(Path(sys.argv[1]).resolve())
