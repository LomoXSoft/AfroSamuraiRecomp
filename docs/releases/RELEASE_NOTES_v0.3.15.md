# AfroSamuraiRecomp v0.3.15 – Host VSync

Source-only release. The downloadable programs build the game on your PC from
your own Europe or USA disc. No game executable and no game files are included.

HDD installation can take a long time. SSD/NVMe recommended.

## Download

**RecompLauncher:** install or update Afro Samurai Recomp there. It takes
`AfroSamuraiRecomp-v0.3.15-Windows-x64.zip` by itself (SHA-256
`e9d17c48a8c237e44be45a40659ae6c55642a45d532409d1fdf60d595147602b`, 958012 bytes).

**Windows, without RecompLauncher:** `AfroSamuraiRecomp-setup-v0.3.15.exe`

SHA-256 `1932c996b9613252a362823392e9cf27b51e3e8abd8203c4f79947c1dd0c8d65`

412672 bytes. Not checked on VirusTotal for this release.

The setup downloads `AfroSamuraiRecomp-setup-v0.3.15-files.bin` from this
release by itself when you press **Install** (SHA-256
`0b94d5c8b5d90be0085efdfa77a1a81df422d86664a1bb14204491c67f5f5ff1`, 1900755
bytes). You only need to download that file yourself if the PC has no internet at that moment: put it
next to the setup.

Already on 0.1.x, 0.2.x or 0.3.x: run it, choose **Update** and pick your install
folder. Your extracted game, saves, achievements and launcher settings stay.

Linux and SteamOS (Steam Deck, Steam Machine): `AfroSamuraiRecomp-Linux-v0.3.15.desktop`,
see [Linux and SteamOS](#linux-and-steamos-proton) at the bottom.

## New

### Host VSync

If you see tearing or the picture judders at 60 FPS, try **Settings →
Graphics → VSync → Host VSync**. You can also change it in the **F1** menu
while playing. In RecompLauncher, choose the frame rate first. Changing it
there resets VSync.

- At 60 Hz the game starts a frame on each refresh at 60 FPS, or every
  other refresh at 30 FPS. At 120 Hz it uses two refreshes per frame at
  60 FPS. The game still runs at 30 or 60 FPS.
- Works with 60, 120, 180 and 240 Hz displays, including 59.94 Hz. At
  other rates (144 or 165 Hz, for example) the game's own frame limiter
  stays in use.
- **On** and **Off** work as before. Your setting stays. If you choose
  **Host VSync**, the game's launcher and F1 menu keep it when you switch
  between 30 and 60 FPS.
- If the display stops giving the game a usable refresh signal, the frame
  limiter takes over. It also takes over if nearly every frame is late
  for 10 seconds. To try again, switch VSync off and back to Host VSync,
  or restart the game.

### When the graphics driver forces VSync

The overlays could take two out of every three refreshes, leaving the game
at 20 FPS on a 60 Hz display. When the game sees that happening, it now
draws the overlays with the game frames. This also works with Host VSync off.

## Tested

On Windows with the Europe disc and a Radeon RX 9060 XT, in **Prelude**.
Loaded a copy of a save from **Continue → Last Check Point**, played through
the cutscene and into the fight on the bridge, paused and resumed. The test
build used a simulated controller and had the sound off.

- **60 Hz, Host VSync**. In a window the fight ran at 59.5–60 FPS. Switched
  to 30 FPS in the in-game menu and back to 60. It held 30, then went back
  to 60. Turned Host VSync off and back on while playing.
- **Borderless fullscreen**. A few seconds after switching from a window,
  the frame rate dropped to 30.5 FPS. The overlays switched to drawing with
  the game frames and it went back to 60. Later samples dipped to 55–56
  during play and recovered.
- **165 Hz**. Started the game again. Host VSync was still selected and the
  game's own limiter took over. The fight ran at 56–60 FPS. Switched to
  30 FPS and back to 60 here too.

The Windows setup and its source file passed the packaging checks. The
RecompLauncher zip and the Linux source archive were checked against the
same source.

## Still not claimed

- Two reported problems at 60 FPS remain. At Lowdown East Pass an enemy
  can stay up out of reach. In the next level, cutting the elevator on the
  bridge can crash the game. Switch to **30 FPS** for those parts, then
  back to 60. See [Known issues](https://github.com/LomoXSoft/AfroSamuraiRecomp/blob/v0.3.15/docs/KNOWN_ISSUES.md).
- No full playthrough. Host VSync was not tried on a real 120, 180 or
  240 Hz display, on the USA disc or under Proton.
- A fresh install, an update through the setup window and an install from
  RecompLauncher's catalog were not tried for this release.
- The setup is not signed. Antivirus results can change after release,
  and some engines may flag it.
- No install time is guaranteed on HDD, SSD, or NVMe.

## Linux and SteamOS (Proton)

The Linux install builds the same **Windows** game from your own disc, and Steam
runs it through Proton. About 20 GB must be free. Tested on a Steam Machine
(v0.3.7). Not tested on a Steam Deck yet. The Linux install does not use the
setup exe, the `.bin` or the RecompLauncher zip.

**One click (Desktop Mode):**
1. Download `AfroSamuraiRecomp-Linux-v0.3.15.desktop` from this release.
2. Double-click it in the file manager. If it asks what to do with the file,
   choose to run (execute) it. If it opens as text instead, right-click it,
   *Properties → Permissions → Is executable*, then double-click it again.
3. A terminal opens. It downloads `afrorecomp-linux-src-v0.3.15.tar.gz` from this
   release, checks its SHA-256 and runs its `install.sh`. Answer the questions:
   install folder (default `~/Games/AfroSamuraiRecomp`), the path to your ISO
   (you can drag the ISO file onto the terminal window), the Microsoft license
   and the game language.
4. At the end it prints the Steam steps and writes them to
   `<install folder>/STEAM_SETUP.txt`: add `game/afrorecomp.exe` as a non-Steam
   game, set **Start in** and the launch options, and force Proton.

To update an install in `~/Games/AfroSamuraiRecomp` later, download the newer
version's `.desktop` file and double-click it: it updates in place and keeps
the game files, saves and settings.

**From a terminal**, or for an install in another folder:

```bash
tar -xzf afrorecomp-linux-src-v0.3.15.tar.gz
cd afrorecomp-v0.3.15
./install.sh --iso "/path/to/Afro Samurai (Europe).iso"
# update an existing install:
./install.sh --update --dir "/path/to/AfroSamuraiRecomp"
```

`git clone` of the tag `v0.3.15` gives the same files. Options and details:
README section
[Linux and SteamOS (Proton)](https://github.com/LomoXSoft/AfroSamuraiRecomp#linux-and-steamos-proton).
