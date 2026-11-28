#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Package M0's static site and self-contained installer."""
import base64
from html import escape
import json
import os
from pathlib import Path
import shutil
import sys
import tempfile
import tomllib

ROOT = Path(__file__).resolve().parents[1]
BASE = ROOT / "third_party/fm1-base"
FIRMWARE = ROOT / "firmware"
BUILD = FIRMWARE / "build"
OUTPUT = ROOT / "build"
sys.path.insert(0, str(BASE / "tools"))
from make_site import product_of, strip_module, tool_pages


def install_page(package, config):
    identity = product_of(package)
    if not identity.startswith(config["id_prefix"]) or b"FELUCCA-LOADER-1" not in package:
        raise ValueError("build the PRISM-FM1 package with the fm1-base update loader first")
    payload = base64.b64encode(package).decode("ascii")
    meta = {"version": "M0", "product": identity, "pkg": f"data:application/octet-stream;base64,{payload}",
            "backup": False, "res": None, "boot": None}
    repo = os.environ.get("GITHUB_REPOSITORY")
    source = f"https://github.com/{repo}" if repo else "../LICENSING.md"
    source_label = repo or "Licensing and upstream sources"
    values = {
        "{{NAME}}": config["name"], "{{REPO}}": source, "{{REPO_SHORT}}": source_label,
        "{{LICENSE}}": config["licence"], "{{CREDITS}}": " Built on fm1-base.",
        "{{RES}}": "PRISM-FM1 data", "{{RES_JA}}": "PRISM-FM1 data",
        "/*META*/": json.dumps(meta), "/*APP*/": "null",
        "/*LIB*/": "\n".join(strip_module((BASE / "web" / name).read_text(encoding="utf-8"))
                             for name in ("fm1ports.js", "fm1pkg.js", "fm1ota.js")),
    }
    template = (BASE / "web/installer.html").read_text(encoding="utf-8")
    for key, value in values.items():
        if key not in template and key.startswith("/*"):
            raise ValueError(f"installer template is missing {key}")
        template = template.replace(key, escape(value) if key.startswith("{{") else value)
    return template


def main():
    config = tomllib.loads((FIRMWARE / "fm1.toml").read_text(encoding="utf-8"))
    package = BUILD / "prism-fm1.fwsc"
    if not package.is_file() or not (BUILD / "emu/app.wasm").is_file():
        sys.exit("Build the device firmware and web emulator before packaging the site.")
    OUTPUT.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=OUTPUT, prefix="site-") as temporary:
        site = Path(temporary) / "prism-fm1"
        for directory in ("install", "firmware", "licences"):
            (site / directory).mkdir(parents=True)
        for name in ("index.html", "params.json"):
            shutil.copy2(ROOT / "web" / name, site / name)
        for name in ("LICENSING.md", "CREDITS.md", "LICENSE"):
            shutil.copy2(ROOT / name, site)
        shutil.copy2(BASE / "LICENSE", site / "licences/MPL-2.0.txt")
        for name in ("Apache-2.0.txt", "BSD-2-Clause-micro-ecc.txt"):
            shutil.copy2(BASE / "LICENSES" / name, site / "licences")
        for name in ("Barlow-OFL.txt", "Terminus-LICENSE.txt"):
            shutil.copy2(BASE / "assets/fonts" / name, site / "licences")
        shutil.copy2(package, site / "firmware")
        shutil.copy2(BUILD / "firmware.json", site / "firmware.json")
        shutil.copytree(BUILD / "emu", site / "emu")
        shutil.copytree(BASE / "web/fonts", site / "fonts")
        shutil.copytree(FIRMWARE / "web/words", site / "words")
        for name, content in tool_pages(FIRMWARE, config).items():
            path = site / name
            path.parent.mkdir(exist_ok=True)
            path.write_text(content, encoding="utf-8")
        (site / "install/index.html").write_text(install_page(package.read_bytes(), config), encoding="utf-8")
        (site / ".nojekyll").touch()
        shutil.make_archive(str(OUTPUT / "prism-fm1-m0-offline"), "zip", temporary, site.name)
        shutil.copytree(site, OUTPUT / "site", dirs_exist_ok=True)
    print(f"Site: {OUTPUT / 'site'}")
    print(f"Offline archive: {OUTPUT / 'prism-fm1-m0-offline.zip'}")


if __name__ == "__main__":
    main()
