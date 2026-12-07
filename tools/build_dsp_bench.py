#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Build an app-slot-only diagnostic package alongside the production build."""
import argparse
import math
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
BASE = ROOT / "third_party/fm1-base"
OUTPUT = ROOT / "build/gravitone-dsp-bench"


def float_table(name, values):
    return f"static const float {name}[] = {{\n" + "\n".join(
        "    " + ", ".join(f"{x:.9e}f" for x in values[i:i + 8]) + ","
        for i in range(0, len(values), 8)) + "\n};\n"


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--primitives", action="store_true", help="build the integer and denormal benchmark")
    cli.add_argument("--trial", action="store_true", help="build the live A/B comparison app")
    cli.add_argument("--m84", action="store_true", help="build the M8.4 live A/B comparison app")
    cli.add_argument("--m89", action="store_true", help="build the M8.9 live A/B comparison app")
    cli.add_argument("--fx", action="store_true", help="build the FX A/B app")
    cli.add_argument("--fx2", action="store_true", help="build the FX plumbing and replacement diagnostics")
    cli.add_argument("--host", action="store_true", help="build the M8.9 host simulator")
    args = cli.parse_args()
    if args.host and not (args.m89 or args.fx or args.fx2):
        cli.error("--host requires --m89, --fx or --fx2")
    if args.m89 and (args.trial or args.m84):
        cli.error("--m89 selects a separate trial build")
    if args.fx and (args.trial or args.m84 or args.m89):
        cli.error("--fx selects a separate trial build")
    trial = args.trial or args.m84 or args.m89 or args.fx or args.fx2
    flag = "PRISM_TRIAL" if trial else "PRISM_BENCH"
    identity = "FM-1_8498" if trial else "FM-1_8499"
    version = "DSP TRIAL" if trial else "DSP BENCH"
    if args.m84:
        flag, identity, version = "PRISM_M84_TRIAL", "FM-1_8497", "M84 TRIAL"
    if args.m89:
        flag, identity, version = "PRISM_M89_TRIAL", "FM-1_8496", "M89 TRIAL"
    if args.fx:
        flag, identity, version = "PRISM_FX_TRIAL", "FM-1_8495", "FX TRIAL"
    if args.fx2:
        if args.trial or args.m84 or args.m89 or args.fx:
            cli.error("--fx2 selects a separate trial build")
        flag, identity, version = "PRISM_FX2_TRIAL", "FM-1_8494", "FX2 TRIAL"
    if args.primitives:
        if trial or args.host:
            cli.error("--primitives selects a separate device image")
        identity, version = "FM-1_8488", "INT BENCH"
    for tool in ("gen_splash.py", "gen_panel_fonts.py"):
        subprocess.run([sys.executable, ROOT / "tools" / tool], check=True)
    if args.primitives:
        output = ROOT / "build/next-dsp/primitives"
    elif args.fx2:
        output = ROOT / "build/gravitone-fx2"
    elif args.fx:
        output = ROOT / "build/gravitone-fx"
    elif args.m89:
        output = ROOT / "build/gravitone-m89"
    elif args.m84:
        output = OUTPUT / "m84"
    else:
        output = OUTPUT / "trial" if trial else OUTPUT
    output.mkdir(parents=True, exist_ok=True)
    host_name = "fx2-host" if args.fx2 else "fx-host" if args.fx else "m89-host"
    with tempfile.TemporaryDirectory(prefix="work-", dir=output) as folder:
        app = Path(folder) / "firmware"
        shutil.copytree(ROOT / "firmware", app, ignore=shutil.ignore_patterns("build"))
        cfg = app / "fm1.toml"
        config = cfg.read_text().replace('o2_cflags = ["-DPRISM_DEVICE_DSP"]',
                                         f'o2_cflags = ["-DPRISM_DEVICE_DSP", "-D{flag}"]')
        if args.primitives:
            config = config.replace('"-DPRISM_BENCH"', '"-DPRISM_BENCH", "-DPRISM_PRIMITIVES_ONLY"')
            config += '\nasm = ["src/bench/primitives.S"]\n'
        cfg.write_text(re.sub(r'^id_prefix = "[^"]+"$', f'id_prefix = "{identity}"', config, flags=re.M))
        header = app / "app.h"
        defs = f"#pragma once\n#define {flag}"
        if args.primitives:
            defs += "\n#define PRISM_PRIMITIVES_ONLY"
        source = header.read_text().replace("#pragma once", defs)
        header.write_text(re.sub(r'^#define APP_VERSION "[^"]+"$', f'#define APP_VERSION "{version}"',
                                 source, flags=re.M))
        generated = app / "build"
        generated.mkdir()
        for name in ("gravitone_splash.h", "Tiny5-Regular.h", "Bitcount_SmallSquares.h"):
            shutil.copy2(ROOT / "firmware/build" / name, generated)
        if not (args.m89 or args.fx or args.fx2 or args.primitives):
            tables = "/* SPDX-License-Identifier: GPL-3.0-only */\n"
            tables += float_table("bench_sine_table", [math.sin(i * math.tau / 512) for i in range(513)])
            tables += float_table("bench_exp_table", [2 ** (i / 64) for i in range(65)])
            tables += float_table("bench_filter_table", [math.tan(math.pi * 20 * 2 ** (i * 9.813781 / 256) / 44100)
                                                    for i in range(257)])
            (generated / "prism_bench_tables.h").write_text(tables)
        command = [sys.executable, BASE / "tools/build.py", app]
        if args.host:
            command.append("--host")
        subprocess.run(command, cwd=ROOT, check=True)
        if args.host:
            shutil.copy2(generated / "host/gravitone prism_host", output / host_name)
        else:
            for name in ("gravitone.fwsc", "gravitone.dis", "sizes.json"):
                shutil.copy2(generated / name.replace("gravitone.", "gravitone prism."), output / name)
    print(output / (host_name if args.host else "gravitone.fwsc"))


if __name__ == "__main__":
    main()
