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
    cli.add_argument("--trial", action="store_true", help="build the live A/B comparison app")
    cli.add_argument("--m84", action="store_true", help="build the M8.4 live A/B comparison app")
    args = cli.parse_args()
    trial = args.trial or args.m84
    flag = "PRISM_TRIAL" if trial else "PRISM_BENCH"
    identity = "FM-1_8498" if trial else "FM-1_8499"
    version = "DSP TRIAL" if trial else "DSP BENCH"
    if args.m84:
        flag, identity, version = "PRISM_M84_TRIAL", "FM-1_8497", "M84 TRIAL"
    for tool in ("gen_splash.py", "gen_panel_fonts.py"):
        subprocess.run([sys.executable, ROOT / "tools" / tool], check=True)
    output = OUTPUT / "m84" if args.m84 else OUTPUT / "trial" if trial else OUTPUT
    output.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="work-", dir=output) as folder:
        app = Path(folder) / "firmware"
        shutil.copytree(ROOT / "firmware", app, ignore=shutil.ignore_patterns("build"))
        cfg = app / "fm1.toml"
        config = cfg.read_text().replace('o2_cflags = ["-DPRISM_DEVICE_DSP"]',
                                         f'o2_cflags = ["-DPRISM_DEVICE_DSP", "-D{flag}"]')
        cfg.write_text(re.sub(r'^id_prefix = "[^"]+"$', f'id_prefix = "{identity}"', config, flags=re.M))
        header = app / "app.h"
        source = header.read_text().replace("#pragma once", f"#pragma once\n#define {flag}")
        header.write_text(re.sub(r'^#define APP_VERSION "[^"]+"$', f'#define APP_VERSION "{version}"',
                                 source, flags=re.M))
        generated = app / "build"
        generated.mkdir()
        for name in ("gravitone_splash.h", "LCDDot_Regular_fixed.h", "Bitcount_SmallSquares.h"):
            shutil.copy2(ROOT / "firmware/build" / name, generated)
        tables = "/* SPDX-License-Identifier: GPL-3.0-only */\n"
        tables += float_table("bench_sine_table", [math.sin(i * math.tau / 512) for i in range(513)])
        tables += float_table("bench_exp_table", [2 ** (i / 64) for i in range(65)])
        tables += float_table("bench_filter_table", [math.tan(math.pi * 20 * 2 ** (i * 9.813781 / 256) / 44100)
                                                    for i in range(257)])
        (generated / "prism_bench_tables.h").write_text(tables)
        subprocess.run([sys.executable, BASE / "tools/build.py", app], cwd=ROOT, check=True)
        for name in ("gravitone.fwsc", "gravitone.dis", "sizes.json"):
            shutil.copy2(generated / name, output / name)
    print(output / "gravitone.fwsc")


if __name__ == "__main__":
    main()
