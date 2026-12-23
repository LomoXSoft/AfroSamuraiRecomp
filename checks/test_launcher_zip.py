#!/usr/bin/env python3
"""RecompLauncher release zip (tools/make_launcher_zip.py) and its setup step.

No game files, network or launcher needed.

- The zip and repo root use the same recomplauncher.json with the disc as the
  input "game" (Xbox 360 title ID 4E4D07D8, an .iso or a folder), a setup step
  that runs prepare.bat with the copy as ONE argument (keeps_copy drops it on
  rebuilds), the files install.ps1 checks as "done", and the Microsoft license
  as a required tick that only passes --accept-msvc-license.
- prepare.bat forwards its arguments untouched, stops under Wine/Proton with a
  pointer to Linux Easy Setup and install.sh, and has no ( ) blocks (disc paths have brackets).
- prepare.ps1 turns each launcher argument into the install.ps1 option it
  means (checked against a stub install.ps1, on Windows).
- install.ps1 -Prepare prints "progress" with a dot whatever the culture,
  "wrong-input game", and writes its "built" stamp only at the very end.
- A zip built from HEAD has the manifest and prepare.bat on top, the source
  under src/, and no programs or disc files.
"""
import importlib.util
import json
import os
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile
import zipfile

ROOT = pathlib.Path(__file__).resolve().parents[1]
TOOLS = ROOT / "tools"


def fail(msg):
    print("FAIL:", msg, file=sys.stderr)
    raise SystemExit(1)


def load(name):
    spec = importlib.util.spec_from_file_location(name, TOOLS / f"{name}.py")
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def check_manifest():
    mlz = load("make_launcher_zip")
    base = json.loads((TOOLS / "recomplauncher.json").read_text(encoding="utf-8"))
    root = ROOT / "recomplauncher.json"
    if not root.is_file() or root.read_bytes() != mlz.manifest_bytes(ROOT):
        fail("refresh the root manifest with python tools/make_launcher_zip.py --sync-manifest")
    m = json.loads(root.read_bytes())
    version = (ROOT / "app" / "VERSION").read_text(encoding="utf-8").strip()
    if m["config"][0]["new"]["version"] != version:
        fail("the launcher settings version must match app/VERSION")
    for key, value in base.items():
        if key != "folders" and m.get(key) != value:
            fail(f"the zip manifest changed the repo's {key!r}")
    inputs = m.get("inputs") or []
    if len(inputs) != 1 or inputs[0].get("id") != "game":
        fail("the zip manifest needs exactly one input, id game")
    game = inputs[0]
    if game.get("check", {}).get("ids") != ["4E4D07D8"]:
        fail("the disc input must check the Xbox 360 title ID 4E4D07D8")
    types = sorted(f.get("type") for f in game.get("formats", []))
    if types != ["file", "folder"]:
        fail("the disc input must take an .iso file or an extracted folder")
    prep = m.get("prepare") or {}
    if prep.get("program") != ["prepare.bat"]:
        fail("prepare.program must be prepare.bat at the top of the zip")
    with_copy = [a for a in prep.get("args", []) if "{input:game}" in a]
    if with_copy != ["--game={input:game}"]:
        fail("the copy must be one argument --game={input:game} (keeps_copy drops it on rebuilds)")
    if prep.get("keeps_copy") is not True:
        fail("prepare.keeps_copy must be true: gamedata\\ stays in the game's folder")
    install = (TOOLS / "install.ps1").read_text(encoding="utf-8")
    want = {"{install}/game/" + n for n in ("afrorecomp.exe", "rexruntime.dll", "rexgpu-xenos.dll")}
    if set(prep.get("done", [])) != want:
        fail("prepare.done must list the three files install.ps1 checks in game\\")
    opts = {o["id"]: o for o in prep.get("options", [])}
    msvc = opts.get("msvc")
    if not msvc or msvc.get("required") is not True or msvc.get("args") != ["--accept-msvc-license"]:
        fail("the Microsoft license must be a required option passing only --accept-msvc-license")
    lic = msvc.get("license") or {}
    if not lic.get("name") or not str(lic.get("url", "")).startswith("https://"):
        fail("the Microsoft option needs a license with a name and an https url (ticking it is the player accepting)")
    if "LinkId=2327714" not in install or "LinkId=2327714" not in lic["url"]:
        fail("the license link must be the one install.ps1 shows")
    dele = opts.get("delete_build_files")
    if not dele or dele.get("default") is not False or dele.get("args") != ["--delete-build-files"]:
        fail("deleting the build tools must be an option that starts off")
    if m.get("folders", {}).get("game") != [{"path": "{install}/game"}]:
        fail("folders.game must be {install}/game")
    if m.get("start", {}).get("program", [None])[0] != "game/afrorecomp.exe":
        fail("start.program must run the built game/afrorecomp.exe")
    check_data_places(m)
    settings = {s["id"]: s for s in m["settings"]}
    gpu = settings["gpu"]
    if gpu["defaults"] != {"gpu": "d3d12"} or [c["set"] for c in gpu["choices"]] != [
            {"gpu": "d3d12"}, {"gpu": "vulkan"}]:
        fail("Windows must default to Direct3D 12 and offer Vulkan as an opt-in")
    sync = settings["vsync"]
    if [c["set"]["vsync"] for c in sync["choices"]] != ["0", "1", "2"]:
        fail("VSync must preserve On and Off and offer Host VSync as mode 2")
    if sync["choices"][2]["label"] != "Host VSync":
        fail("the launcher must identify the display sync option")
    rates = [c["set"] for c in settings["fps"]["choices"]]
    if [(c["fps"], c["vsync"]) for c in rates] != [("0", "0"), ("60", "1"), ("120", "1")]:
        fail("expected 30, 60 and 120 FPS with the guest timer off for 60 and 120")


