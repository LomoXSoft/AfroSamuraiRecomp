#!/usr/bin/env python3
"""Build AfroSamuraiRecomp-v<version>-Windows-x64.zip, the release file RecompLauncher installs.

RecompLauncher (recomplauncher.com) does not run setup programs. It unpacks a
release zip into the game's folder and runs the zip's own setup step there
("prepare" in its recomplauncher.json). This zip holds:

  recomplauncher.json   tools/recomplauncher.json plus the setup step: the
                        player's disc as an input, prepare.bat, the files a
                        finished build leaves, the Microsoft license tick
  prepare.bat           runs src/tools/prepare.ps1, which runs
                        tools/install.ps1 -Prepare in the game's folder
  src/                  the source of one commit, the same files as the
                        setup's AfroSamuraiRecomp-setup-v<version>-files.bin

No game files and no program built from them. The build happens on the
player's PC from their own disc, as with the setup.

  python tools/make_launcher_zip.py --sync-manifest
  python tools/make_launcher_zip.py --ref v0.4.0 --out <folder>

The source is `git archive` of that commit with CRLF line endings, as the
release setup is built (tools/build_release_setup.ps1).
"""

from __future__ import annotations

import argparse
import hashlib
import importlib.util
import io
import json
import pathlib
import subprocess
import tarfile
import tempfile
import zipfile

HERE = pathlib.Path(__file__).resolve().parent
XBOX_TITLE_ID = "4E4D07D8"  # Afro Samurai, Europe and USA discs alike
MSVC_LICENSE = "https://go.microsoft.com/fwlink/?LinkId=2327714"

LAUNCHER_PARTS = {
    "inputs": [
        {
            "id": "game",
            "label": "Your Afro Samurai disc, Europe or USA: the Xbox 360 disc image (.iso), or the folder extracted from it",
            "help": "The game is built on your PC from it. About 20 GB must be free; the first build takes 20 to 60 minutes.",
            "formats": [{"type": "file", "extensions": ["iso"]}, {"type": "folder"}],
            "check": {"ids": [XBOX_TITLE_ID]},
        }
    ],
    "prepare": {
        "program": ["prepare.bat"],
        # The copy is one argument: with keeps_copy the launcher leaves out every
        # argument that holds {input:game} when it rebuilds without the copy.
        "args": ["--dir={install}", "--game={input:game}"],
        "label": "Building the game from your disc",
        "done": [
            "{install}/game/afrorecomp.exe",
            "{install}/game/rexruntime.dll",
            "{install}/game/rexgpu-xenos.dll",
        ],
        "keeps_copy": True,
        "options": [
            {
                "id": "msvc",
                "label": "Microsoft C++ compiler and Windows SDK",
                "note": "Downloaded from Microsoft into the game's folder to build the game. Nothing is installed in Windows.",
                "os": ["windows"],
                "required": True,
                "args": ["--accept-msvc-license"],
                "license": {"name": "Microsoft Visual Studio Build Tools license terms", "url": MSVC_LICENSE},
            },
            {
                "id": "delete_build_files",
                "label": "Delete the build tools after building",
                "note": "Frees about 8 GB. Every update then downloads them again (about 2 GB) and builds the whole game again.",
                "default": False,
                "args": ["--delete-build-files"],
            },
        ],
    },
    "system": {"windows": {"version": "10", "graphics": {"d3d12": "11_0"}}},
}


def load_payload_module():
    spec = importlib.util.spec_from_file_location("pack_setup_payload", HERE / "pack_setup_payload.py")
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def launcher_manifest(base: dict) -> dict:
    """The repo's manifest with the setup step, inputs right after start."""
    out: dict = {}
    for key, value in base.items():
        out[key] = value
        if key == "start":
            out["inputs"] = LAUNCHER_PARTS["inputs"]
            out["prepare"] = LAUNCHER_PARTS["prepare"]
    out["system"] = LAUNCHER_PARTS["system"]
    folders = dict(out.get("folders", {}))
    folders = {"game": [{"path": "{install}/game"}], **folders}
    out["folders"] = folders
    return out


