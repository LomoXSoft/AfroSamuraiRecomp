#!/usr/bin/env python3
"""Build the standalone Linux assets and the separate Easy Setup archive.

  AfroSamuraiRecomp-v<ver>-Linux-Proton.tar.gz
      RecompLauncher only. Linux preparation and Play scripts, plus source.
      It builds the Windows game for Proton (named Linux-x64 up to v0.4.2).
      The player supplies the disc. Older tags keep their original two assets.

  afrorecomp-linux-src-v<ver>.tar.gz
      `git archive` of the tag with LF line endings and the prefix
      afrorecomp-v<ver>/, the same files a `git clone` of that tag gives.
  AfroSamuraiRecomp-Linux-v<ver>.desktop
      A double-clickable launcher (KDE on SteamOS, GNOME, ...). It opens a
      terminal, downloads that tarball from the tag's GitHub release, checks
      its SHA-256 (written in here), unpacks it to a temporary folder and runs
      its install.sh: with --update when ~/Games/AfroSamuraiRecomp is already
      an installation (afrorecomp/app/VERSION), else as a new install that asks
      its questions. It waits for
      Enter at the end so the window stays readable.

usage: python3 tools/linux/make_release_assets.py --ref v0.4.1 --out <dir>
"""

from __future__ import annotations

import argparse
import gzip
import hashlib
import io
import json
import pathlib
import re
import subprocess
import tarfile

REPO_URL = "https://github.com/LomoXSoft/AfroSamuraiRecomp"
ROOT = pathlib.Path(__file__).resolve().parents[2]


def fail(msg: str) -> None:
    raise SystemExit(f"linux assets: {msg}")


def desktop_text(ver: str, tarball: str, sha: str) -> str:
    url = f"{REPO_URL}/releases/download/v{ver}/{tarball}"
    src = f"afrorecomp-v{ver}"
    # One bash -c argument in single quotes, as other SteamOS installers ship it.
    # Desktop-entry rules: no % (field codes), no backslash (escapes), and no
    # single quote inside the script.
    script = "; ".join([
        "W=$(mktemp -d)",
        f"T={tarball}",
        "D=$HOME/Games/AfroSamuraiRecomp",
        f'echo "AfroSamuraiRecomp v{ver} for Linux and SteamOS (Proton)"',
        "echo",
        f'if curl -fL --retry 3 -o "$W/$T" {url} '
        f'&& echo "{sha}  $W/$T" | sha256sum -c - '
        f'&& tar -xzf "$W/$T" -C "$W"; then '
        f'if [ -f "$D/afrorecomp/app/VERSION" ]; then '
        f'echo "Updating $D"; bash "$W/{src}/install.sh" --update --dir "$D"; '
        f'else bash "$W/{src}/install.sh"; fi; '
        'else echo "The download or its SHA-256 check failed. Nothing was installed."; fi',
        "echo",
        'read -r -p "Press Enter to close this window. " x',
    ])
    for bad in ("%", "\\", "'"):
        if bad in script:
            fail(f"launcher script contains {bad!r}")
    # install.sh refuses to update while `pgrep -f 'afrorecomp\.exe'` finds a
    # process; this command line must not match it.
    if "afrorecomp.exe" in script:
        fail("launcher script names afrorecomp.exe, which install.sh would see as the running game")
    return "\n".join([
        "[Desktop Entry]",
        "Type=Application",
        f"Name=Install Afro Samurai Recomp v{ver}",
        "Comment=Builds the Windows game from your own disc and sets it up for Proton",
        "Icon=applications-games",
        "Terminal=true",
        "StartupNotify=false",
        f"Exec=bash -c '{script}'",
        "",
    ])


def linux_manifest(windows: bytes) -> bytes:
    # Share the disc checks, settings, saves and license with the Windows ZIP.
    manifest = json.loads(windows)
    manifest["start"]["program"] = ["play.sh"]
    # The cross-build uses Proton's D3D12 translation, not native Windows Vulkan.
    manifest["settings"] = [s for s in manifest["settings"] if s["id"] != "gpu"]
    prep = manifest["prepare"]
    prep["program"] = ["prepare.sh"]
    prep["args"] = ["--game={input:game}"]
    prep["done"] = ["{install}/game/bin/" + name for name in
                    ("afrorecomp.exe", "rexruntime.dll", "rexgpu-xenos.dll")]
    prep["done"].append("{install}/game/prepared.json")
    for option in prep["options"]:
        if option["id"] == "msvc":
            option.pop("os", None)
            option["label"] = "Microsoft C++ runtime and Windows SDK"
        elif option["id"] == "delete_build_files":
            option["note"] = "Saves space. Updates will download the tools again and rebuild everything."
    manifest["system"] = {"linux": {"glibc": "2.34", "graphics": {"vulkan": "1.3"}}}
    manifest["inputs"][0]["help"] = (
        "Select your Xbox 360 ISO or the extracted folder containing default.xex, common and xbox2. "
        "Allow 20 GiB for the build. Play requires Proton.")
    return (json.dumps(manifest, indent=2, ensure_ascii=False) + "\n").encode()


