#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Time repeatable Gravitone render fixtures through fm1-base's host simulator."""
import argparse
import json
import os
from pathlib import Path
import re
from statistics import median

from test_companion import ROOT, Client, ServeLink


def count(link, field):
    line = " ".join(link.cmd(f"expect {field} 0"))
    match = re.search(r"got (\d+)", line)
    if match:
        return int(match[1])
    assert f"ok {field} == 0" in line, line
    return 0


def measure(executable, fields, patch, notes, release, single_core):
    link = ServeLink([str(executable), "--serve"])
    try:
        device = Client(link)
        link.run(700)
        if single_core:
            assert "profile_single == 1" in " ".join(link.cmd("expect profile_single 1"))
        for key, value in ({"POLY": 6, "GLOBAL_CEILING": 10, "GLOBAL_GUARD": 0} | patch).items():
            field = fields[key]
            value = field["enum"].index(value) + field["min"] if isinstance(value, str) else value
            assert device.set(field["id"], value) == value
        for note in notes:
            link.cmd(f"midi 0x64{note:02x}9009")
            link.run(15)
        link.run(200)
        cap, voices = count(link, "effective"), count(link, "voices")
        if release:
            for note in notes:
                link.cmd(f"midi 0x00{note:02x}8008")
        link.cmd("expect profile_start 1")
        link.run(200 if release else 1000)
        report = link.cmd("expect profile_end 1")
        block = next(list(map(int, row.split()[3:])) for row in report if row.startswith("M8 PERF BLOCKS"))
        stages = [list(map(int, row.split()[4:])) for row in report if row.startswith("M8 PERF LANE")]
        fast = [list(map(int, row.split()[4:])) for row in report if row.startswith("M8 PERF FAST")]
        assert len(stages) == 2
        stage_rates = [[ticks / frames if frames else 0.0 for ticks in rest] for frames, *rest in stages]
        fast_rates = [ticks / frames if frames else 0.0 for frames, ticks in fast] or [0.0, 0.0]
        return [cap, voices, *block, *stage_rates[0], *stage_rates[1], *fast_rates]
    finally:
        link.close()


def main(executable, single_core):
    os.chdir(executable.parent)
    notes = (48, 52, 55, 59, 62, 65, 69, 72)

    def triple(model):
        return {f"OSC{i}_{key}": value for i in range(1, 4)
                for key, value in (("LEVEL", 75), ("MODEL", model))}

    fixtures = {
        "sine": ({}, notes, False),
        "three-note": ({}, notes[:3], False),
        "supersaw": (triple("SUPERSAW"), notes, False),
        "formant": (triple("FORMANT"), notes, False),
        "string": (triple("STRING"), notes, False),
        "coupled": (triple("SAW") | {"FM_2_1": 60, "FM_3_2": 45, "F2_MODEL": 3, "FILTER_ROUTE": 7}, notes, False),
        "global-fx": ({"F3_ENABLE": 1, "DIST_TYPE": 4, "DIST_INTENSITY": 40, "REVERB_MIX": 45}, notes, False),
        "release": ({"RELEASE": 20}, notes, True),
    }
    schema = json.loads((ROOT / "web/params.json").read_text())["parameters"]
    fields = {param["key"]: param for param in schema}
    print("Fixture: cap/notes, sample blocks, control/setup/lane0/lane1/join/output/total ticks per block;")
    print("         oscillator/filter/amp ticks per sampled voice-frame by lane; RAM kernel ticks per voice-frame")
    for name, (patch, keys, release) in fixtures.items():
        runs = (measure(executable, fields, patch, keys, release, single_core) for _ in range(5))
        values = [round(median(series), 2) for series in zip(*runs)]
        print(f"{name}: {values[:10]}; {values[10:13]} {values[13:16]}; {values[16:]}")


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("executable", type=Path)
    cli.add_argument("--single-core", action="store_true", help="switch off the simulated worker on M8")
    args = cli.parse_args()
    main(args.executable.resolve(), args.single_core)
