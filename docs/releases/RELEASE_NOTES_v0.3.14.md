# AfroSamuraiRecomp v0.3.14 – RecompLauncher keeps saves in the game's folder

Source-only release. The downloadable programs build the game on your PC from
your own Europe or USA disc. No game executable and no game files are included.

HDD installation can take a long time; SSD/NVMe recommended.

## Download

**RecompLauncher:** install or update Afro Samurai Recomp there. It takes
`AfroSamuraiRecomp-v0.3.14-Windows-x64.zip` by itself (SHA-256
`fc8433d0025c5c3fd42bb1a1bbaa5c4aab81d1281fd99453546eb420fb5ec39e`, 938952 bytes).

**Windows, without RecompLauncher:** `AfroSamuraiRecomp-setup-v0.3.14.exe`
(renamed: it was `afrosetup-v<version>.exe` until 0.3.13)

SHA-256 `2f2d7b1febd2f348a840a9c24753b79fb56a47070c05f4391a48d58b613163c6`

452608 bytes. Not checked on VirusTotal for this release.

The setup downloads `AfroSamuraiRecomp-setup-v0.3.14-files.bin` from this
release by itself when you press **Install** (SHA-256
`857a01f9f62feabbe4098ac3d288c574f959ec454e0cc2314de055aa0775e7a0`, 1846986
bytes). You only need to download that file yourself if the PC has no internet at that moment: put it
next to the setup.

Already on 0.1.x, 0.2.x or 0.3.x: run it, choose **Update** and pick your install
folder. Your extracted game, saves, achievements and launcher settings stay.

Linux and SteamOS (Steam Deck, Steam Machine): `AfroSamuraiRecomp-Linux-v0.3.14.desktop`,
see [Linux and SteamOS](#linux-and-steamos-proton) at the bottom.

## New

### RecompLauncher: saves and settings in the game's folder (issue #8)
- Started from RecompLauncher, the game now keeps everything it makes in the
  launcher's data folder, `recompdata` inside the game's folder: saves,
  achievements, the shader cache and its settings (`afro_language.cfg`). The
  launcher backs the saves up from there, and they move and uninstall with the
  game.
- Started any other way (`Play.bat`, the desktop shortcut, Steam under Proton
  with `install.sh`) nothing changes: saves stay in `Documents\afrorecomp` and
  settings in `game\afro_language.cfg`.
- The zip's `recomplauncher.json` now follows the launcher's rules: it names
  only places inside the game's folder.
- The launcher's settings now reach the game. RecompLauncher writes them as
  `key = value`, which the game did not read, so a game set up by the launcher
  (the 0.3.13 zip) ignored them all: it started fullscreen at the default
  settings whatever you chose.

**If you played from RecompLauncher before 0.3.14**, your saves are in
`Documents\afrorecomp`, and the game no longer looks there when the launcher
starts it. Close the game, then copy these two folders into
`<game folder>\recompdata` (the launcher's **Open saves folder** button opens
it):
- `Documents\afrorecomp\B13EBABEBABEBABE` (your save)
- `Documents\afrorecomp\achievements`

The launcher's settings for the game (language, display, frame rate…) start
from the defaults once: set them again on the game's page.

### Release files renamed
- The setup is now `AfroSamuraiRecomp-setup-v<version>.exe`, with
  `AfroSamuraiRecomp-setup-v<version>-files.bin`. The Linux source archive is
  now `afrorecomp-linux-src-v<version>.tar.gz`; the `.desktop` file keeps its
  name. Setups from older releases keep downloading their own files.

## Tested

In RecompLauncher on Windows 11, with the folder built below added as a local
build (Developer tools): its check of `recomplauncher.json` passes with
nothing to review (both saves found in `recompdata`, settings file
`recompdatafro_language.cfg`). Easy Setup rebuilt it without asking for the
disc. The launcher wrote its settings to `recompdatafro_language.cfg`;
with **Display** set to **Window**, **Play** started the game in a window
(before the fix above it started fullscreen). **Open saves folder** opened
`recompdata`.

On Windows 11, with the launcher's build step run the way RecompLauncher runs
it (no window, `RECOMPLAUNCHER=1`, temp folder inside the game's folder):
- Europe `.iso` into an empty folder, tools downloaded: built in 27 minutes;
  the step's last lines name `recompdata` as the saves folder.
- The game started as the launcher starts it (`RECOMPLAUNCHER_DATA` set): it
  read its settings from `recompdata\afro_language.cfg`, built its shader
  cache in `recompdata\cache` and read the achievements from
  `recompdata\achievements` (a copy put there). Nothing in
  `Documents\afrorecomp` was read or changed, and no `game\afro_language.cfg`
  was made. The save itself was not loaded in play: the game opens it from the
  same folder as the achievements.
- The same game started without the launcher: settings from
  `game\afro_language.cfg`, nothing new in `recompdata`, as in 0.3.13.
- The zip unpacked again over it, without the disc: `Already built` at once.

The release setup (`AfroSamuraiRecomp-setup-v0.3.14.exe` above, with the
`-files.bin` next to it), through its window: **Update** of that folder took
the renamed `-files.bin`, compiled what changed and finished in under a
minute. A fresh install with the setup was not run again (unchanged since
0.3.13 apart from the file names). The download of the renamed `-files.bin`
from this release can only be tried once it is published.

Linux: `install.sh` is unchanged since 0.3.12. Only the archive's name changed.

## Still not claimed

- Installing from RecompLauncher's catalog (the published release, not a local
  build) was not tried before release.
- Building inside RecompLauncher through Proton (Linux, Steam Deck): not
  supported and not tried; the step stops on purpose.
- The game under RecompLauncher through Proton: the launcher passes its data
  folder as a `Z:\...` Windows path, which the game uses as it is. Not tried.
- Not tried on a Steam Deck yet.
- Antivirus results can change after release, and some engines may flag the
  setup.
- The setup is not signed.
- No install time is guaranteed on HDD, SSD, or NVMe.

## Linux and SteamOS (Proton)

The Linux install builds the same **Windows** game from your own disc, and Steam
runs it through Proton. About 20 GB must be free. Tested on a Steam Machine
(v0.3.7); not tested on a Steam Deck yet. The Linux install does not use the
setup exe, the `.bin` or the RecompLauncher zip.

**One click (Desktop Mode):**
1. Download `AfroSamuraiRecomp-Linux-v0.3.14.desktop` from this release.
2. Double-click it in the file manager. If it asks what to do with the file,
   choose to run (execute) it. If it opens as text instead, right-click it,
   *Properties → Permissions → Is executable*, then double-click it again.
3. A terminal opens. It downloads `afrorecomp-linux-src-v0.3.14.tar.gz` from this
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
tar -xzf afrorecomp-linux-src-v0.3.14.tar.gz
cd afrorecomp-v0.3.14
./install.sh --iso "/path/to/Afro Samurai (Europe).iso"
# update an existing install:
./install.sh --update --dir "/path/to/AfroSamuraiRecomp"
```

`git clone` of the tag `v0.3.14` gives the same files. Options and details:
README section
[Linux and SteamOS (Proton)](https://github.com/LomoXSoft/AfroSamuraiRecomp#linux-and-steamos-proton).