def check_data_places(m):
    """RecompLauncher's rules: write only under {install} and {data}, caches in
    {data}/cache, a `*` only in the last path part, no `..`, and after the move
    to {data} no old place kept (no {documents}, no `if` looking for old files)."""
    text = json.dumps(m)
    for bad in ("{documents}", "{local}", "{config}", "{home}", "/.."):
        if bad in text:
            fail(f"the manifest must not name {bad}: everything the game makes is in {{data}}")
    saves = m.get("saves") or []
    if saves != ["{data}/B13EBABEBABEBABE/4E4D07D8", "{data}/achievements"]:
        fail("saves must be {data}/B13EBABEBABEBABE/4E4D07D8 (profile 0xB13EBABEBABEBABE, the old entry's level) and {data}/achievements, in that order")
    for s in saves:
        if "*" in s.rsplit("/", 1)[0]:
            fail(f"a * may only be in the last part of a saves path: {s}")
    files = m["config"][0]["file"]
    if files != [{"path": "{data}/afro_language.cfg"}]:
        fail("the settings file must be {data}/afro_language.cfg only (the game reads it there under the launcher)")
    folders = m.get("folders", {})
    if folders.get("saves") != [{"path": "{data}"}]:
        fail("folders.saves must be {data}: the cache action clears saves/cache = {data}/cache")
    if folders.get("logs") != [{"path": "{install}"}]:
        fail("folders.logs must be {install} (afro.log beside gamedata)")
    if any(a.get("clear") not in (None, "saves/cache") for a in m.get("actions", [])):
        fail("the only folder the launcher may clear is saves/cache")
    for key, places in folders.items():
        for e in places:
            if "if" in e or not e["path"].startswith(("{install}", "{data}")):
                fail(f"folders.{key} must be one place under {{install}} or {{data}}: {e}")


