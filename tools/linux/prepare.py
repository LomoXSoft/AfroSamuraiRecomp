#!/usr/bin/env python3
"""Linux Easy Setup. Run from the unpacked release, never from a development tree."""
import argparse
import fcntl
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

SRC = Path(__file__).resolve().parents[2]
ROOT = SRC.parent
GAME = ROOT / "game"
WORK = ROOT / ".afro-build"
OUTPUTS = ("afrorecomp.exe", "rexruntime.dll", "rexgpu-xenos.dll")
sys.path.insert(0, str(SRC / "tools"))
from region_config import XEX_SHA1


def wrong(reason):
    print("wrong-input game " + reason, flush=True)
    raise SystemExit(1)


def check_xex(folder):
    xex = folder / "default.xex"
    if not xex.is_file():
        wrong("No default.xex. Select your Afro Samurai Xbox 360 ISO or the extracted disc folder.")
    digest = hashlib.sha1(xex.read_bytes()).hexdigest()
    if digest not in XEX_SHA1:
        wrong("Choose the European or USA retail disc of Afro Samurai.")
    return digest


def check_disc(folder):
    digest = check_xex(folder)
    if not all((folder / name).is_dir() for name in ("common", "xbox2")):
        wrong("Incomplete disc. Choose the folder containing default.xex, common and xbox2.")
    return digest


def extract(iso, target, prefix):
    result = subprocess.run([sys.executable, "-B", SRC / "tools/xiso_extract.py",
                             iso, target, prefix])
    if result.returncode:
        wrong("Cannot extract this disc. Check your Xbox 360 ISO and the available disk space.")


def identify(source, temp):
    """Check inputs before any network access. Rebuilds can omit the disc entirely."""
    kept = GAME / "gamedata"
    if source is None or source == kept:
        if not kept.is_dir():
            wrong("Choose your Afro Samurai ISO or extracted disc folder to build the game.")
        return check_disc(kept), None
    if WORK == source or WORK in source.parents:
        wrong("Choose your original disc outside the temporary build folder.")
    if source.is_dir():
        digest = check_disc(source)
        if ROOT == source or source in ROOT.parents:
            wrong("Choose the extracted disc folder outside the installation folder.")
        # Copying links could put unrelated files into the game or leave it
        # dependent on the original folder after the player removes it.
        meta = hashlib.sha256()
        for path in sorted(source.rglob("*")):
            if path.is_symlink() or not (path.is_dir() or path.is_file()):
                wrong("Please use a regular extracted disc folder without links.")
            if path.is_file():
                stat = path.stat()
                meta.update(f"{path.relative_to(source)}:{stat.st_size}:{stat.st_mtime_ns}\n".encode())
        return digest, meta.hexdigest()
    if not source.is_file() or source.suffix.lower() != ".iso":
        wrong("Select your Afro Samurai Xbox 360 ISO or the extracted disc folder.")
    probe = temp / "probe"
    extract(source, probe, "/default.xex")
    digest = check_xex(probe)
    info = source.stat()
    return digest, f"{source}:{info.st_size}:{info.st_mtime_ns}"


def publish(temp, data, state):
    """Keep the previous binary and disc together if either rename fails."""
    GAME.mkdir(exist_ok=True)
    stamp = temp / "prepared.json"
    stamp.write_text(json.dumps(state), encoding="utf-8")
    changes = [(WORK / "game", GAME / "bin")]
    if data != GAME / "gamedata":
        changes.append((data, GAME / "gamedata"))
    changes.append((stamp, GAME / "prepared.json"))
    undo = []
    try:
        for new, old in changes:
            if old.exists():
                backup = temp / ("old-" + old.name)
                old.rename(backup)
                undo.append((backup, old))
            new.rename(old)
            undo.append((old, new))
    except OSError:
        for src, dst in reversed(undo):
            src.rename(dst)
        raise


def prepare(args, temp):
    print("progress 0.02 Checking the disc", flush=True)
    source = Path(args.game).resolve() if args.game else None
    digest, identity = identify(source, temp)
    if not args.accept_msvc_license:
        sys.exit("Accept the Microsoft Build Tools license in Easy Setup before building.")
    try:
        old = json.loads((GAME / "prepared.json").read_text(encoding="utf-8"))
    except (OSError, ValueError):
        old = {}
    data = GAME / "gamedata"
    reuse = identity is None or (old.get("copy") == identity and old.get("xex") == digest
                                 and (data / "default.xex").is_file()
                                 and all((data / d).is_dir() for d in ("common", "xbox2"))
                                 and hashlib.sha1((data / "default.xex").read_bytes()).hexdigest() == digest)
    state = {"revision": (ROOT / "build-id").read_text().strip(),
             "copy": identity if identity is not None else old.get("copy"), "xex": digest}
    if reuse and state == old and all((GAME / "bin" / n).is_file() for n in OUTPUTS):
        return "Already built"
    if not (WORK / ".install/build.done").exists() and shutil.disk_usage(ROOT).free < 20 * 1024**3:
        sys.exit("Free at least 20 GiB on the game drive and run Easy Setup again.")
    if not reuse:
        data = temp / "disc"
        print("progress 0.07 Copying game files", flush=True)
        if source.is_dir():
            shutil.copytree(source, data)
        else:
            extract(source, data, "/")
        if check_disc(data) != digest:
            wrong("The selected disc changed while it was being copied.")
    # Only the installer owns this cache. It never writes the live game or
    # the archive's root manifest, even on a failed or cancelled rebuild.
    if (WORK / "game").exists():
        shutil.rmtree(WORK / "game")
    cmd = ["bash", SRC / "install.sh", "--dir", WORK, "--prepare", "--gamedata", data,
           "--accept-msvc-license", "--language", "en"]
    if subprocess.run(cmd).returncode:
        sys.exit("Build failed. See .afro-build/install.log in the game's folder.")
    if not all((WORK / "game" / n).is_file() for n in OUTPUTS):
        sys.exit("The build is incomplete. Run Easy Setup again.")
    publish(temp, data, state)
    return "Ready to play"


def main():
    parser = argparse.ArgumentParser(allow_abbrev=False)
    parser.add_argument("--game")
    parser.add_argument("--accept-msvc-license", action="store_true")
    parser.add_argument("--delete-build-files", action="store_true")
    args = parser.parse_args()
    if SRC.name != "src" or not (ROOT / "build-id").is_file():
        sys.exit("Run Easy Setup from the Linux launcher archive.")
    if any(p.is_symlink() for p in (WORK, GAME, GAME / "gamedata", GAME / "bin")):
        sys.exit("The install folder contains linked build or game directories.")
    with (ROOT / "build-id").open("rb") as lock:
        try:
            fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BlockingIOError:
            sys.exit("Easy Setup is already running for this game.")
        with tempfile.TemporaryDirectory(dir=ROOT, prefix=".afro-stage-") as tmp:
            result = prepare(args, Path(tmp))
        if args.delete_build_files and WORK.is_dir():
            shutil.rmtree(WORK)
    print("progress 1 " + result)


if __name__ == "__main__":
    try:
        main()
    except OSError as error:
        sys.exit(f"Easy Setup could not access a file: {error}")
