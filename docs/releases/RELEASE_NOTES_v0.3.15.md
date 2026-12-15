# AfroSamuraiRecomp v0.3.15 – Host VSync

If you see tearing or uneven motion, try **Graphics → VSync → Host VSync**
in the launcher or the F1 menu. In RecompLauncher, choose the frame rate
first and then select Host VSync.

Host VSync follows the display at 60, 120, 180 or 240 Hz, including
fractional rates such as 59.94 Hz. The game still runs at your chosen
30 or 60 FPS. Other refresh rates use the normal frame limiter.
Existing On and Off settings work as before.

If display waits fail or return too early, the frame limiter takes over.
The game also falls back if at least 90% of frames arrive late over a
10-second window of at least 100 frames. Restart or reselect Host VSync
to try again. When a driver forces VSync, overlays now share refreshes
with game frames to avoid slowing gameplay.

## Install or update

You need your own European or US disc or disc image. The release includes
source and setup tools. Your PC builds the game locally.

- **Windows** — Run `AfroSamuraiRecomp-setup-v0.3.15.exe`. Select **Update**
  and choose the existing install folder to keep your extracted data and
  settings. Setup downloads `AfroSamuraiRecomp-setup-v0.3.15-files.bin`.
  For offline source access, put that file next to the setup program.
- **RecompLauncher** — Install or update from the game's page. It uses
  `AfroSamuraiRecomp-v0.3.15-Windows-x64.zip`.
- **Linux and SteamOS** — Run `AfroSamuraiRecomp-Linux-v0.3.15.desktop`
  in Desktop Mode. It downloads and verifies
  `afrorecomp-linux-src-v0.3.15.tar.gz`. See the
  [Proton instructions](https://github.com/LomoXSoft/AfroSamuraiRecomp#linux-and-steamos-proton).

## Known issues

Two reported 60 FPS progression problems remain at Lowdown East Pass and
the bridge elevator in the following level. Switch to 30 FPS for those
sections. See the [known issues](../KNOWN_ISSUES.md) for details.
