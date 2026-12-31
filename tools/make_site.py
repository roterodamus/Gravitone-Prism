#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Package the milestone's static site and self-contained installer."""
import base64
from html import escape
import json
import os
from pathlib import Path
import shutil
import sys
import subprocess
import tempfile
import re
import tomllib

ROOT = Path(__file__).resolve().parents[1]
BASE = ROOT / "third_party/fm1-base"
FIRMWARE = ROOT / "firmware"
BUILD = FIRMWARE / "build"
OUTPUT = ROOT / "build"
sys.path.insert(0, str(BASE / "tools"))
from make_site import product_of, strip_module, tool_pages

FACTORY_BANK = ROOT / "patches/factory/bank-A.prb"
VERSION = os.environ.get("GRAVITONE_VERSION", "1.0.0")
ARCHIVE = f"gravitone-{VERSION}-offline"


def replace_once(template, old, new):
    if template.count(old) != 1:
        raise ValueError(f"expected one installer template slot for {old}")
    return template.replace(old, new, 1)


def replace_section(template, start, end, replacement=""):
    left = template.index(start)
    right = template.index(end, left)
    return template[:left] + replacement + template[right:]


def app_only_template(template):
    template = replace_once(template, "</head>", '<link rel="stylesheet" href="../panel.css">\n</head>')
    template = replace_once(template, "<body>", '<body class="installer">')
    template = replace_once(template, 'href="../" data-t="manual"', 'href="../index.html" data-t="manual"')
    template = replace_once(template, '  <h1>Install {{NAME}}</h1>',
        '  <header>\n'
        '    <a class="wordmark compact" href="../index.html" aria-label="Gravitone Prism home">\n'
        '      <span class="gravitone" aria-hidden="true">GRAVITONE</span>\n'
        '      <span class="wordmark-sub" aria-hidden="true"><span class="spectrum"></span><span class="prism">PRISM</span></span>\n'
        '    </a>\n'
        '    <h1 data-t="installtitle">Install firmware</h1>\n'
        '  </header>')
    template = replace_section(template, '  <p class="small" data-t="direct">', '  <p><button type="button" id="go"',
        '  <p class="small"><span data-t="mflasher"></span> '
        '<a href="https://github.com/jvitkauskas/m-flasher">M-Flasher project</a>.</p>\n'
        '  <p class="small" data-t="apponly"></p>\n'
        '  <p class="opt"><input type="checkbox" id="risk">'
        '<label for="risk" data-t="riskok"></label></p>\n'
        '  <p class="opt"><input type="checkbox" id="bakok">'
        '<label for="bakok" data-t="backupok"></label></p>\n'
        '  <p class="opt"><input type="checkbox" id="factory">'
        '<label for="factory" data-t="factoryopt"></label></p>\n')
    template = replace_section(template, '  <h2 data-t="stockh">', '  <h2 data-t="reporth">',
        '  <section id="factory-bank" aria-labelledby="bank-title">\n'
        '    <h2 id="bank-title" data-t="banktitle"></h2>\n'
        '    <p data-t="bankintro"></p><p class="small" data-t="bankwarn"></p>\n'
        '    <button type="button" id="bank-only" data-t="bankbutton"></button>\n'
        '    <p id="bank-status" role="status"></p>\n'
        '    <a href="../manual.html" data-t="bankmanual"></a>\n'
        '  </section>\n'
        '  <h2 data-t="recoveryh"></h2>\n'
        '  <p class="small"><span data-t="stocknotice"></span> '
        '<a href="https://github.com/jvitkauskas/m-flasher">M-Flasher project</a> · '
        '<a href="https://www.m-vave.com/download">M-VAVE downloads</a></p>\n'
        '  <p><a href="../firmware/bank-A.prb" download data-t="factorydownload"></a> · '
        '<a href="../firmware/gravitone.fwsc" download>Gravitone .fwsc</a></p>\n')
    template = replace_section(template, '<dialog id="appask"', '<footer>')
    template = replace_section(template, "<footer>", '<script type="module">',
        """<footer aria-labelledby="credits-title">
  <h2 id="credits-title" data-t="creditsh">Credits</h2>
  <p class="small">Roterodamus and Gravitone contributors · Gravitone Prism and its factory presets.</p>
  <p class="small">Charles Vestal and fm1-base contributors · installer template and USB MIDI update tools.
    Leo Kuroshita and Hügelton Instruments · Felucca and felucca-bsp.
    Chris Farrell · fm-static port detection and package checks.
    Henri David and Charles Vestal · companion client for patch transfer.
    Kerem Kilic and Ellic Studio · Melodee’s resource-transfer design in fm1-base.
    <a href="https://github.com/charlesvestal/fm1-base">fm1-base source</a> ·
    <a href="https://github.com/seajaysec/fm-static">fm-static source</a></p>
  <p class="small">Panel fonts · Tiny5 Project Authors and Bitcount Project Authors.
    Boot logo · Black hole image by Jean-Pierre Luminet.
    PRISM wordmark · Font Awesome Free by Fonticons, Inc.
    USB recovery tools · m-bootloader and M-Flasher by Julius Vitkauskas.</p>
  <p class="small"><a href="../CREDITS.md" data-t="fullcredits">Full credits</a> ·
    <a href="../LICENSING.md" data-t="licensing">Licensing</a> ·
    <a href="../licences/MPL-2.0.txt">MPL-2.0</a> ·
    <a href="{{REPO}}">{{REPO_SHORT}}</a></p>
</footer>
""")
    template = replace_once(template, '<script type="module">', '<script>')
    template = replace_once(template, "let image = null, boot = null, res = null;\n", "")
    template = replace_section(template, "/* the firmware's own steps around an install", "/* ports the user picked",
        '''
let writing = false;
function updateInstallButton() {
  $("bank-only").disabled = writing;
  $("go").disabled = writing || !$("risk").checked || !$("bakok").checked;
}
$("risk").addEventListener("change", updateInstallButton);
$("bakok").addEventListener("change", updateInstallButton);
updateInstallButton();
say("{{NAME}} " + meta.version);
window.addEventListener("beforeunload", (e) => { if (writing) { e.preventDefault(); e.returnValue = t("leave"); } });

''')
    template = replace_section(template, "/* before anything is written:", "  let installed = false",
        '''async function run(product) {
  if (writing || !$("risk").checked || !$("bakok").checked) return;
  if (!navigator.requestMIDIAccess) { sayK("nomidi"); return; }
  const withFactory = $("factory").checked;
  let img;
  try {
    const pkg = Uint8Array.from(atob(meta.pkg), char => char.charCodeAt(0));
    if (productOf(pkg) !== product) throw new Error();
    img = logicalImage(pkg);
    checkUfw(img);
    if (!isPrismAppImage(img)) throw new Error();
  } catch (_) { sayK("badpkg"); return; }
  writing = true;
  updateInstallButton();
  let midi;
  try { midi = await navigator.requestMIDIAccess({ sysex: true }); }
  catch (_) { sayK("denied"); writing = false; updateInstallButton(); return; }
  $("portpick").hidden = true;
''')
    template = replace_section(template, '      if (k === "done" && !withBoot)', '    };',
        '      if (k === "done") { $("bar").value = 100; sayK("done"); }\n')
    template = replace_section(template, "      const done = await up.resume", '    if (e && e.code === "notfound")',
        '''      installed = await up.resume(img, step, product);
      if (!installed) sayK("stopped");
    } else {
      await up.install(img, product, step);
      installed = true;
    }
  } catch (e) {
    if (e && e.code && TEXT[lang][e.code]) sayK(e.code, e.detail || "");
    else sayK("error", e && e.message);
''')
    template = replace_section(template, "  remember(up ?", "/* the crash report:",
        '''  remember(up ? up.answered : []);
  if (installed && withFactory) {
    try {
      sayK("factorywrite");
      const result = await installFactoryPresets(midi, up, meta, (at, total) => sayPct("factorywrite", at / total * 100));
      sayK(result);
    } catch (e) {
      log(String(e && e.stack || e));
      sayK("factoryfail");
    }
  }
  writing = false;
  updateInstallButton();
}

$("go").addEventListener("click", () => run(meta.product));
$("bank-only").addEventListener("click", installBankOnly);

''')
    template = replace_once(template, "new Updater(midi, lg)", "new PrismUpdater(midi, lg)")
    template = replace_once(template, '"stockbad", "stockmodified", "bootrefused", "resfail", "foreign"',
                            '"factoryfail", "foreign", "open"')
    template = re.sub(r"^    (?:mboot\w*|bootstart|bootwrite|bootdone|bootrefused|confirmboot|stock\w*|back|foreign|backuplink|open):.*\n", "", template, flags=re.M)
    return template


