# AfroSamuraiRecomp v0.3.13 – RecompLauncher builds the game itself

Source-only release. The downloadable programs build the game on your PC from
your own Europe or USA disc. No game executable and no game files are included.

HDD installation can take a long time; SSD/NVMe recommended.

## Download

**RecompLauncher:** install or update Afro Samurai Recomp there. It takes
`AfroSamuraiRecomp-v0.3.13-Windows-x64.zip` by itself (see below).

**Windows, without RecompLauncher:** `afrosetup-v0.3.13.exe`

SHA-256 `bc3c61f52451a838de9612b388b69d89d054bfacaa4315cc176965511e562c5a`

412672 bytes. Not checked on VirusTotal for this release.

The setup downloads `afrosetup-v0.3.13-files.bin` from this release by itself
when you press **Install** (SHA-256
`1741a9c6cc34234ae5eeca3f84262b3643789322a9cc02b6036ed8105db23ffb`, 1827078
bytes). You only need to download that file yourself if the PC has no internet at that moment: put it
next to the setup.

Already on 0.1.x, 0.2.x or 0.3.x: run it, choose **Update** and pick your install
folder. Your extracted game, saves, achievements and launcher settings stay.

Linux and SteamOS (Steam Deck, Steam Machine): `AfroSamuraiRecomp-Linux-v0.3.13.desktop`,
see [Linux and SteamOS](#linux-and-steamos-proton) at the bottom.

## New

### RecompLauncher builds the game in its own folder (issue #8)
- RecompLauncher no longer runs setup programs. This release adds
  `AfroSamuraiRecomp-v0.3.13-Windows-x64.zip` (SHA-256
  `e8e48f2c2a18e42ad8a5a9c40522b6bf866ea75fd60a81e7c68ec8358aa65fb2`, 931348 bytes):
  the project's source and a build step, no game files and no programs.
- The launcher unpacks it into the game's folder and asks for your disc: the
  `.iso`, or the folder extracted from it. It checks that the disc is
  Afro Samurai (Xbox 360 title ID `4E4D07D8`, Europe or USA).
- Tick the Microsoft C++ compiler and Windows SDK license on the setup screen.
  The build downloads them from Microsoft into the game's folder, as the setup
  does. Nothing is installed in Windows.
- The build runs without a window, with the launcher's progress bar. A wrong
  disc sends you back to choose another one, with the reason.
- The extracted game and the build tools stay in the game's folder, so after an
  update the launcher rebuilds without asking for the disc and only what
  changed is compiled. **Delete the build tools after building** frees about
  8 GB; every update then downloads them again and builds everything.
- On Linux and the Steam Deck the launcher would build through Proton. That is
  not supported yet: the step stops and points to `install.sh`.
- A game folder whose path has accents or other non-English letters cannot be
  built (a limit of the ReXGlue tools). The step now says so at once.

### Windows setup and install.bat too
- A disc that is not the Europe or USA Afro Samurai no longer stays extracted
  after the check fails. Before, every later run failed the same way, even with
  the right disc.
- An install folder you moved or renamed can be updated again. Before, the
  build stopped with a CMake error about the old folder. The first build after
  the move compiles everything once.
- An update that kept the build tools needs 6 GB free instead of 20 GB.

## Tested

In RecompLauncher on Windows 11, with this zip added as a local build
(Developer tools): its check of `recomplauncher.json` passes (its only notes:
saves live in Documents, as before). Easy Setup accepted the Europe `.iso`,
showed both options, built the game in 19 minutes with the launcher's progress
bar, wrote its settings to `game\afro_language.cfg`, and **Play** started the
game (title screen at 30 FPS). Saves were not changed.

Also on Windows 11, with the build step run the way RecompLauncher runs it (no
window, no input, `RECOMPLAUNCHER=1`, temp folder inside the game's folder):
- Europe `.iso`: full build in about 13 minutes with the tools already
  downloaded; well-formed progress lines. A rebuild after deleting the build
  tools, downloading everything again: 22 minutes.
- USA extracted folder after the Europe build: extracted again, region switched,
  built in 7 minutes.
- Run again with nothing changed, with or without the disc: `Already built` at
  once. A newer zip unpacked over it: rebuilt in under a minute without the disc.
- No license tick: stops at once with the reason. A disc that is not
  Afro Samurai: reported as a wrong disc with the reason, nothing kept from it.
- **Delete the build tools after building**: frees about 8 GB; the next update
  downloads them again and builds.
- An installation made with the 0.3.13 setup, with this zip unpacked over it:
  rebuilt without the disc in under a minute. Then the folder renamed: built
  again (everything compiled once), and incremental after that.
- Under Wine (simulated by the registry key it checks): the step stops and
  points to `install.sh`.

The release setup (`afrosetup-v0.3.13.exe` above), through its window:
- New install from the Europe `.iso` into an empty folder: finished in
  17 minutes ("INSTALACION OK").
- A 0.3.12 install (built from the `v0.3.12` tag), its folder then renamed:
  **Update** cleared the build folders made at the old path, compiled once and
  finished in 5 minutes.

Linux: `install.sh` is unchanged since 0.3.12 (tested then on WSL). The
archive was checked (version, `install.sh`, the `.desktop` file's SHA-256),
not installed again.

## Still not claimed

- Installing from RecompLauncher's catalog (the published release, not a local
  build) was not tried before release.
- Building inside RecompLauncher through Proton (Linux, Steam Deck): not
  supported and not tried; the step stops on purpose.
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
1. Download `AfroSamuraiRecomp-Linux-v0.3.13.desktop` from this release.
2. Double-click it in the file manager. If it asks what to do with the file,
   choose to run (execute) it. If it opens as text instead, right-click it,
   *Properties → Permissions → Is executable*, then double-click it again.
3. A terminal opens. It downloads `afrorecomp-linux-v0.3.13.tar.gz` from this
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
tar -xzf afrorecomp-linux-v0.3.13.tar.gz
cd afrorecomp-v0.3.13
./install.sh --iso "/path/to/Afro Samurai (Europe).iso"
# update an existing install:
./install.sh --update --dir "/path/to/AfroSamuraiRecomp"
```

`git clone` of the tag `v0.3.13` gives the same files. Options and details:
README section
[Linux and SteamOS (Proton)](https://github.com/LomoXSoft/AfroSamuraiRecomp#linux-and-steamos-proton).
