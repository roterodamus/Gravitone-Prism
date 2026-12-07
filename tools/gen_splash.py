#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Convert the owner-supplied splash to RGB565."""
from pathlib import Path

from PIL import Image

root = Path(__file__).resolve().parents[1]
splash = Path("img/gravitone logo2.png")
with Image.open(root / splash) as source:
    if source.size != (240, 240):
        raise SystemExit("Gravitone Prism splash must be 240 × 240")
    pixels = iter(source.convert("RGB").tobytes())
    packed = [(r >> 3) << 11 | (g >> 2) << 5 | b >> 3 for r, g, b in zip(pixels, pixels, pixels)]
lines = ["/* SPDX-License-Identifier: GPL-3.0-only */", f"/* Generated from {splash.as_posix()}. */",
         "static const uint16_t splash_pixels[240u * 240u] = {"]
for i in range(0, len(packed), 12):
    lines.append("    " + ", ".join(f"0x{p:04x}" for p in packed[i:i + 12]) + ",")
lines += ["};", ""]
path = root / "firmware/build/gravitone_splash.h"
path.parent.mkdir(exist_ok=True)
out = "\n".join(lines)
if not path.exists() or path.read_text() != out:
    path.write_text(out)