def launcher_archive(source: pathlib.Path, output: pathlib.Path, revision: str) -> bool:
    """Repack only tracked source from the same LF archive as the desktop installer."""
    with tarfile.open(source, "r:gz") as src:
        files = {f.name.split("/", 1)[1]: f for f in src if f.isfile()}
        if "tools/linux/prepare.py" not in files:
            return False
        when = files["install.sh"].mtime
        with output.open("wb") as raw, gzip.GzipFile(filename="", fileobj=raw, mode="wb", mtime=0) as gz, \
                tarfile.open(fileobj=gz, mode="w") as dst:
            def add(name: str, data: bytes, mode: int = 0o644) -> None:
                info = tarfile.TarInfo(name)
                info.mode, info.size, info.mtime = mode, len(data), when
                dst.addfile(info, io.BytesIO(data))

            add("recomplauncher.json", linux_manifest(src.extractfile(files["recomplauncher.json"]).read()))
            add("build-id", (revision + "\n").encode())
            for name in ("prepare.sh", "play.sh"):
                add(name, src.extractfile(files.pop("tools/linux/" + name)).read(), 0o755)
            for name, member in files.items():
                if name.endswith("recomplauncher.json"):
                    continue
                if name in ("LICENSE", "install.sh") or name.startswith(("app/", "tools/", "patches/")):
                    add("src/" + name, src.extractfile(member).read())
    return True


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("--ref", required=True, help="release tag, for example v0.4.1")
    ap.add_argument("--launcher-only", action="store_true", help="build a local launcher archive from any commit")
    ap.add_argument("--out", type=pathlib.Path, required=True)
    args = ap.parse_args()
    m = re.fullmatch(r"v(\d+(?:\.\d+)+)", args.ref)
    if not m and not args.launcher_only:
        fail("--ref must be a release tag like v0.4.1")

    def git(*a: str) -> bytes:
        return subprocess.run(["git", "-C", str(ROOT), *a], check=True, capture_output=True).stdout

    commit = git("rev-parse", "--verify", f"{args.ref}^{{commit}}").decode().strip()
    ver = git("show", f"{commit}:app/VERSION").decode().strip()
    if not re.fullmatch(r"\d+(?:\.\d+)+", ver) or (m and m.group(1) != ver):
        fail(f"app/VERSION at {args.ref} is {ver}")
    args.out.mkdir(parents=True, exist_ok=True)
    tarball = f"afrorecomp-linux-src-v{ver}.tar.gz"
    launcher = args.out / f"AfroSamuraiRecomp-v{ver}-Linux-Proton.tar.gz"
    if args.launcher_only:
        import tempfile
        with tempfile.TemporaryDirectory() as tmp:
            tar_path = pathlib.Path(tmp) / tarball
            git("-c", "core.autocrlf=false", "-c", "core.eol=lf", "archive", "--format=tar.gz",
                "--prefix=src/", "-o", str(tar_path), commit)
            if not launcher_archive(tar_path, launcher, commit):
                fail("this revision predates Linux Easy Setup")
        print(launcher)
        return
    tar_path = args.out / tarball
    # LF everywhere, whatever this checkout's autocrlf says; .gitattributes still applies.
    git("-c", "core.autocrlf=false", "-c", "core.eol=lf", "archive", "--format=tar.gz",
        f"--prefix=afrorecomp-v{ver}/", "-o", str(tar_path.resolve()), args.ref)
    sha = hashlib.sha256(tar_path.read_bytes()).hexdigest()
    desk = args.out / f"AfroSamuraiRecomp-Linux-v{ver}.desktop"
    desk.write_bytes(desktop_text(ver, tarball, sha).encode("utf-8"))
    assets = [tar_path, desk]
    if launcher_archive(tar_path, launcher, commit):
        assets.append(launcher)
    for p in assets:
        print(f"{p.name}  {p.stat().st_size} bytes  sha256 {hashlib.sha256(p.read_bytes()).hexdigest()}")


if __name__ == "__main__":
    main()
