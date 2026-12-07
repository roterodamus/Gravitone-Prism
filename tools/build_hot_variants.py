#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Build one isolated compiler or DSP diagnostic variant."""
import argparse
import os
import re
from pathlib import Path
import shlex
import shutil
import subprocess
import sys
import tomllib

ROOT = Path(__file__).resolve().parents[1]
FLAGS = {"control": None, "o3": "-O3", "unroll": "-funroll-loops",
         "no-errno": "-fno-math-errno", "finite": "-ffinite-math-only", "lto": "-flto"}
TRIALS = {"bandwidth": "BANDWIDTH_RATE", "detail": "QUIET_DETAIL",
          "slow-control": "SLOW_MOD", "rings": "SHARED_RINGS",
          "pm-registers": "PM_REGS", "moog-registers": "MOOG_REGS"}
SIX = {"six-mixed": ("MIXED", 1), "six-diode": ("DIODE", 1),
       "six-adaa": ("ADAA_CACHE", 1), "six-sends": ("SHARED_SENDS", 1),
       "six-fade": ("FADE_RESUME", 1), "six-reverb": ("REVERB", 1),
       "six-overlap": ("OVERLAP", 64), "six-split": ("SIX_SPLIT", 1),
       "six-untiled": ("OSC_TILES", 0), "six-dense-xip": ("DENSE_XIP", 1)}
SIX_CONTROL = {"MIXED": 0, "DIODE": 0, "ADAA_CACHE": 0, "SHARED_SENDS": 0,
               "FADE_RESUME": 2, "REVERB": 0, "OVERLAP": 0, "SIX_SPLIT": 0,
               "OSC_TILES": 1, "DENSE_XIP": 0}



def lto_environment(app):
    """Supply LLVMgold only at the app link. The OTA loader uses normal ELF objects."""
    env = os.environ.copy()
    platform = ROOT / "third_party/fm1-base"
    sources = ([Path(env["JIELI_TOOLCHAIN"])] if "JIELI_TOOLCHAIN" in env else
               [platform / ".toolchain/jieli/toolchain", Path.home() / ".jieli/toolchain"])
    toolchain = next((p.resolve() for p in sources if (p / "pi32v2/bin/LLVMgold.so").is_file()), None)
    if toolchain is None:
        raise SystemExit("Set JIELI_TOOLCHAIN to a native JieLi toolchain with LLVMgold.so")
    shim = app / "toolchain"
    binaries = shim / "pi32v2/bin"
    binaries.mkdir(parents=True, exist_ok=True)
    for source in (toolchain / "pi32v2/bin").iterdir():
        target = binaries / source.name
        if source.name != "ld" and not target.is_symlink():
            target.symlink_to(source)
    for name in ("common", "pi32v2/lib"):
        source, target = toolchain / name, shim / name
        if source.exists() and not target.is_symlink():
            target.symlink_to(source, target_is_directory=True)
    ld = shlex.quote(str(toolchain / "pi32v2/bin/ld"))
    plugin = shlex.quote(str(toolchain / "pi32v2/bin/LLVMgold.so"))
    wrapper = binaries / "ld"
    wrapper.write_text(f"""#!/bin/sh
for arg do
    case "$arg" in
        */o2/engine_synth.o)
            exec {ld} --plugin {plugin} --plugin-opt=mcpu=r3 --plugin-opt=-pi32v2-large-program=true "$@" ;;
    esac
done
exec {ld} "$@"
""")
    wrapper.chmod(0o755)
    env["JIELI_TOOLCHAIN"] = str(shim)
    return env


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("variant", choices=(*FLAGS, *TRIALS, *SIX))
    parser.add_argument("--host", action="store_true")
    args = parser.parse_args()
    app = ROOT / "build/next-dsp" / ("trials" if args.variant in (*TRIALS, *SIX) else "flags") / args.variant
    app.mkdir(parents=True, exist_ok=True)
    for name in ("app.c", "app.h", "fm1.toml", "words.tsv", "engine", "src", "web"):
        source = ROOT / "firmware" / name
        if source.is_dir():
            shutil.copytree(source, app / name, dirs_exist_ok=True)
        else:
            shutil.copy2(source, app / name)
    generated = app / "build"
    generated.mkdir(exist_ok=True)
    for name in ("gravitone_splash.h", "Tiny5-Regular.h", "Bitcount_SmallSquares.h"):
        shutil.copy2(ROOT / "firmware/build" / name, generated)
    trial = TRIALS.get(args.variant)
    if trial:
        header = app / "engine/perf_trial.h"
        key = f"#define PRISM_PERF_{trial}"
        text = header.read_text()
        if f"{key} 0" in text:
            header.write_text(text.replace(f"{key} 0", f"{key} 1"))
        else:
            assert f"{key} 1" in text
    if args.variant in SIX:
        name, setting = SIX[args.variant]
        header = app / "engine/perf_trial.h"
        settings = SIX_CONTROL | {name: setting}
        header.write_text(re.sub(r"(?m)^(#define PRISM_PERF_([A-Z_]+) )(\d+)$",
                                 lambda match: match[1] + str(settings.get(match[2], match[3])),
                                 header.read_text()))
    variant = FLAGS.get(args.variant)
    if variant:
        config = app / "fm1.toml"
        text = config.read_text()
        key = 'o2_cflags = ["-DPRISM_DEVICE_DSP"]'
        assert tomllib.loads(text)["o2_cflags"] == ["-DPRISM_DEVICE_DSP"]
        config.write_text(text.replace(key, f'o2_cflags = ["-DPRISM_DEVICE_DSP", "{variant}"]'))
    command = [sys.executable, ROOT / "third_party/fm1-base/tools/build.py", app]
    if args.host:
        command.append("--host")
    env = lto_environment(app) if args.variant == "lto" and not args.host else None
    subprocess.run(command, cwd=ROOT, env=env, check=True)


if __name__ == "__main__":
    main()
