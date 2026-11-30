#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Package the milestone's static site and self-contained installer."""
import base64
from html import escape
import hashlib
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
from make_site import MBOOT_VERSION, product_of, strip_module, tool_pages

BOOT_DIR = BASE / "web/m-bootloader"
MILESTONE = "M8.8"
ARCHIVE = f"gravitone-{MILESTONE.lower()}-offline"


def data_url(package):
    return "data:application/octet-stream;base64," + base64.b64encode(package).decode("ascii")


def replace_once(template, old, new):
    if template.count(old) != 1:
        raise ValueError(f"expected one installer template slot for {old}")
    return template.replace(old, new, 1)


def stock_restore_notice(template):
    warnings = {
        "ja": "純正ファームウェアを書き込むと、ブートローダーも M-VAVE 純正に戻り、m-bootloader は上書きされます。",
        "en": "Flashing the stock firmware also restores the M-VAVE bootloader, replacing m-bootloader if it is installed.",
    }
    for lang, warning in warnings.items():
        section = f"\n  {lang}: {{\n"
        template = replace_once(template, section, section + f"    stockboot: {json.dumps(warning, ensure_ascii=False)},\n")
    intro = '<p class="small" data-t="stockwhy"></p>'
    template = replace_once(template, intro, intro + '\n  <p><strong data-t="stockboot"></strong></p>')
    confirm = '<p id="confirmboot" data-t="confirmboot"></p>'
    template = replace_once(template, confirm, confirm + '\n    <p id="confirmstock" hidden><strong data-t="stockboot"></strong></p>')
    template = replace_once(template, "function confirmed(withBoot)", "function confirmed(withBoot, isStock)")
    template = replace_once(template, '$("confirmboot").hidden = !withBoot;',
                            '$("confirmboot").hidden = !withBoot;\n  $("confirmstock").hidden = !isStock;')
    return replace_once(template, "await confirmed(withBoot)", "await confirmed(withBoot, isStock)")


def install_page(package, boot_package, config):
    identity = product_of(package)
    if not identity.startswith(config["id_prefix"]) or b"FELUCCA-LOADER-1" not in package:
        raise ValueError("build the Gravitone package with the fm1-base update loader first")
    if product_of(boot_package) != "FM-1_099":
        raise ValueError("expected an FM-1 m-bootloader package")
    boot_meta = {"pkg": data_url(boot_package), "version": MBOOT_VERSION,
                 "sha256": hashlib.sha256(boot_package).hexdigest()}
    meta = {"version": MILESTONE, "product": identity, "pkg": data_url(package),
            "backup": False, "res": None, "boot": boot_meta}
    repo = os.environ.get("GITHUB_REPOSITORY")
    source = f"https://github.com/{repo}" if repo else "../LICENSING.md"
    source_label = repo or "Licensing and upstream sources"
    values = {
        "{{NAME}}": config["name"], "{{REPO}}": source, "{{REPO_SHORT}}": source_label,
        "{{LICENSE}}": config["licence"], "{{CREDITS}}": " Built on fm1-base.",
        "{{RES}}": "Gravitone data", "{{RES_JA}}": "Gravitone data",
        "/*META*/": json.dumps(meta), "/*APP*/": "null",
        "/*LIB*/": "\n".join([
            *(strip_module((BASE / "web" / name).read_text(encoding="utf-8"))
              for name in ("fm1ports.js", "fm1pkg.js", "fm1ota.js")),
            'PORT_NAMES.push("gravitone");',
            (ROOT / "web/installer-updater.js").read_text(encoding="utf-8"),
        ]),
    }
    template = stock_restore_notice((BASE / "web/installer.html").read_text(encoding="utf-8"))
    template = replace_once(template, "new Updater(midi, lg)", "new PrismUpdater(midi, lg)")
    template = replace_once(template, 'mboot: "Also install m-bootloader:',
                            f'mboot: "Also install m-bootloader {MBOOT_VERSION} (Puya flash only):')
    template = replace_once(template, '\n    mboot: "m-bootloader ',
                            f'\n    mboot: "m-bootloader {MBOOT_VERSION} (Puya P25Q80) ')
    template = replace_once(template, 'href="https://github.com/jvitkauskas/m-bootloader"',
                            f'href="https://github.com/jvitkauskas/m-bootloader/releases/tag/v{MBOOT_VERSION}"')
    template = replace_once(template, '</a></p>\n  </div>\n  <p class="backup">',
                            '</a> · <a href="../licences/MIT-m-bootloader.txt">MIT License</a></p>'
                            '\n  </div>\n  <p class="backup">')
    template = replace_once(template, '{{NAME}} is installed, but m-bootloader could not be: nothing else was changed.',
                            '{{NAME}} is installed. m-bootloader requires verified Puya flash and a complete transfer.')
    for key, value in values.items():
        if key not in template and key.startswith("/*"):
            raise ValueError(f"installer template is missing {key}")
        template = template.replace(key, escape(value) if key.startswith("{{") else value)
    return template