def check_game_reads_data():
    """The game itself must use RECOMPLAUNCHER_DATA the same way in every place
    that finds the saves or the settings file."""
    src = ROOT / "app" / "src"
    helper = (src / "launcher_data.h").read_text(encoding="utf-8")
    if 'L"RECOMPLAUNCHER_DATA"' not in helper or 'data / "afro_language.cfg"' not in helper:
        fail("launcher_data.h must read RECOMPLAUNCHER_DATA (wide) and put afro_language.cfg in it")
    app = (src / "afrorecomp_app.h").read_text(encoding="utf-8")
    for want in ('GetFlagByName("user_data_root").empty()) paths.user_data_root = launcher',
                 'GetFlagByName("cache_root").empty()) paths.cache_root = launcher / "cache"'):
        if want not in app:
            fail(f"OnConfigurePaths must keep --user_data_root/--cache_root first: {want}")
    picker = (src / "language_picker.cpp").read_text(encoding="utf-8")
    if "ConfigPath() { return afro::SettingsFilePath(); }" not in picker:
        fail("the language picker must read the settings file from afro::SettingsFilePath()")
    i = picker.find("std::filesystem::path SaveRoot() {")
    body = picker[i:picker.find("\n}", i)]
    a, b, c = body.find('"user_data_root"'), body.find("LauncherDataDir()"), body.find("FOLDERID_Documents")
    if not (0 <= a < b < c):
        fail("SaveRoot must follow the game: --user_data_root, then RECOMPLAUNCHER_DATA, then Documents")
    menu = (src / "afro_menu.cpp").read_text(encoding="utf-8")
    if "CfgPath() { return afro::SettingsFilePath(); }" not in menu:
        fail("the F1 menu must write the same settings file as the picker")
    # RecompLauncher writes its ini as "key = value"; both readers compare "key=".
    if "inline std::string NormalizeCfgLine(" not in helper:
        fail("launcher_data.h must normalize \"key = value\" lines")
    if "line = afro::NormalizeCfgLine(line);" not in picker:
        fail("the language picker must read \"key = value\" lines (RecompLauncher's format)")
    if "lines.push_back(afro::NormalizeCfgLine(l));" not in menu:
        fail("the F1 menu must read \"key = value\" lines (RecompLauncher's format)")
    install = (TOOLS / "install.ps1").read_text(encoding="utf-8")
    if "if ($Prepare) { Say (T 'saves' (Join-Path $Root 'recompdata')) }" not in install:
        fail("the setup step must show the saves in <game folder>\recompdata, not Documents")


def check_bat():
    raw = (TOOLS / "prepare.bat").read_bytes()
    text = raw.decode("ascii")
    lines = [l.strip() for l in text.splitlines()]
    code = [l for l in lines if l and not l.lower().startswith(("rem", "@echo", "echo "))]
    for l in code:
        if "(" in l or ")" in l:
            fail(f"prepare.bat must have no ( ) blocks: {l}")
    run = [l for l in code if l.lower().startswith("powershell")]
    if len(run) != 1 or not run[0].endswith('-File "%~dp0src\\tools\\prepare.ps1" %*'):
        fail("prepare.bat must run src\\tools\\prepare.ps1 with %* forwarded untouched")
    if "-ExecutionPolicy Bypass" not in run[0] or "-NonInteractive" not in run[0]:
        fail("prepare.bat must run PowerShell non-interactive with the policy bypassed for itself")
    if not any("Software\\Wine" in l for l in code) or "goto wine" not in text or ":wine" not in lines:
        fail("prepare.bat must stop under Wine/Proton before PowerShell")
    wine = "\n".join(lines[lines.index(":wine") + 1:])
    if "Linux-Proton Easy Setup" not in wine or "#linux-and-steam-deck-easy-setup-experimental" not in wine:
        fail("prepare.bat must direct Proton users to the Linux launcher package")
    if "install.sh" not in wine:
        fail("prepare.bat must point Linux players to install.sh")
    if not any(l.lower() == "exit /b %errorlevel%" for l in code):
        fail("prepare.bat must return PowerShell's exit code")


