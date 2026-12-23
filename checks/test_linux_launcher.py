#!/usr/bin/env python3
"""Exercise the unpacked Linux archive without a disc, downloads or license acceptance.

python3 checks/test_linux_launcher.py [path/to/AfroSamuraiRecomp-v...-Linux-Proton.tar.gz]
"""
import hashlib
import io
import json
import os
import shutil
from pathlib import Path
import subprocess
import sys
import tarfile
import tempfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools/linux"))
from make_release_assets import launcher_archive


def fixture_source(tmp):
    # Exercise packaging on an uncommitted checkout too, without relying on
    # Git for Windows worktree paths working inside WSL.
    src = tmp / "source.tar.gz"
    with tarfile.open(src, "w:gz") as tar:
        for name in ("app/VERSION", "install.sh", "recomplauncher.json", "tools/recomplauncher.json",
                     "tools/linux/play.sh", "tools/linux/prepare.sh", "tools/linux/prepare.py",
                     "tools/region_config.py", "tools/xiso_extract.py"):
            data = (ROOT / name).read_bytes().replace(b"\r\n", b"\n")
            info = tarfile.TarInfo("test/" + name)
            info.size = len(data)
            tar.addfile(info, io.BytesIO(data))
    path = tmp / "launcher.tar.gz"
    assert launcher_archive(src, path, "test-revision")
    return path


def test_archive(path, root):
    with tarfile.open(path) as tar:
        assert [p for p in tar.getnames() if p.endswith("recomplauncher.json")] == ["recomplauncher.json"]
        for name in ("play.sh", "prepare.sh"):
            assert tar.getmember(name).mode & 0o111
            assert b"\r" not in tar.extractfile(name).read()
        assert not any(n.lower().endswith((".exe", ".iso", ".xex", ".dll", ".pe", ".apk"))
                       for n in tar.getnames())
        tar.extractall(root, filter="data")
    manifest = json.loads((root / "recomplauncher.json").read_bytes())
    version = (root / "src/app/VERSION").read_text().strip()
    assert manifest["config"][0]["new"]["version"] == version
    original = json.loads((ROOT / "recomplauncher.json").read_bytes())
    assert manifest["settings"] == [s for s in original["settings"] if s["id"] != "gpu"]
    for key in ("config", "saves", "actions"):
        assert manifest[key] == original[key]
    assert manifest["inputs"][0]["check"]["ids"] == ["4E4D07D8"]
    assert manifest["start"]["program"] == ["play.sh"]
    prep = manifest["prepare"]
    assert prep["program"] == ["prepare.sh"]
    assert prep["args"] == ["--game={input:game}"] and prep["keeps_copy"]
    license_option = next(o for o in prep["options"] if o["id"] == "msvc")
    assert license_option["required"] and "os" not in license_option and license_option["license"]["url"]
    return manifest


