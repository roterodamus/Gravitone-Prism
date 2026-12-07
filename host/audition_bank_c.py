#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Load a complete patch bank into the simulator, recall every slot and record musical MIDI phrases."""
from array import array
from html import escape
import json
from pathlib import Path
import math
import struct
import subprocess
import sys
import wave

from test_companion import ROOT
from fm1_companion import Client, INST, PARAMS, PQ_SET, ServeLink


def usb_frames(executable, bank, bank_letter="C"):
    replay = []
    link = ServeLink([str(executable), "--serve"])
    send = link.send
    def capture(frame):
        replay.extend(["sysex " + frame.hex(), "wait 18"])
        return send(frame)
    try:
        link.run(800)
        client = Client(link)
        slot = client.index_of(f"bank-{bank_letter}")["index"]
        link.send = capture
        client.write(slot, bank, chunk=336)
        link.send = send
        assert client.read(slot) == bank
        return replay
    finally:
        link.close()


def midi(status, a=0, b=0):
    return f"midi USB {status:02x} {a:02x} {b:02x}"


def phrase(p):
    family = p["family"].removeprefix("Macro ").removeprefix("Matrix ")
    if family == "Sequence":
        family = "Arp"
    events = []
    def on(note, velocity):
        events.append(midi(0x90, note, velocity))
    def off(note):
        events.append(midi(0x80, note))
    def wait(ms):
        events.append(f"wait {ms}")
    if family in ("Bass", "Lead"):
        notes = (36, 36, 43, 41, 46, 43, 36) if family == "Bass" else (64, 67, 69, 71, 72, 69, 67)
        for i, note in enumerate(notes):
            if i == 2:
                events.append(midi(0xB0, 1, 84))
                events.append(midi(0xD0, 70))
            on(note, [87, 100, 94, 103, 91, 82, 94][i])
            if i and i % 2 == 0:
                off(notes[i - 1])
            wait(204 if family == "Bass" else 267)
            if i % 2 == 0 or i == len(notes) - 1:
                off(note)
                wait(40)
        wait(665)
    elif family == "Pluck":
        for i, note in enumerate((55, 62, 65, 69, 67, 62, 72)):
            on(note, 78 + (i % 3) * 11)
            wait(154)
            off(note)
            wait(100)
        wait(840)
    elif family == "Arp":
        if p["slot"] == "C055":
            events.append(midi(0xFA))
        for note in (48, 55, 60, 63):
            on(note, 90)
            wait(13)
        if p["slot"] == "C055":
            for _ in range(111):
                events.append(midi(0xF8))
                wait(22)
            events.append(midi(0xFC))
        else:
            wait(2430)
        for note in (48, 55, 60, 63):
            off(note)
        wait(700)
    elif family == "Percussion and FX" and (p["slot"] <= "C060" or "note" in p or p["slot"].startswith("D") and p["slot"] not in ("D092", "D093")):
        pitch = p.get("note", {"C057":36, "C058":50, "C059":69, "C060":43, "D088":36, "D091":45}.get(p["slot"], 43))
        for i in range(5):
            on(pitch + (3 if i == 3 else 0), (93,76,106,84,108)[i])
            wait(140)
            off(pitch + (3 if i == 3 else 0))
            wait(150 if i != 3 else 92)
        wait(720)
    else:
        notes = (50, 57, 60, 64) if family == "Keys" else (48, 55, 62)
        for i, note in enumerate(notes):
            on(note, 83 + i * 6)
            wait(103 if family == "Keys" else 48)
        wait(720 if family == "Keys" else 2080)
        for note in notes:
            off(note)
        wait(940 if family == "Keys" else 1460)
    return events


