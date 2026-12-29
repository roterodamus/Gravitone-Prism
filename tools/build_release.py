# SPDX-License-Identifier: GPL-3.0-only
"""Run the pinned fm1-base release builder with a fixed USB and package ID."""
import os
from pathlib import Path
import sys

root = Path(__file__).resolve().parents[1]
builder = root / "third_party/fm1-base/tools/build.py"
source = builder.read_text()
# Fail closed on upstream changes. Override before compiling, never patch binaries.
assignment = 'PRODUCT = prefix + "%02d%02d%02d" % (int(m[1]), int(m[2]), int(m[3] or 0))'
if source.count(assignment) != 1:
    raise SystemExit("Review fm1-base release identity generation")
source = source.replace(assignment, "PRODUCT = prefix")
version = os.environ.get("GRAVITONE_VERSION", "1.0.0")
sys.path.insert(0, str(builder.parent))
sys.argv = [str(builder), str(root / "firmware"), "--release", version, *sys.argv[1:]]
exec(compile(source, str(builder), "exec"), {"__name__": "__main__", "__file__": str(builder)})
