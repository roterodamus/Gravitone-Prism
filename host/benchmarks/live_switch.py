# SPDX-License-Identifier: GPL-3.0-only
"""Opt-in FM-1 benchmark. Start on a saved Bank A slot with volume low.

Use PYTHONPATH=host:third_party/fm1-base/tools and a Python with mido and
python-rtmidi. Keep USB audio capture open separately throughout comparisons.
Indices are zero based. Live parameters are restored, never written to flash.
"""
import argparse
import json
import time
from fm1_remote import LC
from test_companion import ROOT
from fm1_companion import Client
from test_device_deadline import (DeviceLink, diagnostic_fields as numbers,
                                  fields_from_repo, set_values)


HEAVY = (4, 36, 43, 44, 59, 63, 64, 65)


def run(bank, unsafe, repeats, fresh, burst, heavy_only=False):
    link = DeviceLink("Gravitone")
    client = Client(link)
    if client.hello()["identity"] != "FM-1_848800":
        raise RuntimeError("Unexpected device")
    file = next(f for f in client.files() if f["name"] == "bank-A")
    if client.read(file["index"]) != (ROOT / "patches/factory/bank-A.prb").read_bytes():
        raise RuntimeError("Benchmark requires the factory Bank A")
    ids = {k: v["id"] for k, v in fields_from_repo().items()}
    original = client.get(ids.values())

    def slot(rows):
        name = next(r.split()[-1] for r in rows if r.startswith("M87 SLOT "))
        if not name.startswith("A"):
            raise RuntimeError(name)
        return int(name[1:]) - 1

    start = current = slot(link.report())

    delay = .075

    def turn(delta):
        link.send(bytes([240, *LC, 3, 2, 64 + delta, 247]))
        time.sleep(delay)

    def select(index):
        nonlocal current
        while current != index:
            step = max(-63, min(63, index - current))
            turn(step)
            current += step

    def record(before, after, count, source, **details):
        if slot(after) != current:
            raise RuntimeError((current, slot(after)))
        a, b = [numbers(r, "M5 CORE2 ") for r in (before, after)]
        if numbers(after, "M5 CLK KHZ ")[0] != 360000 or not b[0] or b[1] != a[1]:
            raise RuntimeError("Expected 360 MHz and a healthy second core")
        print(json.dumps(dict(**details, source=source, slot=current, prior=numbers(before, "M85 NOTES "), request=count,
                              xruns=b[2]-a[2], voices=numbers(after, "M85 NOTES "),
                              peak=max(numbers(after, "M81 "+p+" PEAK ")[0]
                                       for p in ("ATTACK", "STEADY")),
                              transition=[int(t) for row in after if row.startswith(("PATCH EARLY ", "PATCH LATE "))
                                          for t in row.split()[2:]],
                              ticks=numbers(after, "M81 TOTAL ")[0])), flush=True)

    try:
        settings = dict(GLOBAL_MIDI_CH=2, GLOBAL_GUARD=int(unsafe), GLOBAL_RATE=0,
                        GLOBAL_QUALITY=0, GLOBAL_CEILING=10 if fresh else 1, GLOBAL_CPU2_FX=1,
                        GLOBAL_FX_PERF=0, GLOBAL_PM_PERF=0, GLOBAL_ADAA=1, GLOBAL_MPE=0)
        set_values(client, original.copy(), {ids[k]: v for k, v in settings.items()})
        turn(1 if not heavy_only else min((i - start for i in HEAVY if i != start), key=abs))
        current = slot(link.report())
        if heavy_only:
            if client.get([ids["GLOBAL_GUARD"]])[ids["GLOBAL_GUARD"]] != 1:
                raise RuntimeError("Unsafe mode required")
            for rep in range(repeats):
                for pos, index in enumerate(HEAVY):
                    link.mute()
                    if current == index:
                        select(HEAVY[pos - 1])
                    select(index)
                    client.set(ids["POLY"], 6)
                    time.sleep(.10)
                    before = link.report()
                    for n in range(53, 59):
                        link.note(n)
                        time.sleep(.022)
                    time.sleep(.45)
                    held = link.report()
                    record(before, held, 6, None, kind="attack", rep=rep)
                    select(HEAVY[(pos + 1 + rep % 7) % len(HEAVY)])
                    time.sleep(.15)
                    record(held, link.report(), 6, index, kind="switch", rep=rep)
                    for n in range(53, 59):
                        link.send(bytes([0x81, n, 0]))
                for count in (4, 6, 8):
                    link.mute()
                    select(HEAVY[0])
                    for n in range(53, 53 + count):
                        link.note(n)
                        time.sleep(.022)
                    time.sleep(.23)
                    before = link.report()
                    if rep % 2:
                        for n in range(53, 53 + count):
                            link.send(bytes([0x81, n, 0]))
                    delay = (.05, .075, .12)[rep % 3]
                    for target in HEAVY[1:]:
                        select(target)
                    time.sleep(.15)
                    record(before, link.report(), count, HEAVY[0], kind="burst",
                           rep=rep, released=bool(rep % 2), interval=delay)
                    delay = .075
                    for n in range(53, 53 + count):
                        link.send(bytes([0x81, n, 0]))
            return
        if current != start:
            select(start)
        for repeat in range(repeats):
            heavy = HEAVY
            for i in (range(66) if bank else heavy if fresh else (3, 4, 6, 8)):
                link.mute()
                select(i if bank else 66 if fresh or burst else 5)
                if bank:
                    client.set(ids["POLY"], 6)
                count = 6 if bank or fresh else i
                time.sleep(.12)
                before = link.report()
                for n in range(53, 53 + count):
                    link.note(n)
                    time.sleep(.022)
                time.sleep(1 if bank else .24)
                after = link.report()
                if burst:
                    # No diagnostic round trips between these encoder events.
                    if repeat % 2:
                        for n in range(53, 53 + count):
                            link.send(bytes([0x81, n, 0]))
                    for target in (65, 64, 63, 64, 65, 64, 63, 62, 63):
                        select(target)
                    time.sleep(.25)
                    record(after, link.report(), count, 66)
                elif bank:
                    record(before, after, count, None)
                else:
                    for target in ((i,) if fresh else (*heavy, 5)):
                        source = current
                        select(target)
                        if repeat % 2 == 0:
                            time.sleep(.18)
                        end = link.report()
                        record(after, end, count, source)
                        after = end
                for n in range(53, 53 + count):
                    link.send(bytes([0x81, n, 0]))
    finally:
        link.mute()
        current = slot(link.report())
        select(start)
        for key in (64, 0):
            link.send(bytes([240, *LC, 1, key, 0, 247]))
            time.sleep(.09)
        set_values(client, client.get(original), original)
        if client.get(original) != original or slot(link.report()) != start:
            raise RuntimeError("Restore failed")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--heavy-only", action="store_true", help="Unsafe only, eight direct preset targets")
    mode.add_argument("--bank", action="store_true")
    mode.add_argument("--fresh", action="store_true", help="Hold six INIT notes before each heavy preset")
    mode.add_argument("--burst", action="store_true", help="Rapid turns, alternating held and released chords")
    parser.add_argument("--unsafe", action="store_true")
    parser.add_argument("--repeats", type=int, default=1)
    args = parser.parse_args()
    if args.heavy_only:
        args.unsafe = True
    run(**vars(args))
