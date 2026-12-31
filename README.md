# AfroSamuraiRecomp – Afro Samurai (Xbox 360) static recompilation

Unofficial, work-in-progress static recompilation of **Afro Samurai** (Xbox 360,
Europe and USA, title ID 4E4D07D8) to native Windows x64 using
[ReXGlue](https://github.com/rexglue/rexglue-sdk).

<a href="https://recomplauncher.com/game/afrosamurairecomp"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a>

**This repository contains no game files.** You need your own original disc
(or an ISO you dumped from it). The game executable is not released: it
contains code translated from the game, so everyone builds it from their own copy.
The Windows setup downloads its matching source package automatically.
On Windows, you can also install it from [RecompLauncher](#recomplauncher).
On Steam Deck and Linux, use [Add a build](#linux-and-steam-deck-easy-setup-experimental)
in RecompLauncher (the store page only has the Windows ZIP)
or the [standalone Linux installer](#linux-and-steamos-proton).

## Quick start

### Prerequisites
- Windows 10 or 11 (64-bit) and a graphics card with Direct3D 12 (current drivers).
- **Your own** Afro Samurai disc, **Europe** or **USA**: an ISO
  (Europe SHA-1 `29394DB1854DFC59C767D768C8D35E0A08ACB73D`) or a folder you already
  extracted that contains `default.xex`. The USA disc is new in 0.3.0 and has English
  and French text only. See [Getting your game files](#getting-your-game-files).
- About 20 GB of free disk space and an internet connection (the build tools are downloaded).
- A controller (tested: Xbox, PlayStation DualShock 4/DualSense, a Switch controller
  and a generic controller; others SDL recognises may work), or keyboard and mouse.

### Install
1. Download **[`AfroSamuraiRecomp-setup-v0.4.3.exe`](https://github.com/LomoXSoft/AfroSamuraiRecomp/releases/download/v0.4.3/AfroSamuraiRecomp-setup-v0.4.3.exe)**
   from the [latest release](https://github.com/LomoXSoft/AfroSamuraiRecomp/releases/latest).
   That file is the setup program, not the game. It builds the game on your PC from your disc.
   When you press **Install** it downloads `AfroSamuraiRecomp-setup-v0.4.3-files.bin` (the project's source
   files, about 2 MB) from the same release and checks it against the SHA-256 built into the
   setup. Without internet at that moment, download that file too and put it next to the setup.
2. Run `AfroSamuraiRecomp-setup-v0.4.3.exe`. Choose a language, then **Install**.
3. Choose a folder, then your ISO or the extracted game folder (`default.xex` must be inside it).
4. Accept the Microsoft Visual Studio Build Tools license (the box starts unchecked). Shortcuts are optional. You can keep the downloaded tools or delete them when setup finishes. Deleting them does not remove `game`, the extracted game, the logs, your ISO, or your saves.
5. The window says this takes several minutes. It does not promise a fixed duration.
HDD installation can take a long time; SSD/NVMe recommended.
6. On success the window says **Installation finished** and shows **Play**. **Play** starts `game\Play.bat` in that folder, and only when you click it. **Finish** and closing the window do not start the game. A shortcut, if you asked for one, also starts that `Play.bat`.

Nothing is installed system-wide and no admin rights are needed. To uninstall,
delete the install folder and the shortcuts. Saves are not in that folder.

### Update
Run `AfroSamuraiRecomp-setup-v0.4.3.exe` again, choose **Update**, and select the existing installation
folder (the one that contains `game\Play.bat`). Close the game first. If
`gamedata\default.xex` is already there, the ISO is not asked for again. Tools
still on disk are reused, and only missing tools are downloaded again. The
extracted game, your saves, and `game\afro_language.cfg` stay. The program files
are rebuilt and replaced only after that build succeeds, including when the
folder is already 0.1.x or 0.2.x.

### Your saves
Paste this into File Explorer:

`%USERPROFILE%\Documents\afrorecomp`

If Windows has redirected your Documents folder, the saves are in that Documents
folder instead. In the launcher (shown at start; hold **Shift** while starting
to show it again) use **Manage saved games...** to open, back up, restore or
delete them. Details: [Saves](#saves). Started from
[RecompLauncher](#recomplauncher), the game keeps its saves in `recompdata` inside
the game's folder instead.

### If something goes wrong
- If the window says **Installation did not finish**, read the details (shown by default) and `install.log` in the install folder. Run `AfroSamuraiRecomp-setup-v0.4.3.exe` again. Use **Update** when that folder already contains `game\Play.bat`, and close the game first. **Back** on the failure page returns to the summary and does not start the build by itself. This is not a promise that an interrupted download always resumes.
- [`install.bat`](https://raw.githubusercontent.com/LomoXSoft/AfroSamuraiRecomp/main/install.bat) is a separate console fallback. See [Console installer](#console-installer). Without `-Ref` it builds `main`.
- The game log is `afro.log` in the install folder.
- If an antivirus warns about the setup: it is not signed, and it starts PowerShell
  to download the build tools, which some antivirus engines guess is malware. Its
  source is `tools/afrosetup.cpp`, and each release lists the setup's SHA-256, so you
  can check your download. v0.3.6 removed two things that made the v0.3.5 setup look
  more like malware (19 engines on VirusTotal instead of 3 or 4). v0.3.8 carries
  its files as a resource instead of appended to the program (a test build of
  that change: 1 engine instead of 3).
- Open an issue at <https://github.com/LomoXSoft/AfroSamuraiRecomp/issues> with what
  happened and the log. **Never attach game files** (ISO, extracted files).
  More help: [Troubleshooting](#troubleshooting).

This is a preview. The default is the original Xbox 360 experience: 720p (1x) at 30 FPS.
**60 FPS** is a full option in **Settings**: gameplay, cutscenes and dialogue scenes all run
at 60. **[120 FPS](#120-fps-experimental)** is experimental. See [Status and limitations](#status-and-limitations).

## Improvements over the Xbox 360 version
- **Native Windows x64** program, no emulator. Borderless fullscreen, window or exclusive fullscreen.
- **Up to 4K**: internal resolution 1x (native), 2x or 3x.
- **AMD FSR 1 and CAS** upscaling (0.3.3): sharper edges when your screen is larger than
  the game's picture. Bilinear, the original look, stays the default. **FXAA**
  anti-aliasing smooths jagged edges (off by default).
- **Ultrawide screens** (0.3.5): 21:9, 32:9 or Auto; the game shows more
  of the scene at the sides instead of black bars; menus and the HUD stay 16:9
  in the middle. 16:9 stays the default. See [Launcher and options](#launcher-and-options).
- **Native multi-controller support** through SDL. Tested: Xbox, PlayStation
  (DualShock 4/DualSense, USB and Bluetooth), a Switch controller, a generic
  controller and the built-in Steam Deck controls.
- **Button prompts that follow your controller** (0.1.2): PlayStation, Switch and
  keyboard icons replace the Xbox ones for A, B, X, Y, LB, LT, RT and the D-pad,
  and change mid-game when you switch device. Xbox controllers keep the original
  icons. RB, Start, Back and the stick clicks still show the Xbox icon. Steam Deck
  prompts were checked in Desktop Mode.
- **Keyboard and mouse** (0.1.2): mouse camera, left/right click attacks, Q block,
  E kick, R focus, Esc menu, arrows for the D-pad. Mouse sensitivity, dead zone and
  smoothing are sliders in the launcher.
- **60 FPS** (0.2.0): the whole game, cutscenes included, at the right speed.
- **Launcher**: language, Play, Settings and saved games. Settings has Graphics
  (display, resolution, aspect ratio, frame rate, VSync, upscaling, anti-aliasing), Gameplay (difficulty), Controls
  (control mode, mouse, key bindings) and Experimental (effects, render path) tabs.
- **Fixes over earlier recompilation builds**: all cutscene voices, black frames,
  and the headband texture.

## Goals
- Borderless window and key rebinding: done in 0.2.1.
- Launcher options in game, while playing: done in 0.2.2 (**F1**, or hold L3 + R3).
- Loading screens: their lore cutscenes play in full again (0.2.1).
- One-hit kill cheat.
- USA disc support: done in 0.3.0.
- Steam Deck, Steam Machine and Linux through Proton: `install.sh` in 0.3.7
  (tested on a Steam Machine). Native Linux and macOS builds are not planned.

---

## Advanced

Everything below is for technical users: how it works, the installer options,
the manual build and the developer options.

### What it is
The game's PowerPC executable (`default.xex`) is translated ahead of time into
C++ by ReXGlue's code generator and compiled into a native Windows program. The
Xbox 360 kernel, GPU and audio are provided by the ReXGlue runtime (derived from
Xenia). This repository holds only the project configuration (function
boundaries, hooks), a small launcher, build scripts and a GPU plugin patch.

### Status and limitations
Preview (**0.4.3**). The default is the original 30 FPS at 720p. **60 FPS** is a
supported option (see [60 FPS](#60-fps)): gameplay, cutscenes and dialogue scenes were
played at 60 on one PC, also at 2x resolution. That is not an independent playthrough
of the whole game.
- Boots, plays videos, menus and gameplay; EN/ES/FR/IT language selection (the USA
  disc has EN/FR text only).
- **v0.4.3** keeps quick mouse movements and action taps between frames on Windows and through Proton.
- **Windows v0.4.2** adds an experimental Vulkan renderer.
  In RecompLauncher, choose **Graphics → Graphics API**. In the standalone
  launcher, hold Shift at startup and choose **Settings → Experimental →
  Graphics API**. Restart the game to change renderers. Direct3D 12 remains
  the default and is used if Vulkan cannot initialize the display. To force a
  renderer for one launch, pass `--gpu=d3d12` or `--gpu=vulkan`. Check
  `afro.log` for the selected API. Linux and Steam Deck continue to use Proton.
- The default Direct3D 12 render path is **RTV** (host render targets), with a stable
  30 FPS with **30 (default)** (launcher default). The black frames of earlier versions
  are fixed by the `afro-edram-no-wrap` GPU plugin patch.
- **ROV** is still available as an optional fallback (correct image but slow,
  can drop below 15 FPS): **Settings → Experimental** or
  `--render_target_path_d3d12=rov`.
- Voices work, including all cinematic dialogue (0.0.13 `afro-xma-fix-log` and
  0.0.14 `afro-xma-frameless-chain` runtime patches).
- Known issues (also apply at Original unless noted):
  - At 60 FPS, scenes that show two camera views at once can still drop below 60.
  - Two places break at 60 FPS only (player report, not reproduced yet): the
    fourth enemy in the Lowdown East Pass pit fight stays up, and cutting the
    elevator on the large bridge in the next level crashes the game. Switch
    **Frame rate** to 30 for those parts.
  - Tested: the headband looked correct in play of 0.1.1. Other black textures are not claimed fixed.
  - Occasional odd audio.
  - If two tutorial prompts appear at once, the first one can stay stuck on screen
    (original game behaviour; restarting the level clears it).
  - **Invulnerability** (Settings → Gameplay → Difficulty → **Game Journalist**)
    works in the tested build. It is not a guarantee for the whole game. It is off
    by default and saved like the other settings.
  - Button prompts: A, B, X, Y, LB, LT, RT and the D-pad are replaced. RB, Start,
    Back and the stick clicks have not been found yet and keep the Xbox icon.
    Checked in game with Xbox, DualSense, Switch and generic controllers; Steam
    icons not checked in game. Keyboard icons follow the keys you rebind (the
    first key of each binding).
  - Full list: [`docs/KNOWN_ISSUES.md`](docs/KNOWN_ISSUES.md).
- Supported: the Europe disc (Redump 17884, ISO SHA-1
  `29394DB1854DFC59C767D768C8D35E0A08ACB73D`) and the USA disc (new in 0.3.0).
  Other versions will not work.
- Windows x64 program: Direct3D 12 by default, experimental Vulkan on Windows.
  Linux and Steam Deck run it through Proton. There is no native Linux version.
- Expect bugs; saves and settings may change between versions.

### 120 FPS (experimental)

In the game launcher, F1 menu or RecompLauncher, choose **Graphics → Frame
rate → 120 (experimental)**. Use **VSync → Off** for the 120 FPS limiter.
The game starts at 30 FPS unless you change it.

For **Host VSync** at 120 FPS, use a 120 or 240 Hz display. At 60 or 180 Hz
Host VSync uses an even 60 FPS instead. At 144 or 165 Hz it uses the regular
120 FPS limiter. **On** uses the original guest timer and can limit you to
60 FPS. Press **F3** to check the guest frame rate.

120 FPS gives the PC about 8.3 ms per frame. If the game can't keep up,
try 1x internal resolution or select 60 FPS. For progression or timing
problems, switch to **30 (original)** and include the level, checkpoint,
display refresh rate, VSync setting and `afro.log` in your report.

The Europe build speeds up mesh collision checks at every frame rate. If
you see a collision problem, try running `afrorecomp` with
`--afro_mesh_bounds=false` and report whether it still happens. The USA
build uses the original collision routines.

The Europe build also notifies ReXGlue before writing batches of quad
vertices. If visual effects flicker or disappear, try
`--afro_quad_buffer=false` and report the checkpoint and whether that
changes what you see.

### 60 FPS
**The default stays the original 30 FPS.** To play at 60, choose **Settings → Graphics →
Frame rate → 60**, then OK and Play. You can also change the frame rate and VSync
from the F1 menu.

**VSync** has three modes. Choose your frame rate first, especially in
RecompLauncher, which resets VSync when you change the frame rate.

| Mode | What it does |
| --- | --- |
| **On** | Uses the original game timer. This is the default at 30 FPS. At 60 FPS a missed refresh can drop a frame to 30 FPS. |
| **Off** | Uses the frame limiter. This is the default at 60 and 120 FPS. You may see tearing. |
| **Host VSync** | Times frames to the display and requests presentation without tearing. Works at 30 or 60 FPS on 60, 120, 180 and 240 Hz displays, including 59.94 Hz. For 120 FPS use a 120 or 240 Hz display. |

At 120 Hz, for example, Host VSync shows each 60 FPS frame for two refreshes.
On other refresh rates such as 144 or 165 Hz the game uses the frame limiter.
The launcher and F1 menu keep Host VSync selected when switching between
30, 60 and 120 FPS. If the display stops responding correctly or nearly every
frame is late for 10 seconds, the game switches back to the limiter for the
session. To retry, switch VSync off and select Host VSync again, or restart.
The saved choice stays in `afro_language.cfg` (`vsync=2`).

How it works:
- The game's present interval is unlocked and a host 60 FPS cap is applied.
- The game's per-frame time step (1/30 s in the original, less during Focus) is
  scaled by the real frame time. Game speed does not follow the frame rate, and Focus
  slow motion and pauses still work.
- Cutscenes and dialogue scenes get the same step, so they play at normal speed at 60.
  `--afro_cutscene_30=true` drops them back to 30 if a scene ever needs it.
- GPU side (ReXGlue patch `zzzzzz-afro-gpu-fast-path`): no per-write register lookup,
  short spins before sleeping on GPU waits, and register blocks written in one batch.
  Unchanged data is no longer re-uploaded every frame (`clear_memory_page_state=false`),
  and rendered images are no longer copied back to the CPU.

If a scene runs too fast or too slow at 60, `--afro_cine_diag=true` logs which game
parts were updated and the time step each one got (in `afro.log`, every 2 seconds).
Please attach that log to the issue.

### Logs (where `afro.log` actually is)
- **Installer / `game\Play.bat`:** `<install-root>\afro.log` (same folder as `install.log`).
  `Play.bat` passes `--log_file="%~dp0..\afro.log"`.
- **Dev `tools\run_win.bat`:** repo-adjacent log: from `tools\`, `R` is `..\..`, so
  `--log_file="%R%\afro.log"` is the folder that contains `app\` and `tools\`
  (the checkout / `afro360recomp`-style root), **not** next to the `.exe`.
- Each launch **overwrites** the log; copy it right after a problem.

### Console installer
`install.bat` is a fallback for a source checkout. The program players download
is [`AfroSamuraiRecomp-setup-v0.4.3.exe`](https://github.com/LomoXSoft/AfroSamuraiRecomp/releases/download/v0.4.3/AfroSamuraiRecomp-setup-v0.4.3.exe)
from the [latest release](https://github.com/LomoXSoft/AfroSamuraiRecomp/releases/latest).
That setup builds the source in `AfroSamuraiRecomp-setup-v0.4.3-files.bin` from the same release, which it
accepts only with the SHA-256 it was built with. It does not clone public `main`.

When it asks its questions interactively, `install.bat` with no `-Ref` builds the
`main` branch. With `-NonInteractive` it refuses to build `main`, both with no
`-Ref` and with `-Ref main`: pass an explicit `-Ref` that is not `main`, or
`-LocalTree` with a source tree matching the installer version. To build the tagged 0.4.3 source from the
console installer, pass `-Ref v0.4.3`.

1. Make an ISO of your own Afro Samurai disc (Europe or USA), or use an extracted folder
   that contains `default.xex` (see [Getting your game files](#getting-your-game-files)).
2. Use `install.bat` from a checkout, or download
   [`install.bat`](https://raw.githubusercontent.com/LomoXSoft/AfroSamuraiRecomp/main/install.bat)
   (right-click, *Save link as*). A lone `install.bat` then downloads `tools/install.ps1` from `main`.
3. Double-click `install.bat`. It asks for a folder and your ISO (`-GameDataDir` takes
   an extracted folder instead). When it says `INSTALL OK`, play with the shortcut or
   `<root>\game\Play.bat`.
4. It asks the language first (English, Espanol, Francais, Italiano; your Windows
   language is preselected). The installer messages are shown in it, and a new install
   records that language in `game\afro_language.cfg`.
5. At the end it can delete the toolchain, ReXGlue SDK and source, build files, and
   downloads, and keep `<root>\game`, `<root>\gamedata`, and the logs. Your ISO and
   your saves are not part of that delete. A later **Update** in `AfroSamuraiRecomp-setup-v0.4.3.exe`
   downloads again only the tools that are missing and keeps the extracted game.

What the installer does (`tools/install.ps1`, run with the PowerShell execution
policy bypassed for that process only):
- Checks free disk space (about 20 GB; 6 GB for an update that kept the build tools) and lists your GPU (Direct3D 12 needed).
- Verifies the ISO SHA-1 (Europe: `29394DB1854DFC59C767D768C8D35E0A08ACB73D`) and warns if it does not match,
  then checks that the extracted `default.xex` is from the Europe or USA disc.
- Downloads a **portable** toolchain into `<root>\tools`, only from official
  sources, each pinned and SHA-256-verified: MinGit, CMake, Ninja, LLVM/Clang
  20.1.8, Python 3.12 (embeddable) + pycryptodome, and the MSVC compiler + Windows SDK
  (fetched from Microsoft's Visual Studio servers with
  [portable-msvc.py](https://gist.github.com/mmozeiko/7f3162ec2988e81e56d5c4e22cde9977);
  you are asked to accept the Microsoft Visual Studio license).
- Downloads the ReXGlue SDK nightly, clones the ReXGlue source at `bd833a2` and this repository,
  extracts your disc into `<root>\gamedata`, runs both build scripts and checks the output.
- Optionally creates desktop and Start menu shortcuts.

No admin rights needed; nothing is installed system-wide (no PATH, registry or
Visual Studio installer changes) and nothing is uploaded. Downloads are about
1 GB of archives (LLVM alone is 900 MB), about 1 GB of MSVC/Windows SDK packages
and about 2 GB of ReXGlue source; the whole folder ends up around 12-13 GB
(`<root>\downloads` can be deleted afterwards). A run takes several minutes; there is
no fixed duration. The console shows its own progress lines. A normal console re-run
skips steps already stamped in `<root>\.install`. **Update** in `AfroSamuraiRecomp-setup-v0.4.3.exe` clears
the compile stamps and rebuilds the program. Neither path promises that an interrupted
download always resumes. The log is `<root>\install.log`. To uninstall, delete the
install folder and the shortcuts. Saves stay in `Documents\afrorecomp`
(see [Saves](#saves)).

Command-line options (`install.bat -Option value`): `-InstallDir <dir>` (full install folder, skips the folder picker), `-Iso <file>`,
`-AcceptMsvcLicense`, `-Shortcut yes|no`, `-CleanupAfterInstall` / `-KeepBuildFiles`, `-Language en|es|fr|it`, `-Ref <branch|tag>`. Advanced:
`-GameDataDir <dir>` uses an already extracted disc folder (containing `default.xex`)
instead of an ISO.

### Linux and SteamOS (Proton)
For RecompLauncher, see [Linux Easy Setup](#linux-and-steam-deck-easy-setup-experimental).

**Standalone installer. Tested on a Steam Machine under Proton**: the game runs in
60 FPS mode at 1440p, with some drops to 40–50 FPS in places. Not tested on a
Steam Deck yet. `install.sh` builds the same
**Windows** game on Linux from your own disc, for Steam Deck, Steam Machine and
other Linux PCs, and Steam runs it through Proton. It is not a native Linux
port: the Direct3D 12 renderer runs on vkd3d-proton, as in any Windows game.

It needs no root and installs no packages: bash, python3 3.9 or newer, git,
curl, tar and xz are enough, which SteamOS has. Every tool is downloaded from
its official source, pinned and SHA-256 checked, into the install folder:
LLVM/Clang 20.1.8 (llvm-mingw), CMake, Ninja, xwin with the Microsoft C++
runtime and Windows SDK (Microsoft license, asked first), the ReXGlue SDK
nightly and the ReXGlue source. About 20 GB must be free.

**One click:** from the [latest release](https://github.com/LomoXSoft/AfroSamuraiRecomp/releases/latest),
download [`AfroSamuraiRecomp-Linux-v0.4.3.desktop`](https://github.com/LomoXSoft/AfroSamuraiRecomp/releases/download/v0.4.3/AfroSamuraiRecomp-Linux-v0.4.3.desktop) in Desktop Mode and
double-click it (if it opens as text: *Properties → Permissions → Is
executable*). It opens a terminal, downloads that release's
`afrorecomp-linux-src-v0.4.3.tar.gz`, checks its SHA-256 and runs its
`install.sh`, with `--update` when `~/Games/AfroSamuraiRecomp` is already
installed. It was tested in WSL, not yet by double-clicking it on SteamOS.

Or in Desktop Mode, open a terminal (Konsole on SteamOS):

```bash
git clone https://github.com/LomoXSoft/AfroSamuraiRecomp.git
cd AfroSamuraiRecomp
./install.sh --iso "/path/to/Afro Samurai (Europe).iso"
```

It asks for the install folder (default `~/Games/AfroSamuraiRecomp`), the
Microsoft license and the game language. At the end it prints the Steam steps
and writes them to `<install folder>/STEAM_SETUP.txt`:

1. Steam: *Games → Add a Non-Steam Game to My Library → Browse*, choose
   `<install folder>/game/afrorecomp.exe` (set the file type to *All Files*).
2. *Properties → Shortcut*: **Start in** `"<install folder>/game"`, **Launch
   options** `--game_data_root="../gamedata" --gpu_plugin=xenos --log_file="../afro.log"`.
3. *Properties → Compatibility*: force Proton (the newest stable version).

The launcher window has no controller support, so a Linux install skips it.
The options are in the game: **F1**, or hold both stick clicks. The saves are
in the shortcut's Proton prefix, under
`steamapps/compatdata/<id>/pfx/drive_c/users/steamuser/Documents/afrorecomp`.

Options: `--dir <folder>`, `--iso <file>` or `--gamedata <folder>` (an
extracted disc), `--accept-msvc-license`, `--language en|es|fr|it`,
`--jobs <n>` (fewer parallel compiles if memory is tight), `--cleanup` /
`--keep-build-files`, `--yes` (no questions). On the test PC (8 threads) a clean
build takes about 6 minutes plus downloads. Steam Deck build time is unknown.

**Update:** get the new source (`git pull`), then run
`./install.sh --update --dir <install folder>`. It keeps the extracted game,
`app/region`, the saves and the settings, compiles only what changed, and
replaces the program files only after the build succeeded. Keep the build
files for fast updates.

How it builds: the Linux `rexglue` from the same nightly generates the code
(the same functions as on Windows), and clang cross-compiles it for Windows
with `tools/linux/win-cross.cmake`. Details and measurements are in
[docs/LINUX_FEASIBILITY.md](docs/LINUX_FEASIBILITY.md).

### Requirements
- Windows 10/11 x64, a GPU with Direct3D 12 and current drivers. Or Linux or
  SteamOS with Steam and Proton: see [Linux and SteamOS (Proton)](#linux-and-steamos-proton).
- Original Afro Samurai disc (Europe or USA) and a way to make an ISO of it.
- About 20 GB free disk space (the finished install uses about 12-13 GB).
- A controller (see [Controls](#controls)).
- Reported working by players (RecompLauncher reports, November 2026): v0.3.0 on a
  Ryzen 7 4800H laptop with a GTX 1650 and 15 GB, and v0.3.1 on a Core i7-10700F with
  a Radeon RX 9060 XT and 32 GB, both on Windows 11. The upscaling and FXAA options
  (new in v0.3.3) have not been reported on NVIDIA yet.
- For a manual build only (the installer downloads all of this):
  - MSVC + Windows SDK: Visual Studio 2022 Build Tools ("Desktop development with C++"),
    run from an "x64 Native Tools Command Prompt", or a portable MSVC in
    `<root>\tools\msvc` with `setup_x64.bat` (as produced by portable-msvc.py).
  - LLVM/Clang 20 (`clang++`), CMake >= 3.25, Ninja, Git.
  - Python 3.8 or newer with pycryptodome: `python -m pip install pycryptodome`.
  - Each of these can be on PATH or portable under `<root>\tools`
    (`git\cmd`, `llvm\bin`, `cmake\bin`, `ninja`, `python`, `msvc`); portable copies win.
- ReXGlue SDK nightly **0.10.0.24-dev.gbd833a2** (prebuilt) and the ReXGlue
  source at the same commit.

### Getting your game files
The Europe disc (Redump 17884, ISO SHA-1
`29394DB1854DFC59C767D768C8D35E0A08ACB73D`) and the USA disc are supported. The USA disc
is new in 0.3.0 and not played through: the build recognises its `default.xex`
(SHA-1 `873fff7191be2b687eb55f8564f9b9f5c5842b40`) and uses the USA addresses in
`app/regions/usa.toml`. No USA ISO SHA-1 is recorded yet, so a USA ISO shows the
"not verified" note; its game files are checked after extraction. Make the ISO from your own disc,
for example with a DVD drive that can read Xbox 360 discs and a disc dumping
tool, or from a backup of your own disc that you made with your console.
Check the SHA-1 with `certutil -hashfile "Afro Samurai.iso" SHA1`.
This project does not help with obtaining the game in any other way.
Never share the ISO, the extracted files or anything generated from them.

### Manual build
Folder layout (`<root>` = e.g. `C:\afro`; avoid spaces and non-ASCII characters in it):

    <root>\afrorecomp      this repository (any folder name works)
    <root>\sdk\win-amd64   ReXGlue SDK nightly (bin\rexglue.exe inside)
    <root>\rexglue-sdk     ReXGlue source at bd833a2
    <root>\gamedata        your extracted disc (default.xex inside)
    <root>\tools           optional portable toolchain

1. Open a command prompt (the "x64 Native Tools" one if you use Visual Studio Build Tools) and create the root:

       mkdir C:\afro
       cd /d C:\afro

2. Clone this repository:

       git clone https://github.com/LomoXSoft/AfroSamuraiRecomp.git afrorecomp

3. Download `rexglue-sdk-0.10.0.24-dev.gbd833a2-win-amd64.zip` from
   <https://github.com/LomoXSoft/AfroSamuraiRecomp/releases/tag/rexglue-sdk-bd833a2>
   and extract it so that `C:\afro\sdk\win-amd64\bin\rexglue.exe` exists.
   ReXGlue keeps only its last ten nightly builds, so its own page for this
   one (`nightly-20261002-bd833a2a`) is gone; that release holds the same file
   (SHA-256 `1e19d7ec9be0d9d7e1a0088a34a33b068d4dea520181e81318528ef3b37627e7`).
4. Clone the ReXGlue source at the same commit (a few GB with submodules):

       git clone https://github.com/rexglue/rexglue-sdk.git rexglue-sdk
       cd rexglue-sdk
       git checkout bd833a2
       git submodule update --init --recursive
       cd ..

5. Extract your disc into `C:\afro\gamedata` (takes a few minutes):

       python afrorecomp\tools\xiso_extract.py "D:\path\to\Afro Samurai.iso" C:\afro\gamedata /

   `C:\afro\gamedata\default.xex` must exist afterwards.
6. Build the game and then the patched GPU plugin and runtime:

       cd afrorecomp
       tools\build_win.bat
       tools\build_gpu_plugin.bat

   Both end with `BUILD OK` and `GPU PLUGIN + RUNTIME OK`.

`build_win.bat` copies your `default.xex`, picks Europe or USA from it
(`tools/region_config.py` writes `app/region/`), extracts (privately, gitignored) the
PE image, jump-table overrides and icon from it, runs the ReXGlue code
generator (a few minutes, ~130 MB of generated C++, log in `<root>\codegen_win.log`)
and compiles. The output is
`app\out\build\win-amd64-release\afrorecomp.exe`. `build_gpu_plugin.bat` applies
`patches\rexglue\*.patch` to `<root>\rexglue-sdk` and builds the patched
`rexgpu-xenos.dll` and `rexruntime.dll` next to the exe (see `patches/rexglue/README.md`);
it is required for a correct image and voices.

To update: `git pull` in `afrorecomp`, then run both scripts again. To rebuild
from scratch, also delete `app\generated\default` and `app\afro_switch_tables.toml`.

### Playing

    tools\run_win.bat

Run it from the `afrorecomp` folder (or use the installer's shortcut). It starts
the game with `<root>\gamedata` and writes the log to `<root>\afro.log`.
Hold **Shift** while starting to show the launcher again.

#### Controls
Controllers go through SDL. Tested: Xbox, DualShock 4/DualSense (USB and Bluetooth),
a Switch controller, a generic controller and Steam Deck. The button prompts follow the device
you use last: Xbox icons for Xbox pads, and PlayStation, Switch, Steam or keyboard
icons for the others (`--afro_button_glyphs=auto|xbox|playstation|nintendo|steam|keyboard`
forces one). Only A, B, X, Y, LB, LT, RT and the D-pad prompt are replaced; RB,
Start, Back and the stick-click prompts keep the Xbox icon until their textures are
identified.

The launcher's **Control** row picks **Auto** (default: keyboard and mouse are on,
and a controller takes over when it connects or is used), **Controller**, or
**Keyboard**. Keyboard and mouse:

| Action | Key | Pad button |
|---|---|---|
| Move | W A S D | left stick |
| Camera | mouse (or Shift + arrows) | right stick |
| Light attack | left click | X |
| Heavy attack | right click | Y |
| Jump | Space | A |
| Kick / menu back | E | B |
| Guard | Q | RT |
| Focus (hold) | R | LT |
| Overfocus (full Focus meter) / RB | 1 / 3 | LB / RB |
| D-pad (down: Ninja Ninja compass) | arrow keys | D-pad |
| Pause | Enter (or X) | Start |
| Skill menu | Esc | Back |
| Dash / center camera | F / K | L3 / R3 |

The action names are the ones in the original manual.

Every key can be changed in **Settings → Controls → Key bindings...**: click an
action, then press the new key or mouse button (hold Shift, Ctrl or Alt for a
combination). A key already in use moves to the action you changed, and the keyboard
button icons follow. The bindings are the runtime's `keybind_*` settings, saved as
`bind_*` lines in `afro_language.cfg`; a `--keybind_*` on the command line still wins.

The **Controller** list at the top of that window also remaps the pad buttons, one
layout per family: **Xbox, generic pads and Steam Deck**, **PlayStation (DualSense,
DualShock)** and **Nintendo Switch**. Pick the button for each action; a button in use
swaps with the action you changed, and the button icons in game follow. Buttons are
named as printed on that pad (on Switch the bottom button is B, which is the Xbox A
position). Saved as `padmap_xbox`, `padmap_playstation` and `padmap_nintendo` in
`afro_language.cfg` (the runtime's `afro_padmap_*` settings). This works with the
default SDL input; the `--input_backend=xinput` option is not remapped.
Mouse sensitivity, dead zone and smoothing are sliders on the same tab.

#### Saves
Saves are stored in `%USERPROFILE%\Documents\afrorecomp` (the save
itself is under `<profile id>\4E4D07D8\00000001\AFRO_0.SAV`; the shader cache is in
`Documents\afrorecomp\cache`). To back them up, copy the whole
`Documents\afrorecomp` folder while the game is closed; to restore, copy it back.
Deleting or rebuilding the install folder does not touch your saves.

Started from [RecompLauncher](#recomplauncher) (from 0.3.14), everything the
game makes is in the launcher's data folder, `recompdata` inside the game's
folder, instead: the saves (`recompdata\B13EBABEBABEBABE`), achievements, the
shader cache (`recompdata\cache`) and the settings file `afro_language.cfg`.
**Manage saved games...** then works on that folder, and its backups go to
`recompdata-backups` next to it.

The launcher (shown at start, or hold Shift) has a **Manage saved games...** button.
It opens a window with:
- **Open saves folder**: opens `Documents\afrorecomp` (or `recompdata` under RecompLauncher) in Explorer (created if missing).
- **Back up saves**: copies the saves (not the shader `cache`) to a new
  `Documents\afrorecomp-backups\saves-YYYYMMDD-HHMMSS\` folder. Never overwrites anything.
- **Restore selected backup**: pick a backup from the list (newest first) and confirm.
  The current saves are first backed up automatically (`saves-...-before-restore`), then
  replaced by the chosen backup. The shader cache is kept.
- **Open backups folder**: opens `Documents\afrorecomp-backups` in Explorer (created if missing).
- **Delete save data...**: after a strong confirmation (default No), the current saves are
  backed up automatically (`saves-...-before-delete`) and then deleted. The shader cache
  and all backups are kept.

Restore and delete are refused while the game is running. Backups are plain folders:
you can also restore one by hand (close the game, copy the contents of a `saves-...`
folder back into `Documents\afrorecomp\`).

### Options while playing
Press **F1**, or hold both stick clicks (L3 + R3) for half a second, to open the
options over the paused game (a note at the bottom left says so for a few
seconds after the game starts). It has the launcher's main settings: display, frame
rate, VSync, internal resolution, aspect ratio, upscaling with FSR and CAS sharpness,
anti-aliasing, difficulty, loading screens, language, control mode, camera X and Y
invert, the three mouse sliders and the Experimental effects. Each change is saved
to `afro_language.cfg` at once; most also apply at once, and the ones marked
**(after restart)** (internal resolution, aspect ratio, language, control mode) apply the next
time the game starts. Move with the D-pad or the arrow keys, change with left and
right, and close with B, Start, Back, Esc or F1 again (the game ignores that press).
Key bindings stay in the launcher.

### Achievements
The game's 48 achievements work as on the Xbox 360: the game unlocks them and
they are saved in `Documents\afrorecomp\achievements` (on this PC only, not on
Xbox Live; the RecompLauncher manifest lists that folder with the saves). To see them,
open the in-game options (F1, or hold L3 + R3) and press **LB** or **RB** (L1 / R1;
keys 1 and 3 in the default key bindings) to switch to the **Achievements** tab.
It shows each one with the game's icon, name, description and gamerscore,
unlocked ones in full colour, with the total at the top. Move with up and down
(left and right jump five); LB / RB, B or Esc go back to the options.
**F7** also opens the runtime's own achievement list, keyboard only.

### Launcher and options
The launcher (shown on first run, after each update, or with Shift) has the
language (English, Español, Français, Italiano) and three buttons: **Play**,
**Settings...** and **Manage saved games...**. Settings has four tabs:
- **Graphics**: display (**Borderless fullscreen**, the default: a window over the
  whole screen, no display mode change, instant Alt+Tab; **Window**; or **Exclusive
  fullscreen**, which takes the display), internal resolution (1x native by default /
  2x / 3x), frame rate (**30 (original, default)**, **60** or **120 (experimental)**) and VSync.
  **Aspect ratio** is for ultrawide screens: **16:9 (original, default)**, **21:9
  (ultrawide)**, **32:9 (super ultrawide)** or **Auto**, which takes the shape of
  the screen the game opens on (16:9, 16:10 and 4:3 screens keep 16:9; up to
  32:9). Wider than 16:9, the game shows more of the scene at the sides, not a
  stretched picture: the cameras are widened and the game's picture is rendered
  wider than tall (21:9 at 1x internal resolution renders 2560x720 and 32:9 at 2x
  renders 5120x1440). Menus, the HUD and the loading screens' text stay 16:9 in
  the middle; cutscenes and loading screens are wide too. The start-up logos and
  the full-screen movies were made for 16:9 and show at 16:9 with black bars at
  the sides. It applies when the game starts.
  See [Known issues](docs/KNOWN_ISSUES.md#graphics).
  **Upscaling** sets how the game's picture is stretched to your screen:
  **Bilinear (original, default)**, the look of earlier versions; **AMD FSR 1**,
  which keeps edges sharp when the screen or window is larger than the game's
  picture (1280x720 at 1x internal resolution, 2560x1440 at 2x) and only sharpens
  it at the same size; or **AMD CAS**, a sharpening filter. **FSR sharpness**
  (0 to 100 %, default 90 %) applies to FSR 1 when it upscales; **CAS sharpness**
  (0 to 100 %, default 0 %, CAS's lightest) applies to CAS, and to FSR 1 at the same
  size. FSR 1 and CAS are AMD's open shaders and are not limited to AMD GPUs (so far
  checked on an AMD GPU only). **Anti-aliasing**: **Off (default)**, **FXAA** or
  **FXAA (extreme quality)** smooths jagged edges of the game's picture before it is
  upscaled. A change made in the in-game options applies at once; FXAA shows from
  the next frame, so once the options are closed.
- **Gameplay**: **Difficulty**: **Normal** (default, the game as it is) or **Game
  Journalist**, which makes the player invulnerable. Saved like the other settings.
  **Loading screens**: **Full lore** (default) lets the story shown while a level
  loads play one full pass, as on Xbox 360 where loading took that long (on PC it
  loads in about a second and the story was cut). Once the level is loaded the
  "Loading" text becomes **Press any button to continue**, and any button skips it. **Fast** goes straight on.
- **Controls**: Auto (keyboard and mouse, a controller takes over when used),
  Controller or Keyboard; mouse sensitivity, dead zone and smoothing; **Camera
  X axis** and **Camera Y axis** (Default or Invert); and **Key bindings...**.
  The camera setting is the game's own Options -> Camera setting, kept in step
  both ways: the game's save stores it, and a change made in the game's menu
  shows here. Until you change it here, it follows your save. The USA disc's
  own menu has the Y axis only; X invert works there from these settings.
- **Experimental** (not fully tested): sepia filter, blood effect, depth of field,
  bloom, focus effect, and the Direct3D 12 render path (**RTV** or **ROV**).
  Windows builds from 0.4.2 also offer a **Graphics API** selector here.
  Switching to Vulkan disables the Direct3D render path control and preserves
  your selection for the next time you use Direct3D.

At the bottom, **Skip this window at launch** starts the game straight away next
time (hold Shift to show the launcher again). Settings are saved in
`afro_language.cfg` next to the exe (`game\afro_language.cfg` after setup) each time
you press Play. Saves are not in that file; they are in `Documents\afrorecomp`.
Under RecompLauncher both are in its `recompdata` folder.

Developer options: start with `--advanced` (e.g. `tools\run_win.bat --advanced`)
to show the "Advanced options..." button on the Experimental tab (resolve readback,
GPU diagnostics). Any ReXGlue cvar can also be passed on the
command line, e.g. `--render_target_path_d3d12=rov`.

### RecompLauncher

#### Windows Easy Setup

The [release manifest](recomplauncher.json) is also at the top of the Windows x64 ZIP.
To update it after editing [standalone settings](tools/recomplauncher.json) or the
launcher setup step, run `python tools/make_launcher_zip.py --sync-manifest`
and commit the generated file.

The game can be played from [RecompLauncher](https://recomplauncher.com). From
v0.3.13 each release has `AfroSamuraiRecomp-v<version>-Windows-x64.zip` for it:
the launcher unpacks that zip into the game's folder and builds the game there
from your disc, with no setup program and no folder picker.
1. On the game's setup screen, pick your Europe or USA disc image (`.iso`) or the
   folder extracted from it. The launcher checks that it is Afro Samurai
   (Xbox 360 title ID `4E4D07D8`).
2. Tick the Microsoft C++ compiler and Windows SDK license. The build downloads
   them from Microsoft into the game's folder, as the setup does. Nothing is
   installed in Windows.
3. The build runs with a progress bar: 20 to 60 minutes the first time, about
   20 GB free needed. The game's folder must have a path with plain English
   letters only (no accents): the build tools cannot handle others.

The extracted game stays in the game's folder (`gamedata`), so the disc is not
asked for again. After each update of the game the launcher builds it again.
The build tools stay too (about 8 GB), so that only compiles what changed;
tick **Delete the build tools after building** to free that space, and every
update then downloads them again and builds everything. The setup step is the
zip's `prepare.bat`, which runs `tools\install.ps1 -Prepare`. It also works by
hand: `prepare.bat --game="D:\Afro Samurai (Europe).iso" --accept-msvc-license`.

Started from the launcher, the game keeps its saves, achievements, shader
cache and settings in `recompdata` inside the game's folder (the launcher's data
folder), so the launcher backs them up and they move and uninstall with the
game. Games started from the launcher before 0.3.14 kept their saves in
`Documents\afrorecomp`. To keep playing them, close the game and copy the
folders `Documents\afrorecomp\B13EBABEBABEBABE` and
`Documents\afrorecomp\achievements` into `<game folder>\recompdata`. The
launcher's settings start from the defaults once; set them again on the
game's page.

#### Linux and Steam Deck Easy Setup (experimental)

Don't install the game from its RecompLauncher store page on Linux or Steam
Deck. The store only offers the Windows ZIP, and its setup stops there before
building. Use **Add a build** with `AfroSamuraiRecomp-v0.4.3-Linux-Proton.tar.gz`
instead, as described below.

This is the Windows game running through Proton, not a native Linux version.
Setup runs on Linux and starts the finished game through Proton. Allow 20 GiB
of free space on a Linux filesystem. The USA disc was tested on Ubuntu under
WSL2 with GE-Proton and on a Steam Deck in Desktop Mode with Proton 11.
On the Deck, setup of v0.4.1 from an extracted disc took about 18 minutes
including tool downloads.

1. In Desktop Mode install Proton through Steam or GE-Proton through
   RecompLauncher. The Linux launch script also supports `umu-run`.
2. Download the
   [Linux Easy Setup archive](https://github.com/LomoXSoft/AfroSamuraiRecomp/releases/download/v0.4.3/AfroSamuraiRecomp-v0.4.3-Linux-Proton.tar.gz)
   and extract it to its own empty folder. In RecompLauncher enable
   **Settings → Developers → Developer tools**, then use **Add a build**.
   Choose the folder containing `prepare.sh`, `play.sh` and `recomplauncher.json`.
3. Press Play. In Easy Setup select your European or USA Xbox 360 ISO or the
   extracted disc folder containing `default.xex`, `common` and `xbox2`. Selecting the
   RecompLauncher installation folder here will fail the disc check.
4. Review the Microsoft license and tick the box if you accept. Start setup,
   then press Play. Keep build files for incremental updates. Deleting them
   keeps the extracted disc and saves. A later update downloads the tools again.

On Steam Deck, the Linux launcher defaults to **Controller** on first play.
If B kicks and opens the skills menu or the prompts keep changing, choose
**Game Settings → Controls → Controller** and restart the game. Choose
**Keyboard** when you want to play with a keyboard and mouse.

Setup writes its build log to `.afro-build/install.log`. Play uses a private
Proton prefix in `.proton`. Saves and settings use the launcher's data folder.
See [Linux packaging and tests](tools/linux/README.md) for developer instructions.

#### Adding a Windows setup installation

An installation made with the Windows setup works too: in RecompLauncher, Settings → Developers →
Developer tools, then **Add a build** and pick the installation folder (the one
holding `game` and `gamedata`, so the launcher also finds `afro.log`). The setup puts a
`recomplauncher.json` in the installation folder and next to `afrorecomp.exe`. RecompLauncher starts the game and shows its settings
(language, display, internal resolution, aspect ratio, frame rate, VSync, upscaling, anti-aliasing,
difficulty, loading screens, controls, camera invert), which it writes to `recompdata\afro_language.cfg`; it also backs up the
saves, which the game then keeps in `recompdata` as well. `Play.bat` and the
shortcuts keep using `Documents\afrorecomp` and `game\afro_language.cfg`. FSR and CAS sharpness and the mouse sensitivity, dead zone and smoothing are sliders there, and a button
clears the shader cache. Started from RecompLauncher, the game's own launcher window
stays closed (hold Shift at start to open it); in its Big Picture mode the game
always starts fullscreen. An installation made with the setup is updated with
the setup.

### Troubleshooting
- **`xex_to_pe.py needs pycryptodome`**: run `python -m pip install pycryptodome`
  with the same `python` the build uses (`where python`). The installer's portable Python already has it.
- **`clang++ not found` / `cmake not found` / `ninja not found`**: the tool is neither
  on PATH nor under `<root>\tools`. Install it, use the installer, or check the folder names in the layout above.
- **`PATCH FAILED: <name>.patch`** in `build_gpu_plugin.bat`: the patches are applied
  to `<root>\rexglue-sdk` in name order and stamped in `rexglue-sdk\.git\afro-patches`,
  so re-running is safe. A failure usually means the ReXGlue source is not at `bd833a2`
  or was modified. Reset it with `git -C <root>\rexglue-sdk checkout -f bd833a2`,
  `git -C <root>\rexglue-sdk clean -fd src include` and delete `.git\afro-patches`, then run the script again.
- **`CODEGEN FAILED`**: see `<root>\codegen_win.log`. Usually `gamedata\default.xex`
  is not from the Europe or USA disc or the extraction was incomplete.
- **Black screen, black frames or broken image**: if `afro.log` says `gpu_plugin not set`,
  the game was started without `--gpu_plugin=xenos` (up to v0.3.3 the game needs it);
  start it with `Play.bat`, the setup's shortcut or RecompLauncher. Otherwise make sure `build_gpu_plugin.bat`
  ran after the last `build_win.bat` and printed `GPU PLUGIN + RUNTIME OK`, and update the GPU driver.
  As a fallback, try the ROV path: `tools\run_win.bat --render_target_path_d3d12=rov` (slower).
- **Black screen or low FPS on a laptop with two graphics cards**: look for `DXGI adapter` in
  `afro.log`. Up to v0.4.2 the game could run on the integrated card. In Windows, open
  **Settings > System > Display > Graphics**, add `game\afrorecomp.exe` and choose **High performance**.
- **No voices in cutscenes or no sound**: the patched `rexruntime.dll` is missing
  (run `build_gpu_plugin.bat` again). Check that Windows' default audio output is the device you expect.
- **Game does not start / crashes**: look at the end of `<root>\afro.log`.

#### Getting a log
See [Logs](#logs-where-afrolog-actually-is). Copy the file right after the problem
(each launch overwrites it). Useful extra flags for `tools\run_win.bat` or `Play.bat`:
- `--afro_xma_log=true` – audio (XMA) decoding details, for sound or voice problems.
- `--afro_perf_log=true` – per-second performance counters, for FPS drops.
- `--afro_fps_log=false` – disable the bounded ~2s FPS/dt lines if the log grows too large.

#### Reporting an issue
Prefer the **60 FPS / bug report** issue template when relevant. Include:
reproduction steps, frame rate (30, 60 or 120), internal resolution,
CPU/GPU (+ driver), Windows version, cutscene or location, and `afro.log` as an
**attachment** after a quick privacy review. Also useful: version or commit
(`git log -1 --oneline` in the source checkout the installer used, when present)
and `install.log` / build output for install problems.
**Never attach game files**: no ISO, `default.xex`, `default.pe`, `gamedata` contents,
`app\assets`, `app\generated`, saves, or anything else extracted from the disc
unless a maintainer specifically asks.

### Repository layout
- `app/` – ReXGlue project: manifest, `afro_functions.toml` (extra function
  boundaries), `afro_hooks.toml` (mid-asm hooks), launcher and hooks in `src/`.
  These use Europe addresses; `regions/usa.toml` maps each one to the USA disc.
- `install.bat`, `tools/install.ps1` – console installer. `tools/afrosetup.cpp` builds the graphical setup. The release file is `AfroSamuraiRecomp-setup-v0.4.3.exe`, not committed.
- `tools/build_release_setup.ps1` – builds that release file from one commit (a `git archive` export, clang 20.1.8). `.github/workflows/setup.yml` runs it on GitHub Actions when started by hand. It uploads the setup as a workflow artifact with a build provenance attestation, and attaches it to a release only while that release is a draft.
- `tools/` – build/run scripts and helpers (`xiso_extract.py`, `xex_to_pe.py`,
  `gen_switch_tables.py`, `extract_icon.py`); `tools/analysis/` has the
  reverse-engineering helpers used while mapping the game, `tools/artwork/` the
  setup art and button icons.
- `checks/` – tests for the setup, launcher and patches: run each `.py` with
  Python and each `.ps1` with PowerShell. Most C++ checks are standalone.
  After building the Europe game, run
  `cmake --build <build-dir> --target test_mesh_bounds` and launch
  `test_mesh_bounds` from that directory. It uses the generated headers
  and SDK runtime with synthetic meshes. To test both Windows renderers on a
  PC with Vulkan support, run
  `python checks/test_windows_renderer.py <path-to-afrorecomp.exe> <gamedata-folder>`.
  It launches windowed sessions with temporary saves and checks driver fallback.
- `patches/rexglue/` – ReXGlue GPU plugin and runtime patches (BSD-3, see its README).

### Plans
See [Goals](#goals). Also: performance work and audio polish.

### License and legal notice
The code in this repository is licensed under the **GNU GPL v3.0** (see
`LICENSE`), except `patches/rexglue/`, which modifies ReXGlue/Xenia code and is
under their BSD 3-Clause license.

This is a fan project, not affiliated with or endorsed by Namco Bandai, GONZO,
Microsoft or any rights holder. "Afro Samurai" and related names are trademarks
of their respective owners. No game code, assets or data are distributed here;
you must own the original game.