def install_page(package, factory, config):
    identity = product_of(package)
    if identity != config["id_prefix"] or b"FELUCCA-LOADER-1" not in package:
        raise ValueError("build the Gravitone package with the fm1-base update loader first")
    meta = {"version": VERSION, "product": identity, "pkg": base64.b64encode(package).decode("ascii"),
            "factory": base64.b64encode(factory).decode("ascii")}
    repo = os.environ.get("GITHUB_REPOSITORY")
    source = f"https://github.com/{repo}" if repo else "../LICENSING.md"
    values = {
        "{{NAME}}": config["name"], "{{REPO}}": source, "{{REPO_SHORT}}": repo or "Licensing and upstream sources",
        "{{LICENSE}}": config["licence"],
        "{{RES}}": "Gravitone data", "{{RES_JA}}": "Gravitone data",
        "/*META*/": json.dumps(meta),
        "/*LIB*/": "\n".join([
            *(strip_module((BASE / "web" / name).read_text(encoding="utf-8"))
              for name in ("fm1ports.js", "fm1pkg.js", "fm1ota.js", "companion/companion.js")),
            'PORT_NAMES.push("gravitone");',
            strip_module((ROOT / "web/factory-bank.js").read_text(encoding="utf-8")),
            *((ROOT / "web" / name).read_text(encoding="utf-8")
              for name in ("installer-updater.js", "installer-presets.js")),
        ]),
    }
    template = app_only_template((BASE / "web/installer.html").read_text(encoding="utf-8"))
    messages = json.loads((ROOT / "web/installer-text.json").read_text(encoding="utf-8"))
    for lang, labels in messages.items():
        opening = f"\n  {lang}: {{\n"
        extra = "".join(f"    {key}: {json.dumps(value, ensure_ascii=False)},\n" for key, value in labels.items())
        template = replace_once(template, opening, opening + extra)
    for key, value in values.items():
        if key.startswith("/*"):
            template = replace_once(template, key, value)
        else:
            template = template.replace(key, escape(value))
    return template


