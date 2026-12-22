# AfroSamuraiRecomp v0.4.1 – Experimental Linux Easy Setup

RecompLauncher can now build Afro Samurai on Linux from your own USA or European Xbox 360 disc and start it through Proton. The Linux package includes its own setup and launch scripts. The Windows ZIP and standalone Linux installer remain available.

## Linux and Steam Deck

1. In Desktop Mode, install Proton through Steam or GE-Proton through RecompLauncher. Allow at least 20 GiB of free space on a Linux filesystem.
2. Choose the **Linux x64** download in RecompLauncher. If the catalog still offers the Windows ZIP or the standalone source archive, extract the [Linux Easy Setup archive](https://github.com/LomoXSoft/AfroSamuraiRecomp/releases/download/v0.4.1/AfroSamuraiRecomp-v0.4.1-Linux-x64.tar.gz) into an empty folder. Enable **Settings → Developers → Developer tools**, then use **Add a build** to select the folder containing `prepare.sh` and `play.sh`.
3. Press **Play**. When Easy Setup asks for your copy, choose your Xbox 360 ISO or the extracted disc folder containing `default.xex`, `common` and `xbox2`. The launcher installation folder cannot serve as your disc.
4. Review the Microsoft license and tick the box if you accept. Start setup and wait for **Ready to Play**. Keep the build files for faster updates.

**Steam Deck controls** default to Controller on first launch. If B also opens the skills menu or the prompts flicker, select **Game Settings → Controls → Controller** and restart.

The launcher keeps the extracted game for future builds and manages settings and local save backups. If setup fails, check `.afro-build/install.log` in the game folder. A failed build leaves the working game in place.

**Standalone Linux users** can continue with the [desktop installer](https://github.com/LomoXSoft/AfroSamuraiRecomp/releases/download/v0.4.1/AfroSamuraiRecomp-Linux-v0.4.1.desktop). It downloads the [matching source archive](https://github.com/LomoXSoft/AfroSamuraiRecomp/releases/download/v0.4.1/afrorecomp-linux-src-v0.4.1.tar.gz). Follow `STEAM_SETUP.txt` to play through Steam. The Steam shortcut and RecompLauncher keep saves in separate locations.

## Windows

[Windows setup](https://github.com/LomoXSoft/AfroSamuraiRecomp/releases/download/v0.4.1/AfroSamuraiRecomp-setup-v0.4.1.exe) downloads the [matching source package](https://github.com/LomoXSoft/AfroSamuraiRecomp/releases/download/v0.4.1/AfroSamuraiRecomp-setup-v0.4.1-files.bin) automatically. Close the game and choose **Update** for an existing installation. RecompLauncher uses the [Windows x64 ZIP](https://github.com/LomoXSoft/AfroSamuraiRecomp/releases/download/v0.4.1/AfroSamuraiRecomp-v0.4.1-Windows-x64.zip).

## Test coverage

Tested with the USA disc on a Steam Deck running SteamOS 3.9.5 in Desktop Mode with Proton 11. Setup from an extracted copy took about 18 minutes. New Game, checkpoint loading, sound and the built-in controls worked. The USA ISO was also tested on Ubuntu under WSL2 with GE-Proton. These tests used local builds. The live catalog download and Gaming Mode still need verification.

Please include your disc region, operating system, Proton version and the relevant log when [reporting problems](https://github.com/LomoXSoft/AfroSamuraiRecomp/issues). Leave game files out of reports.