def check_prepare_args():
    if os.name != "nt" or not shutil.which("powershell"):
        print("skip: prepare.ps1 argument test needs Windows PowerShell")
        return
    tmp = pathlib.Path(tempfile.mkdtemp())
    try:
        tools = tmp / "game dir" / "src" / "tools"
        tools.mkdir(parents=True)
        shutil.copy(TOOLS / "prepare.ps1", tools / "prepare.ps1")
        (tools / "install.ps1").write_text(
            "param([switch]$Prepare,[string]$InstallDir,[string]$LocalTree,[string]$Language,[string]$Iso,"
            "[string]$GameDataDir,[switch]$AcceptMsvcLicense,[switch]$CleanupAfterInstall,[switch]$KeepBuildFiles)\n"
            "[Console]::Out.WriteLine(\"P=$Prepare D=$InstallDir T=$LocalTree L=$Language I=$Iso G=$GameDataDir "
            "A=$AcceptMsvcLicense C=$CleanupAfterInstall K=$KeepBuildFiles\")\nexit 7\n", encoding="ascii")
        disc = tmp / "Afro Samurai (Europe) (En,Fr,Es,It).iso"
        disc.write_bytes(b"x")
        folder = tmp / "extracted, folder"
        folder.mkdir()

        def run(*a):
            r = subprocess.run(["powershell", "-NoProfile", "-NonInteractive", "-ExecutionPolicy", "Bypass",
                                "-File", str(tools / "prepare.ps1"), *a],
                               capture_output=True, text=True, stdin=subprocess.DEVNULL)
            return r.returncode, r.stdout.strip()

        src = str(tmp / "game dir" / "src")
        code, out = run(f"--dir={tmp / 'x y'}", f"--game={disc}", "--accept-msvc-license")
        if code != 7 or out != f"P=True D={tmp / 'x y'} T={src} L=en I={disc} G= A=True C=False K=True":
            fail(f"prepare.ps1 with an .iso: exit {code}, {out}")
        code, out = run(f"--game={folder}", "--delete-build-files")
        if code != 7 or out != f"P=True D={tmp / 'game dir'} T={src} L=en I= G={folder} A=False C=True K=False":
            fail(f"prepare.ps1 with a folder and no --dir: exit {code}, {out}")
        code, out = run("--no-such-flag")
        if code != 2 or "Unknown argument" not in out:
            fail(f"prepare.ps1 must refuse an unknown argument: exit {code}, {out}")
    finally:
        shutil.rmtree(tmp)


def check_install_prepare():
    text = (TOOLS / "install.ps1").read_text(encoding="utf-8")
    if "[switch]$Prepare" not in text:
        fail("install.ps1 has no -Prepare")
    if "InvariantCulture, 'progress {0:0.00} {1}'" not in text:
        fail("progress lines must use InvariantCulture (0.25, not 0,25)")
    if 'Say "wrong-input game $($script:WrongInput)"' not in text:
        fail("install.ps1 -Prepare must report a wrong disc as wrong-input game")
    if "'Already built'" not in text:
        fail("install.ps1 -Prepare must print progress 1 Already built when nothing changed")
    end = text.index("Write-KeyFile $PREP_STAMP")
    if end < text.index("(T 'cl_kept' $gb)"):
        fail("the built stamp must be written after the cleanup, at the very end")
    if text.index("Remove-Item -LiteralPath $PREP_STAMP") > text.index("Step 'git'"):
        fail("the built stamp must be removed before the build starts")
    # tools\ and downloads\ are created empty before the "Already built" check:
    # counted as build files left, the delete option rebuilt on every run.
    left = re.search(r"\$buildLeft = @\(@\(([^)]*)\) \| Where-Object \{(.*?)\n    \}\)", text, re.S)
    if not left or "Get-ChildItem" not in left.group(2) or "-gt 0" not in left.group(2):
        fail("build files left must be folders with content, not the empty ones made at start")
    if text.index("$buildLeft = ") < text.index("New-Item -ItemType Directory -Force -Path $TOOLS, $DLDIR, $STAMPS"):
        fail("expected the empty tool folders to be made before the Already built check (update this check)")
    # A moved or renamed folder: CMake refuses build folders made at the old
    # path, so both are cleared before the game and GPU plugin builds.
    for out in (r"Clear-MovedBuild $appOut (Join-Path $appOut 'build\win-amd64-release')",
                r"Clear-MovedBuild (Join-Path $Root 'rexglue-sdk\out') (Join-Path $Root 'rexglue-sdk\out\build\win-amd64')"):
        if out not in text or text.index(out) > text.index("Step 'build-app'"):
            fail("a moved install must clear build folders made at another path before building: " + out)
    if "CMAKE_CACHEFILE_DIR:INTERNAL=" not in text or "-Encoding UTF8 -Pattern '^CMAKE_CACHEFILE_DIR" not in text:
        fail("Clear-MovedBuild must read CMakeCache.txt's CMAKE_CACHEFILE_DIR as UTF-8")
    # ReXGlue's codegen cannot open its manifest under a non-ASCII path: say so
    # before anything is downloaded, after the Already built exit.
    ascii_stop = text.find(r"if ($Root -match '[^\x20-\x7E]') {")
    if ascii_stop < 0 or not (text.index("'Already built'") < ascii_stop < text.index("Step 'git'")):
        fail("install.ps1 -Prepare must stop early in a folder with non-ASCII letters")
    if "$REBUILD_NEED_GB" not in text or "$needGb = if ($haveTools)" not in text:
        fail("an update with the build tools kept must not ask for the full 20 GB")
    prep = (TOOLS / "prepare.ps1").read_text(encoding="utf-8")
    if "[Console]::OutputEncoding = New-Object Text.UTF8Encoding $false" not in prep:
        fail("prepare.ps1 must write UTF-8 without BOM (the launcher reads UTF-8)")


