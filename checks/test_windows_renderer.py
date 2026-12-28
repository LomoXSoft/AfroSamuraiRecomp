#!/usr/bin/env python3
"""Windows renderer smoke tests with a local game build and the player's own disc.

Run with two paths, afrorecomp.exe and the extracted gamedata directory.
Each test uses a private RecompLauncher data directory and a windowed game.
No files in the install or the player's save directory are edited.
"""
import ctypes
from ctypes import wintypes
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time


def close_game(proc):
    if proc.poll() is not None:
        return
    user = ctypes.WinDLL("user32")

    @ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
    def close(hwnd, unused):
        pid = wintypes.DWORD()
        user.GetWindowThreadProcessId(wintypes.HWND(hwnd), ctypes.byref(pid))
        if pid.value == proc.pid and user.IsWindowVisible(wintypes.HWND(hwnd)):
            user.PostMessageW(wintypes.HWND(hwnd), 0x0010, 0, 0)  # WM_CLOSE
        return True

    user.EnumWindows(close, 0)
    try:
        proc.wait(timeout=12)
    except subprocess.TimeoutExpired:
        proc.kill()
        proc.wait()
        raise


def run(exe, disc, label, cfg, expect, args=(), missing=False):
    with tempfile.TemporaryDirectory() as work:
        root = Path(work)
        log = root / "afro.log"
        (root / "afro_language.cfg").write_text(
            "language = 1\nask = 0\nwindow = 1\n" + cfg + "\n", encoding="ascii")
        env = dict(os.environ, RECOMPLAUNCHER="1", RECOMPLAUNCHER_DATA=work,
                   RECOMPLAUNCHER_MODE="desktop")
        env.pop("REX_GPU", None)
        if missing:
            # Only this child sees an empty driver list. Never change the system.
            env["VK_DRIVER_FILES"] = str(root / "absent.json")
            env["VK_ICD_FILENAMES"] = env["VK_DRIVER_FILES"]
        cmd = [str(exe), "--gpu_plugin=xenos", "--audio_mute=true", "--fullscreen=false",
               f"--game_data_root={disc}", f"--log_file={log}", *args]
        proc = subprocess.Popen(cmd, cwd=work, env=env, stdout=subprocess.DEVNULL,
                                stderr=subprocess.DEVNULL)
        try:
            deadline = time.monotonic() + 40
            while proc.poll() is None and time.monotonic() < deadline:
                if log.exists():
                    text = log.read_text(encoding="utf-8", errors="replace")
                    if text.count("afro fps: guest") >= 2:
                        for marker in expect:
                            if marker not in text:
                                raise AssertionError(f"{label} missing {marker}")
                        if "[error] [gpu]" in text and not missing:
                            raise AssertionError(f"{label} logged a GPU error")
                        break
                time.sleep(0.3)
            else:
                raise RuntimeError(f"{label} failed to reach guest frames (exit {proc.poll()})")
        finally:
            close_game(proc)
        if proc.returncode:
            raise RuntimeError(f"{label} exited with {proc.returncode}")
        print(f"ok: {label}", flush=True)


if __name__ == "__main__":
    if len(sys.argv) == 1 or sys.platform != "win32":
        print("skip: on Windows supply paths to afrorecomp.exe and gamedata")
    else:
        exe, disc = (Path(arg).resolve(strict=True) for arg in sys.argv[1:])
        if not (disc / "default.xex").is_file():
            raise SystemExit("gamedata must contain default.xex")
        d3d = ("graphics API Direct3D 12", "DXGI adapter")
        vk = ("graphics API Vulkan", "Vulkan device: ", "VulkanPresenter: Created")
        run(exe, disc, "default", "", d3d)
        run(exe, disc, "saved Vulkan", "gpu = vulkan\nvsync = 2", (*vk, "Host VSync enabled (FIFO)"))
        run(exe, disc, "explicit override", "gpu = vulkan", d3d, ("--gpu=d3d12",))
        run(exe, disc, "missing Vulkan driver", "", (*d3d, "Vulkan initialization failed"),
            ("--gpu=vulkan",), missing=True)