def patch_page():
    template = (ROOT / "web/patches.html").read_text(encoding="utf-8")
    schema = json.loads((ROOT / "web/params.json").read_text(encoding="utf-8"))["parameters"]
    performance = [p for p in schema if p["group"] == "PERFORMANCE"]
    schema = [p for p in schema if not p["key"].startswith(("GLOBAL_", "CHORD_"))]
    libraries = [
        BASE / "web/fm1ports.js", BASE / "web/companion/companion.js", BASE / "web/companion/zip.js",
        ROOT / "web/patch-format.js",
    ]
    for key, value in {
        "/*PATCH_LIBS*/": "\n".join(strip_module(path.read_text(encoding="utf-8")) for path in libraries),
        "/*PERFORMANCE_SCHEMA*/ []": json.dumps(performance),
        "/*PATCH_SCHEMA*/ []": json.dumps(schema, separators=(",", ":")).replace("<", "\\u003c"),
        "/*PATCH_APP*/": 'PORT_NAMES.push("gravitone");\n' + (ROOT / "web/patch-manager.js").read_text(encoding="utf-8"),
    }.items():
        template = replace_once(template, key, value)
    return template


def main():
    config = tomllib.loads((FIRMWARE / "fm1.toml").read_text(encoding="utf-8"))
    package = BUILD / "gravitone.fwsc"
    boot = BOOT_DIR / f"fm1-uboot-{MBOOT_VERSION}.fwsc"
    if not package.is_file() or not (BUILD / "emu/app.wasm").is_file():
        sys.exit("Build the device firmware and web emulator before packaging the site.")
    OUTPUT.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=OUTPUT, prefix="site-") as temporary:
        site = Path(temporary) / "gravitone"
        for directory in ("install", "firmware", "licences"):
            (site / directory).mkdir(parents=True)
        for name in ("index.html", "params.json"):
            shutil.copy2(ROOT / "web" / name, site / name)
        for name in ("LICENSING.md", "CREDITS.md", "LICENSE"):
            shutil.copy2(ROOT / name, site)
        shutil.copy2(BASE / "LICENSE", site / "licences/MPL-2.0.txt")
        shutil.copy2(BOOT_DIR / "LICENSE", site / "licences/MIT-m-bootloader.txt")
        for name in ("Apache-2.0.txt", "BSD-2-Clause-micro-ecc.txt"):
            shutil.copy2(BASE / "LICENSES" / name, site / "licences")
        for name in ("Barlow-OFL.txt", "Terminus-LICENSE.txt"):
            shutil.copy2(BASE / "assets/fonts" / name, site / "licences")
        for name in ("LCDDot_LICENSE_NOTE.txt", "Bitcount_LICENSE.txt"):
            shutil.copy2(ROOT / "docs/gravitone_ui_assets/fonts" / name, site / "licences")
        shutil.copy2(package, site / "firmware")
        shutil.copy2(boot, site / "firmware" / f"m-bootloader-{MBOOT_VERSION}.fwsc")
        shutil.copy2(BUILD / "firmware.json", site / "firmware.json")
        shutil.copytree(BUILD / "emu", site / "emu")
        shutil.copytree(BASE / "web/fonts", site / "fonts")
        shutil.copytree(FIRMWARE / "web/words", site / "words")
        for name, content in tool_pages(FIRMWARE, config).items():
            path = site / name
            path.parent.mkdir(exist_ok=True)
            path.write_text(content, encoding="utf-8")
        (site / "install/index.html").write_text(install_page(package.read_bytes(), boot.read_bytes(), config),
                                                encoding="utf-8")
        (site / "patches.html").write_text(patch_page(), encoding="utf-8")
        (site / ".nojekyll").touch()
        shutil.make_archive(str(OUTPUT / ARCHIVE), "zip", temporary, site.name)
        shutil.copytree(site, OUTPUT / "site", dirs_exist_ok=True)
    print(f"Site: {OUTPUT / 'site'}")
    print(f"Offline archive: {OUTPUT / (ARCHIVE + '.zip')}")


if __name__ == "__main__":
    main()
