#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Run matched M8.9 A/B profiles using existing bank backups and the host simulator."""
import argparse
from contextlib import chdir
import json
from pathlib import Path
from statistics import median
import struct
import tempfile
import zlib

from profile_m8 import count
from test_companion import ROOT, Client, ServeLink

HEADER = struct.Struct("<4sHH128H")
FX_SWITCHES = ("F3_ENABLE", "DIST_INTENSITY", "CHORUS_MIX", "PHASER_MIX", "DELAY_MIX",
               "REVERB_MIX", "COMP_ON")


def load_patches(directory, fields):
    ids = {field["id"]: key for key, field in fields.items()}
    for bank in "ABCD":
        path = directory / f"pre-benchmark-bank-{bank}.bin"
        data = path.read_bytes()
        if not data:
            continue
        magic, version, size, *sizes = HEADER.unpack_from(data)
        if (magic, version, size) != (b"PRB1", 1, 128) or HEADER.size + sum(sizes) != len(data):
            raise ValueError(f"invalid bank header or size in {path}")
        offset = HEADER.size
        for slot, length in enumerate(sizes, 1):
            if not length:
                continue
            block = data[offset:offset + length]
            offset += length
            if block[:4] != b"PRP1" or zlib.crc32(block[:-4]) != int.from_bytes(block[-4:], "little"):
                raise ValueError(f"invalid patch checksum in {path} slot {slot}")
            patch = {}
            for field, value in struct.iter_unpack("<Hh", block[28:-4]):
                key = ids.get(field, "")
                if key and not key.startswith("GLOBAL_"):
                    patch[key] = value
            yield f"{bank}{slot:03}", patch


def report_value(rows, label):
    return next(row[len(label):] for row in rows if row.startswith(label))


def profile(executable, fields, patch, notes, guard, setting, half, single_core):
    with tempfile.TemporaryDirectory(prefix="gravitone-m89-host-") as folder:
        with chdir(folder):
            link = ServeLink([str(executable), "--serve"])
        try:
            device = Client(link)
            link.run(700)
            if single_core:
                link.cmd("expect profile_single 1")
            settings = patch | {"POLY": 6, "GLOBAL_CEILING": 10, "GLOBAL_RATE": half,
                                "GLOBAL_QUALITY": 0, "GLOBAL_GUARD": guard, "GLOBAL_GLOW": setting}
            for key, value in settings.items():
                field = fields[key]
                assert device.set(field["id"], value) == value, key
            link.run(100)
            for note in range(53, 53 + notes):
                link.cmd(f"midi 0x64{note:02x}9009")
            link.run(200)
            link.cmd("expect profile_start 1")
            link.run(1100)
            rows = link.cmd("expect profile_end 1")
            lanes = report_value(rows, "M8 PERF BLOCKS ").split()
            coverage = report_value(rows, "M89 COVERAGE ").split()
            peaks = [report_value(rows, f"M81 {stage} PEAK ") for stage in ("ATTACK", "STEADY")]
            result = [count(link, "effective"), *map(int, coverage), *map(int, lanes[1:]), *map(int, peaks)]
            return result, report_value(rows, "M89 CAP ")
        finally:
            link.close()


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("executable", type=Path)
    cli.add_argument("banks", type=Path, help="directory containing pre-benchmark-bank-[A-D].bin")
    cli.add_argument("--slots", nargs="+")
    cli.add_argument("--settings", nargs="+", type=int, default=[64, 79], help="trial LED DIM values")
    cli.add_argument("--notes", nargs="+", type=int, default=[6])
    cli.add_argument("--runs", type=int, default=3)
    cli.add_argument("--half", action="store_true")
    cli.add_argument("--single-core", action="store_true")
    cli.add_argument("--fx", action="store_true", help="also profile the patch with each active FX bypassed in turn")
    args = cli.parse_args()
    executable = args.executable.resolve()
    schema = json.loads((ROOT / "web/params.json").read_text())["parameters"]
    fields = {field["key"]: field for field in schema}
    print("slot\tbypass\tguard\trequest\tdim\tcap\tnotes\tcopies\tkernel\tgeneral\tcontrol\tsetup\tmain\tworker"
          "\tjoin\toutput\ttotal\tattack_peak\tsteady_peak\treason", flush=True)
    for slot, patch in load_patches(args.banks, fields):
        if args.slots and slot not in args.slots:
            continue
        bypasses = [key for key in FX_SWITCHES if patch.get(key, 0)] if args.fx else []
        for bypass in ["-", *bypasses]:
            changes = patch | ({bypass: 0} if bypass != "-" else {})
            for guard in (0, 1):
                for notes in args.notes:
                    samples = {setting: [] for setting in args.settings}
                    for _ in range(args.runs):
                        for setting in args.settings:
                            samples[setting].append(profile(executable, fields, changes, notes, guard,
                                                            setting, args.half, args.single_core))
                    for setting, runs in samples.items():
                        values = [round(median(series)) for series in zip(*(run[0] for run in runs))]
                        print(slot, bypass, ("Safe", "Unsafe")[guard], notes, setting, *values,
                              runs[-1][1], sep="\t", flush=True)


if __name__ == "__main__":
    main()