def build_sculpt_wasm():
    with tempfile.TemporaryDirectory(prefix="prism-sculpt-") as directory:
        out = Path(directory) / "patch-sculpt.wasm"
        subprocess.run(["emcc", "-O2", "-ffp-contract=off", "--no-entry",
                        "-sSTANDALONE_WASM", "-sEXPORTED_FUNCTIONS=_sculpt_buffer,_sculpt_run,_sculpt_estimate",
                        "-I", str(FIRMWARE), "-I", str(BASE / "include"),
                        str(ROOT / "tools/sculpt_wasm.c"), str(FIRMWARE / "engine/synth.c"),
                        "-o", str(out)], check=True)
        return base64.b64encode(out.read_bytes()).decode("ascii")


def patch_page():
    template = (ROOT / "web/patches.html").read_text(encoding="utf-8")
    schema = json.loads((ROOT / "web/params.json").read_text(encoding="utf-8"))["parameters"]
    sculpt_schema = [[p["id"], p["default"]] for p in schema]
    performance = [p for p in schema if p["group"] in ("PERFORMANCE", "PERF OPTIONS") or p["key"] == "GLOBAL_BT_AUTO"]
    performance.sort(key=lambda p: p["key"] != "GLOBAL_ALGORITHM")
    schema = [p for p in schema if not p["key"].startswith(("GLOBAL_", "CHORD_"))]
    libraries = [
        BASE / "web/fm1ports.js", BASE / "web/companion/companion.js", BASE / "web/companion/zip.js",
        ROOT / "web/patch-format.js",
    ]
    for key, value in {
        "/*PATCH_LIBS*/": "\n".join(strip_module(path.read_text(encoding="utf-8")) for path in libraries),
        "/*PERFORMANCE_SCHEMA*/ []": json.dumps(performance),
        "/*PATCH_SCHEMA*/ []": json.dumps(schema, separators=(",", ":")).replace("<", "\\u003c"),
        "/*SCULPT_WASM*/ null": json.dumps(build_sculpt_wasm()),
        "/*SCULPT_SCHEMA*/ []": json.dumps(sculpt_schema),
        "/*PATCH_APP*/": 'PORT_NAMES.push("gravitone");\n' + (ROOT / "web/live-edit.js").read_text(encoding="utf-8") + (ROOT / "web/patch-manager.js").read_text(encoding="utf-8"),
    }.items():
        template = replace_once(template, key, value)
    return template