def check_zip():
    if not shutil.which("git") or not (ROOT / ".git").exists():
        print("skip: building the zip needs a git checkout")
        return
    tmp = pathlib.Path(tempfile.mkdtemp())
    try:
        r = subprocess.run([sys.executable, str(TOOLS / "make_launcher_zip.py"), "--ref", "HEAD", "--out", str(tmp)],
                           capture_output=True, text=True)
        if r.returncode:
            fail("make_launcher_zip.py: " + r.stderr.strip())
        zips = list(tmp.glob("*.zip"))
        version = subprocess.run(["git", "-C", str(ROOT), "show", "HEAD:app/VERSION"],
                                 capture_output=True, text=True).stdout.strip()
        if [z.name for z in zips] != [f"AfroSamuraiRecomp-v{version}-Windows-x64.zip"]:
            fail(f"zip name: {[z.name for z in zips]}")
        with zipfile.ZipFile(zips[0]) as z:
            names = z.namelist()
            top = {n.split("/")[0] for n in names}
            if top != {"recomplauncher.json", "prepare.bat", "src"}:
                fail(f"zip top level: {sorted(top)}")
            for need in ("src/tools/prepare.ps1", "src/tools/install.ps1", "src/app/VERSION", "src/tools/build_win.bat"):
                if need not in names:
                    fail(f"zip lacks {need}")
            for n in names:
                if re.search(r"\.(exe|dll|iso|xex|bin)$", n, re.I):
                    fail(f"zip holds a program or disc file: {n}")
            if b"\r\n" not in z.read("prepare.bat"):
                fail("prepare.bat in the zip needs CRLF line endings")
            expected = subprocess.check_output(["git", "-C", str(ROOT), "show", "HEAD:recomplauncher.json"])
            if z.read("recomplauncher.json") != expected:
                fail("the launcher zip must ship the exact root manifest from the selected commit")
            m = json.loads(z.read("recomplauncher.json"))
            if m.get("prepare", {}).get("program") != ["prepare.bat"]:
                fail("the zip's recomplauncher.json has no setup step")
    finally:
        shutil.rmtree(tmp)


def main():
    check_manifest()
    check_game_reads_data()
    check_bat()
    check_prepare_args()
    check_install_prepare()
    check_zip()
    print("ok: RecompLauncher zip and setup step")


if __name__ == "__main__":
    main()