def manifest_bytes(repo: pathlib.Path) -> bytes:
    base = json.loads((repo / "tools" / "recomplauncher.json").read_text(encoding="utf-8"))
    return (json.dumps(launcher_manifest(base), indent=2, ensure_ascii=False) + "\n").encode("utf-8")


def release_manifest(src: pathlib.Path) -> bytes:
    expected = manifest_bytes(src)
    path = src / "recomplauncher.json"
    if not path.exists():
        # Tags through v0.4.0 predate the repo-root copy.
        return expected
    data = path.read_bytes()
    if data != expected:
        raise SystemExit("Stale recomplauncher.json in the selected commit. "
                         "Run python tools/make_launcher_zip.py --sync-manifest and commit it.")
    return data


def export(repo: pathlib.Path, ref: str, dest: pathlib.Path) -> tuple[str, int]:
    commit = subprocess.run(["git", "-C", str(repo), "rev-parse", "--verify", f"{ref}^{{commit}}"],
                            check=True, capture_output=True, text=True).stdout.strip()
    tar = subprocess.run(["git", "-C", str(repo), "-c", "core.autocrlf=true", "archive", "--format=tar", commit],
                         check=True, capture_output=True).stdout
    with tarfile.open(fileobj=io.BytesIO(tar)) as t:
        t.extractall(dest, filter="data")
    when = int(subprocess.run(["git", "-C", str(repo), "show", "-s", "--format=%ct", commit],
                              check=True, capture_output=True, text=True).stdout.strip())
    return commit, when


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--ref", help="commit to package (default HEAD)")
    mode = ap.add_mutually_exclusive_group(required=True)
    mode.add_argument("--out", type=pathlib.Path)
    mode.add_argument("--sync-manifest", action="store_true",
                      help="refresh recomplauncher.json from the working tree instead of building a zip")
    ap.add_argument("--repo", type=pathlib.Path, default=HERE.parent)
    args = ap.parse_args()
    if args.sync_manifest:
        if args.ref:
            ap.error("--sync-manifest uses the working tree and does not take --ref")
        path = args.repo / "recomplauncher.json"
        path.write_bytes(manifest_bytes(args.repo))
        print(f"wrote {path}")
        return

    with tempfile.TemporaryDirectory(prefix="afro-launcher-zip-") as tmp:
        src = pathlib.Path(tmp) / "src"
        src.mkdir()
        commit, when = export(args.repo, args.ref or "HEAD", src)
        version = (src / "app" / "VERSION").read_text(encoding="utf-8").strip()
        files = load_payload_module().collect(src, src)
        manifest = release_manifest(src)
        bat = (src / "tools" / "prepare.bat").read_bytes()
        if b"\r\n" not in bat:
            bat = bat.replace(b"\n", b"\r\n")

        import time
        stamp = time.gmtime(when)[:6]
        name = f"AfroSamuraiRecomp-v{version}-Windows-x64.zip"
        args.out.mkdir(parents=True, exist_ok=True)
        out = args.out / name

        def add(z: zipfile.ZipFile, arc: str, data: bytes) -> None:
            info = zipfile.ZipInfo(arc, date_time=stamp)
            info.compress_type = zipfile.ZIP_DEFLATED
            info.external_attr = 0o644 << 16
            z.writestr(info, data)

        with zipfile.ZipFile(out, "w") as z:
            add(z, "recomplauncher.json", manifest)
            add(z, "prepare.bat", bat)
            for rel, data in files:
                add(z, "src/" + rel, data)

    data = out.read_bytes()
    print(f"commit {commit}")
    print(f"built {out}")
    print(f"files {len(files) + 2}")
    print(f"bytes {len(data)}")
    print(f"sha256 {hashlib.sha256(data).hexdigest()}")


if __name__ == "__main__":
    main()