def panel_styles():
    css = (ROOT / "web/panel.css").read_text(encoding="utf-8")
    panel_fonts = ROOT / "docs/design/gravitone_ui_assets/fonts"
    fonts = (
        (panel_fonts / "Tiny5-Regular.ttf", "font/ttf"),
        (panel_fonts / "Bitcount_SmallSquares.ttf", "font/ttf"),
        (ROOT / "web/fonts/fa-solid-900.woff2", "font/woff2"),
    )
    # Embed the local faces so the extracted site works from file URLs.
    for font, media_type in fonts:
        encoded = base64.b64encode(font.read_bytes()).decode("ascii")
        css = replace_once(css, f'url("fonts/{font.name}")', f'url("data:{media_type};base64,{encoded}")')
    return css


def style_emulator(page, name):
    page = replace_once(page, "</head>", '<link rel="stylesheet" href="../panel.css">\n</head>')
    page = replace_once(page, "<body>", '<body class="emulator">')
    page = replace_once(page, f"<h1>{escape(name)}</h1>",
        '<h1 class="wordmark compact" aria-label="Gravitone Prism emulator">\n'
        '    <span class="gravitone" aria-hidden="true">GRAVITONE</span>\n'
        '    <span class="wordmark-sub" aria-hidden="true"><span class="spectrum"></span>'
        '<span class="prism">PRISM</span></span>\n'
        '  </h1>\n'
        '  <nav aria-label="Gravitone"><a href="../index.html">Home</a></nav>')
    page = replace_once(page, '<button id="reset" type="button"',
        '<button id="load-factory" type="button" disabled>Load factory presets</button>\n'
        '  <button id="reset" type="button"')
    page = replace_once(page, '    controls.inert = false;',
                        '    controls.inert = false;\n    $("load-factory").disabled = false;')
    return replace_once(page, '$("go").addEventListener("click", switchOn);',
        '''$("go").addEventListener("click", switchOn);
$("load-factory").addEventListener("click", async () => {
  if (!window.confirm("Replace Bank A in this emulator with the factory presets?")) return;
  const button = $("load-factory");
  button.disabled = true;
  showAlert("");
  status.textContent = "Loading factory presets…";
  try {
    const { loadEmulatorFactoryBank } = await import("./emulator-factory.js");
    await loadEmulatorFactoryBank((at, total) => {
      status.textContent = `Loading factory presets · ${Math.round(at / total * 100)}%`;
    });
    status.textContent = "Factory presets loaded into Bank A.";
  } catch (error) {
    status.textContent = "On.";
    showAlert("Could not load factory presets: " + error.message);
  } finally {
    button.disabled = false;
  }
});''')