def render(folder, executable, bank_letter="C", filename=None):
    patches = json.loads((folder / "patches.json").read_text())
    bank = (folder / (filename or f"bank-{bank_letter}.prb")).read_bytes()
    bank_number = "ABCD".index(bank_letter)
    clips = folder / "audition"
    clips.mkdir(exist_ok=True)
    fixture = folder / "audition-host.txt"
    script = ["wait 800", *usb_frames(executable, bank, bank_letter), "wait 100", "listen", "turn PRESET 1",
              "wait 30", *(["tap OCT+", "wait 30"] * bank_number), f"expect preset_bank {bank_number}"]
    fields = {p["key"]: p["id"] for p in json.loads((ROOT / "web/params.json").read_text())["parameters"]}
    quiet = [midi(0xB0, 120), midi(0xB0, 1), midi(0xD0), "wait 210"]
    for i, patch in enumerate(patches):
        if i:
            script.extend(["turn PRESET 1", "wait 45"])
        slot = patch["slot"]
        script.extend([f"expect patch_slot {128 * bank_number + i}", f"said {patch['name']}",
                       f"usbwav audition/{slot}.wav", *phrase(patch), "usbwavstop",
                       *quiet])
        if "routes" in patch:
            script.append(f"expect mod_routes {patch['routes']}")
        if "macros" in patch:
            values = patch["values"]
            matrix = sum(bool(values.get(str(fields[f"MOD{route}_SRC"])) and
                              values.get(str(fields[f"MOD{route}_AMT"]))) for route in range(1, 11))
            routes = sum(map(len, patch["assignments"]))
            script.append(f"expect mod_routes {routes + matrix}")
            for knob, position in enumerate((70, 65, 55, 60), 1):
                frame = INST.frame(PARAMS, struct.pack("<BHi", PQ_SET, fields[f"MACRO{knob}"], position))
                script.extend(["sysex " + frame.hex(), "wait 18"])
            script.extend([f"usbwav audition/{slot}-macros.wav", *phrase(patch), "usbwavstop", *quiet])
    fixture.write_text("\n".join(script) + "\n")
    with (folder / "audition-host.log").open("w") as log:
        subprocess.run([executable, fixture, folder], cwd=folder, stdout=log, stderr=subprocess.STDOUT, check=True)
    measurements = []
    for patch in patches:
        with wave.open(str(clips / f"{patch['slot']}.wav")) as track:
            assert track.getparams()[:3] == (2, 2, 44100)
            pcm = array("h", track.readframes(track.getnframes()))
        if sys.byteorder != "little":
            pcm.byteswap()
        peak = max(map(abs, pcm)) / 32768
        rms = math.sqrt(sum(x * x for x in pcm) / len(pcm)) / 32768
        row = dict(slot=patch["slot"], name=patch["name"], peak=round(peak, 4), rms=round(rms, 4))
        if "macros" in patch:
            with wave.open(str(clips / f"{patch['slot']}-macros.wav")) as track:
                turned = array("h", track.readframes(track.getnframes()))
            if sys.byteorder != "little":
                turned.byteswap()
            assert abs(len(turned) - len(pcm)) <= 512
            assert max(map(abs, turned)) < .94 * 32768
            assert sum(x*x for x in turned) > 1024 and sum(x != y for x, y in zip(turned, pcm)) > 1000
        measurements.append(row)
        print(*row.values())
    (folder / "audition-levels.json").write_text(json.dumps(measurements, indent=2) + "\n")
    assert all(x["rms"] > .004 and x["peak"] < .94 for x in measurements), [
        x for x in measurements if x["rms"] <= .004 or x["peak"] >= .94]

    cards = []
    last_family = None
    for patch in patches:
        slot, name, family = (patch[key] for key in ("slot", "name", "family"))
        cue = patch.get("cue", patch.get("sound", ""))
        if family != last_family:
            cards.append(f"<h2>{escape(family)}</h2>")
            last_family = family
        caption = f"{slot} {name}"
        changed = ""
        if "macros" in patch:
            changed = (f'<p>Macros turned up</p><audio controls preload="none" aria-label="{escape(caption)} with macros" '
                       f'src="audition/{slot}-macros.wav"></audio>')
        cards.append(f'<section><h3>{escape(caption)}</h3><p>{escape(cue)}</p>'
                     f'<audio controls preload="none" aria-label="{escape(caption)}" src="audition/{slot}.wav"></audio>'
                     + changed + "</section>")
    page = ['<!doctype html><meta charset="utf-8"><meta name="viewport" content="width=device-width">',
            f'<title>Gravitone Bank {bank_letter} Auditions</title>',
            '<style>body{color-scheme:dark;max-width:48rem;margin:2rem auto;padding:0 1rem;'
            'font:1rem/1.5 system-ui}h2{border-top:1px solid;padding-top:1rem}h3{margin-bottom:0}p{margin-top:.25rem}'
            'audio{width:min(100%,26rem)}</style>',
            f'<h1>Gravitone Bank {bank_letter} Auditions</h1>',
            f'<p>All {len(patches)} patches were recorded from the firmware simulator after recalling them from Bank {bank_letter}.</p>',
            *cards]
    (folder / "auditions.html").write_text("\n".join(page) + "\n")


if __name__ == "__main__":
    render(Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve(), *sys.argv[3:])
