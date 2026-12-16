#!/usr/bin/env python3
"""The update stamp table in install.ps1 matches the C++ contract."""

from pathlib import Path
import sys

root = Path(__file__).resolve().parents[1]
ps1 = (root / "tools" / "install.ps1").read_text(encoding="utf-8")
header = (root / "tools" / "afrosetup_cmd.h").read_text(encoding="utf-8")
cpp = (root / "tools" / "afrosetup.cpp").read_text(encoding="utf-8")


def fail(msg: str) -> None:
    print("FAIL:", msg, file=sys.stderr)
    raise SystemExit(1)


pairs = [
    ("git", r"tools\git\cmd\git.exe"),
    ("cmake", r"tools\cmake\bin\cmake.exe"),
    ("ninja", r"tools\ninja\ninja.exe"),
    ("python", r"tools\python\python.exe"),
    ("llvm", r"tools\llvm\bin\clang++.exe"),
    ("msvc", r"tools\msvc\setup_x64.bat"),
    ("sdk", r"sdk\win-amd64\bin\rexglue.exe"),
    ("rexglue-src", r"rexglue-sdk\.git"),
    ("gamedata", r"gamedata\default.xex"),
]
for stamp, rel in pairs:
    if f"'{stamp}'" not in ps1 or rel not in ps1:
        fail(f"install.ps1 missing reuse rule {stamp} -> {rel}")
    slash = rel.replace("\\", "/").replace(r"\.git", "/.git")
    if slash not in header and rel.replace("\\", "/") not in header:
        fail(f"header missing {slash}")
for stamp in ("build-app", "build-gpu", "build"):
    if f"'{stamp}'" not in ps1 or f'"{stamp}"' not in header:
        fail(f"rebuild stamp {stamp} missing")
for required in (
    "afrorecomp.exe is running",
    "will not stop it",
    "afro_language.cfg not rewritten",
    "Previous program files were put back",
    "gamedata",
    "[switch]$Update",
):
    if required not in ps1:
        fail(f"install.ps1 missing {required}")
# The setup may stop only the build it started (Cancel): its job object, or
# without one the install.ps1 process it holds. Never the game or anything else,
# and it neither lists nor opens other processes.
if cpp.count("TerminateProcess(") != 1 or "if (g_proc) TerminateProcess(g_proc, code);" not in cpp:
    fail("setup UI terminates a process other than the install.ps1 it started")
if cpp.count("TerminateJobObject(") != 1 or "TerminateJobObject(g_job, code);" not in cpp:
    fail("Cancel no longer stops the started build's job")
for name in ("OpenProcess(", "CreateToolhelp32Snapshot", "Process32"):
    if name in cpp:
        fail(f"setup UI uses {name}")
if "kSource" in cpp:
    fail("source choice page returned")
# The bootstrap and Ninja must agree on the sorted codegen inputs.
build = (root / "tools/build_win.bat").read_text(encoding="utf-8")
if r'codegen "%CD%\afrorecomp_manifest.toml"' not in build:
    fail("Windows bootstrap must pass the absolute manifest path used by CMake")

# Keep the scratch index complete if a new patch starts touching another tree.
for patch in (root / "patches/rexglue").glob("*.patch"):
    for line in patch.read_text(encoding="utf-8").splitlines():
        if line.startswith(("--- ", "+++ ")):
            path = line[4:].split("\t")[0]
            if path != "/dev/null" and not path.startswith(
                ("a/src/", "b/src/", "a/include/", "b/include/")
            ):
                fail(f"{patch.name} targets {path} outside the patch check index")
for script in ("tools/build_gpu_plugin.bat", "install.sh"):
    text = (root / script).read_text(encoding="utf-8")
    if "git add -A -- src include" not in text or "git add -u " in text:
        fail(f"{script} must limit the SDK patch check to src and include")
print("update contract: ok")