def exercise(root, manifest):
    for f in ("prepare.sh", "play.sh", "src/install.sh"):
        subprocess.run(["bash", "-n", root / f], check=True)

    def call(*args, ok=True, env=None, program="prepare.sh"):
        r = subprocess.run([root / program, *args], cwd=root.parent,
                           stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
                           timeout=15, env=env, stdin=subprocess.DEVNULL)
        assert (r.returncode == 0) == ok, (args, r.stdout)
        return r.stdout

    assert "wrong-input game" in call(ok=False)
    assert "wrong-input game No default.xex" in call("--game=" + str(root), ok=False)
    disc = root.parent / "My game [EU] & copy"
    disc.mkdir()
    xex = disc / "default.xex"
    xex.write_bytes(b"other game")
    assert "wrong-input game" in call("--game=" + str(disc), ok=False)
    bad = root.parent / "bad.iso"
    bad.write_bytes(b"no disc")
    assert "wrong-input game" in call("--game=" + str(bad), ok=False)
    assert not (root / ".afro-build").exists()

    # Only the disposable fixture accepts fake disc bytes. Replace the build
    # script before passing any options. It must not download or compile.
    (root / "src/tools/region_config.py").write_text(
        "XEX_SHA1 = {" + repr(hashlib.sha1(b"disc").hexdigest()) + ": 'eu'}\n")
    (root / "src/install.sh").write_text("""set -eu
test "$1" = --dir && test "$3" = --prepare && test "$4" = --gamedata
test -f "$5/default.xex" && test "$6" = --accept-msvc-license || exit 10
mkdir -p "$2/game" "$2/.install"
touch "$2/.install/build.done"
echo build >> "$2/calls"
echo new > "$2/game/afrorecomp.exe"
if test -f "$2/fail"; then exit 7; fi
touch "$2/game/rexgpu-xenos.dll" "$2/game/rexruntime.dll"
""")
    xex.write_bytes(b"disc")
    for d in ("common", "xbox2"):
        (disc / d).mkdir()
    pick = "--game=" + str(disc)
    accept = "--accept-msvc-license"
    assert "license" in call(pick, ok=False)
    # CI or SteamOS can put /tmp on a small RAM disk. Check that the real
    # space guard fires there, then simulate an existing compiler cache.
    if shutil.disk_usage(root).free < 20 * 1024**3:
        assert "20 GiB" in call(pick, accept, ok=False)
        stamp = root / ".afro-build/.install/build.done"
        stamp.parent.mkdir(parents=True)
        stamp.touch()
    assert "progress 1 Ready" in call(pick, accept)
    for done in manifest["prepare"]["done"]:
        assert Path(done.replace("{install}", str(root))).is_file()
    assert "Already built" in call(pick, accept)
    assert "Already built" in call(accept)
    work = root / ".afro-build"
    assert (work / "calls").read_text().splitlines() == ["build"]
    exe = root / "game/bin/afrorecomp.exe"
    exe.write_text("working")
    (root / "build-id").write_text("next-release")
    (work / "fail").touch()
    (disc / "common/change").touch()
    assert "Build failed" in call(pick, accept, ok=False)
    assert exe.read_text() == "working"
    assert not (root / "game/gamedata/common/change").exists()
    (work / "fail").unlink()
    assert "Ready" in call(accept, "--delete-build-files")
    assert not work.exists() and exe.read_text().strip() == "new"
    assert not list(root.glob(".afro-stage-*"))
    assert json.loads((root / "recomplauncher.json").read_bytes()) == manifest

    # Simulate the Steam Deck layout. Check executable path, arguments and
    # Proton's Windows view of the launcher's settings / saves directory.
    steam = root.parent / "Steam library"
    proton = steam / "steamapps/common/Proton 10.0/proton"
    proton.parent.mkdir(parents=True)
    proton.write_text('#!/bin/bash\nprintf "%s\\n" "$PWD" "$RECOMPLAUNCHER_DATA" "$@"\n')
    proton.chmod(0o755)
    data = root.parent / "My saves"
    env = dict(PATH="/usr/bin:/bin", HOME=str(root.parent), STEAM_COMPAT_CLIENT_INSTALL_PATH=str(steam),
               RECOMPLAUNCHER_DATA=str(data))
    args = manifest["start"]["args"]
    # Only redirect sysfs in this disposable copy. Run the same launcher for
    # a desktop, both Deck models and a non-Valve device with the same name.
    dmi = root.parent / "test dmi"
    dmi.mkdir()
    play = root / "play.sh"
    script = play.read_text()
    assert "/sys/class/dmi/id" in script
    play.write_text(script.replace("/sys/class/dmi/id", '"$HOME/test dmi"'))
    cfg = data / "afro_language.cfg"
    output = call(*args, program="play.sh", env=env)
    assert output.splitlines() == [str(exe.parent), "Z:" + str(data).replace("/", "\\"), "run", str(exe), *args], output

    assert not cfg.exists()
    (dmi / "sys_vendor").write_text("Valve\n")
    (dmi / "product_name").write_text("Other\n")
    call(*args, program="play.sh", env=env)
    assert not cfg.exists()
    (dmi / "product_name").write_text("Jupiter\n")
    call(*args, program="play.sh", env=env)
    assert cfg.read_text() == "control=1\n"
    (dmi / "product_name").write_text("Galileo\n")
    cfg.write_bytes(b"ask=0\r\nfps=60")
    call(*args, program="play.sh", env=env)
    assert cfg.read_text().splitlines() == ["ask=0", "fps=60", "control=1"]
    for value in (b"0", b"1", b"2"):
        original = b"ask=0\r\ncontrol = " + value + b"\r\n"
        cfg.write_bytes(original)
        call(*args, program="play.sh", env=env)
        assert cfg.read_bytes() == original
    (dmi / "sys_vendor").write_text("Other\n")
    cfg.unlink()
    call(*args, program="play.sh", env=env)
    assert not cfg.exists()


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as d:
        tmp = Path(d).resolve()
        archive = Path(sys.argv[1]) if len(sys.argv) > 1 else fixture_source(tmp)
        install = tmp / "Recomp Library [test]" / "afrosamurairecomp"
        manifest = test_archive(archive, install)
        if sys.platform.startswith("linux"):
            exercise(install, manifest)
        else:
            print("skip: run on Linux to test preparation and Play")
        print("ok: Linux launcher archive")
