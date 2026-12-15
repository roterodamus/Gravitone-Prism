#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Brief, opt-in FM-1 dry-ramp regression. Restores live parameters on exit."""
import argparse
import json
import re
import subprocess
import time

import mido

from fm1_companion import Client
from fm1_remote import LG
from fm1ports import connect
from test_companion import ROOT


class DeviceLink:
    def __init__(self, port):
        self.input, self.output, _ = connect(port, mido=mido)

    def send(self, data):
        self.output.send(mido.Message.from_bytes(data))
        return True

    def read(self, timeout):
        until = time.monotonic() + timeout
        while time.monotonic() < until:
            packet = self.input.poll()
            if packet is not None and packet.type == "sysex":
                return bytes(packet.bytes())
            time.sleep(0.002)
        return None

    def report(self):
        while self.input.poll() is not None:
            pass
        self.send(bytes([240, *LG, 247]))
        rows = []
        until = time.monotonic() + 3
        while time.monotonic() < until:
            packet = self.read(until - time.monotonic())
            if packet is None:
                break
            if packet[1:4] != bytes(LG):
                continue
            row = packet[4:-1].decode("ascii")
            if row == "end":
                return rows
            rows.append(row)
        raise RuntimeError("Incomplete FM-1 diagnostic")

    def mute(self):
        self.send(bytes([0xB1, 120, 0]))
        time.sleep(0.12)

    def note(self, number):
        self.send(bytes([0x91, number, 100]))


def fields_from_repo():
    return {f["key"]: f for f in json.loads((ROOT / "web/params.json").read_text())["parameters"]}


def diagnostic_fields(rows, label):
    row = next(row for row in rows if row.startswith(label))
    return tuple(map(int, re.findall(r"\d+", row[len(label):])))


def set_values(client, state, target):
    for key, value in target.items():
        if state[key] != value:
            actual = client.set(key, value)
            if actual != value:
                raise RuntimeError(f"Parameter {key} read back {actual}, expected {value}")
            state[key] = actual


def check(link, client, fields, state, inline):
    defaults = {k: f["default"] for k, f in fields.items() if not k.startswith(("GLOBAL_", "CHORD_"))}
    settings = defaults | dict(POLY=8, GLOBAL_CEILING=1, GLOBAL_GUARD=1,
                               GLOBAL_RATE=0, GLOBAL_QUALITY=0, GLOBAL_CPU2_FX=int(not inline),
                               GLOBAL_MIDI_CH=2, GLOBAL_TUNE=0, GLOBAL_TRANSPOSE=0)
    for name in ("INIT", "Three oscillators"):
        patch = settings.copy()
        if name != "INIT":
            patch.update(CUTOFF=83, RESONANCE=75, DRIVE=25, SUSTAIN=100)
            for k, model in enumerate(("SAW", "TRI", "PULSE"), 1):
                key = f"OSC{k}_MODEL"
                field = fields[key]
                patch[key] = field["min"] + field["enum"].index(model)
                patch[f"OSC{k}_LEVEL"] = 45
        link.mute()
        model_key = fields["OSC1_MODEL"]["id"]
        set_values(client, state, {model_key: 1 if name == "INIT" else 0})
        set_values(client, state, {fields[k]["id"]: value for k, value in patch.items()})
        before = diagnostic_fields(link.report(), "M5 CORE2 ")

        def checkpoint(voices):
            time.sleep(0.25)
            rows = link.report()
            active = diagnostic_fields(rows, "M85 NOTES ")
            counters = diagnostic_fields(rows, "M5 CORE2 ")
            peak = diagnostic_fields(rows, "M81 ATTACK PEAK ")[0]
            print(name, "notes/copies", active, "attack ticks", peak, "core/fail/xrun", counters, flush=True)
            if active != (voices, voices) or counters != before or counters[0] != 1:
                raise RuntimeError(f"{name} failed the {voices}-voice deadline or load check")

        for note in range(48, 56):
            link.note(note)
            time.sleep(0.025)
            if note >= 54:
                checkpoint(note - 47)
        for note in range(60, 68):
            link.note(note)
        checkpoint(8)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", default="Gravitone")
    parser.add_argument("--audio-device", default="hw:CARD=Prism,DEV=0")
    parser.add_argument("--inline", action="store_true")
    args = parser.parse_args()
    link = DeviceLink(args.port)
    client = Client(link)
    fields = fields_from_repo()
    original = client.get([f["id"] for f in fields.values()])
    state = original.copy()
    audio = subprocess.Popen(["arecord", "-q", "-D", args.audio_device,
                              "-t", "raw", "-f", "S16_LE", "-c", "2", "-r", "44100", "/dev/null"])
    try:
        time.sleep(0.2)
        if audio.poll() is not None:
            raise RuntimeError("USB audio capture could not open")
        check(link, client, fields, state, args.inline)
    finally:
        audio.terminate()
        audio.wait()
        link.mute()
        set_values(client, state, original)
        if client.get(original.keys()) != original:
            raise RuntimeError("Could not verify the restored live parameters")


if __name__ == "__main__":
    main()