def main():
    config = tomllib.loads((FIRMWARE / "fm1.toml").read_text(encoding="utf-8"))
    package = BUILD / f"gravitone prism-{VERSION}.fwsc"
    if not package.is_file() or not (BUILD / "emu/app.wasm").is_file():
        sys.exit("Build the device firmware and web emulator before packaging the site.")
    OUTPUT.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=OUTPUT, prefix="site-") as temporary:
        site = Path(temporary) / "gravitone"
        for directory in ("install", "firmware", "licences"):
            (site / directory).mkdir(parents=True)
        for name in ("index.html", "params.json", "manual.html", "previews.html"):
            shutil.copy2(ROOT / "web" / name, site / name)
        shutil.copytree(ROOT / "web/previews", site / "previews")
        (site / "panel.css").write_text(panel_styles(), encoding="utf-8")
        for name in ("LICENSING.md", "CREDITS.md", "LICENSE"):
            shutil.copy2(ROOT / name, site)
        shutil.copy2(BASE / "LICENSE", site / "licences/MPL-2.0.txt")
        shutil.copy2(ROOT / "web/fonts/Font-Awesome-LICENSE.txt", site / "licences/Font-Awesome-LICENSE.txt")
        for name in ("Apache-2.0.txt", "BSD-2-Clause-micro-ecc.txt"):
            shutil.copy2(BASE / "LICENSES" / name, site / "licences")
        for name in ("Barlow-OFL.txt", "Terminus-LICENSE.txt"):
            shutil.copy2(BASE / "assets/fonts" / name, site / "licences")
        for name in ("Tiny5_LICENSE.txt", "Bitcount_LICENSE.txt"):
            shutil.copy2(ROOT / "docs/design/gravitone_ui_assets/fonts" / name, site / "licences")
        shutil.copy2(package, site / "firmware/gravitone.fwsc")
        shutil.copy2(FACTORY_BANK, site / "firmware/bank-A.prb")
        (site / "patches/factory").mkdir(parents=True)
        shutil.copy2(FACTORY_BANK.with_name("README.md"), site / "patches/factory/README.md")
        (site / "docs").mkdir()
        shutil.copy2(ROOT / "docs/COPIED-CODE.md", site / "docs/COPIED-CODE.md")
        shutil.copy2(BUILD / "firmware.json", site / "firmware.json")
        shutil.copytree(BUILD / "emu", site / "emu")
        for name in ("factory-bank.js", "emulator-factory.js"):
            shutil.copy2(ROOT / "web" / name, site / "emu" / name)
        shutil.copytree(BASE / "web/fonts", site / "fonts")
        shutil.copytree(FIRMWARE / "web/words", site / "words")
        for name, content in tool_pages(FIRMWARE, config).items():
            path = site / name
            path.parent.mkdir(exist_ok=True)
            path.write_text(content, encoding="utf-8")
        (site / "install/index.html").write_text(install_page(package.read_bytes(), FACTORY_BANK.read_bytes(), config),
                                                encoding="utf-8")
        (site / "patches.html").write_text(patch_page(), encoding="utf-8")
        emulator = site / "emu/index.html"
        page = emulator.read_text(encoding="utf-8")
        emulator.write_text(style_emulator(page, config["name"]), encoding="utf-8")
        (site / ".nojekyll").touch()
        shutil.make_archive(str(OUTPUT / ARCHIVE), "zip", temporary, site.name)
        destination = OUTPUT / "site"
        if destination.exists():
            shutil.rmtree(destination)
        shutil.copytree(site, destination)
    print(f"Site: {OUTPUT / 'site'}")
    print(f"Offline archive: {OUTPUT / (ARCHIVE + '.zip')}")


if __name__ == "__main__":
    main()
