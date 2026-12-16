# AfroSamuraiRecomp v0.4.0 – Experimental 120 FPS and performance improvements

**120 FPS is now available as an experimental option.** The default stays at 30 FPS. If you already play at 30 or 60 FPS, updating keeps that setting.

## Downloads

You need your own Europe or USA copy of Afro Samurai for Xbox 360. Setup builds the game locally. No game files or game executable are included. Allow about 20 GB of free space for a new installation.

- **[Windows setup (.exe)](https://github.com/LomoXSoft/AfroSamuraiRecomp/releases/download/v0.4.0/AfroSamuraiRecomp-setup-v0.4.0.exe)** downloads and verifies the [matching source package](https://github.com/LomoXSoft/AfroSamuraiRecomp/releases/download/v0.4.0/AfroSamuraiRecomp-setup-v0.4.0-files.bin) automatically. You can also put both files in the same folder. To update, close the game, choose **Update** and select the existing installation folder containing `game\Play.bat`.
- **[Linux and SteamOS installer (.desktop)](https://github.com/LomoXSoft/AfroSamuraiRecomp/releases/download/v0.4.0/AfroSamuraiRecomp-Linux-v0.4.0.desktop)** runs in Desktop Mode. Allow execution in the file properties, then open it. It downloads and verifies the [Linux source archive](https://github.com/LomoXSoft/AfroSamuraiRecomp/releases/download/v0.4.0/afrorecomp-linux-src-v0.4.0.tar.gz) and updates an existing installation in `~/Games/AfroSamuraiRecomp`. Follow `STEAM_SETUP.txt` to play through Proton.
- **RecompLauncher** uses the [Windows x64 source ZIP](https://github.com/LomoXSoft/AfroSamuraiRecomp/releases/download/v0.4.0/AfroSamuraiRecomp-v0.4.0-Windows-x64.zip). Choose Install or Update in the launcher.

## Trying 120 FPS

Open **Graphics → Frame rate → 120 (experimental)** in the launcher or the F1 menu, then set **VSync → Off**. Press **F3** to see the guest frame rate.

**Host VSync** supports 120 FPS at 120 and 240 Hz. It uses 60 FPS at 60 and 180 Hz, and the regular frame limiter at 144 and 165 Hz. **VSync → On** uses the original game timer and can cap the game at 60 FPS.

## Performance and setup

- The graphics plugin skips repeated shader uploads and reduces temporary allocations when processing draw commands. At 120 FPS, overlays update with each game frame.
- Windows spends less CPU time keeping the guest clock up to date.
- The Europe build skips unnecessary collision checks and reduces stalls when writing graphics buffers during combat. The USA build retains the original routines for these two changes.
- Windows setup avoids a second code generation pass and skips unrelated SDK submodules when checking patches.

## Test coverage and known issues

Short Windows tests with the Europe disc reached a median of 120 FPS in Prelude and at a later checkpoint on a Core i7-10700F and Radeon RX 9060 XT. Performance can drop in combat. These samples cover only parts of two levels. USA gameplay, Linux and SteamOS gameplay through Proton, audio sync and Host VSync on physical 120 and 240 Hz displays still need testing.

If timing or progression breaks, switch to **30 (original)** and retry the checkpoint. [Known issues](https://github.com/LomoXSoft/AfroSamuraiRecomp/blob/v0.4.0/docs/KNOWN_ISSUES.md) include reports at 60 FPS in Lowdown East Pass and on the bridge in the next level. Please [report issues](https://github.com/LomoXSoft/AfroSamuraiRecomp/issues) with your disc region, operating system, level, checkpoint, frame rate, VSync setting, display refresh rate and `afro.log`. Leave game files out of reports.

<details>
<summary>SHA-256 checksums</summary>

```text
1190e31fb46791a1798c33bb0d4eb06fc92e42dcb7f1ca7a6eebe4fea67ec02a  afrorecomp-linux-src-v0.4.0.tar.gz
45f487eba7a80a8e63aaaa65387855357c85328d1689405e930d1d3755f3ae90  AfroSamuraiRecomp-Linux-v0.4.0.desktop
b8f86d10fcdfaed9fd01fd560fe759a2a8dea43c51b2a5630944710612af8487  AfroSamuraiRecomp-setup-v0.4.0-files.bin
e2cde61a6de44f6738a6f18341bba01274ee68c08cbb2c25132282ff5e047ee8  AfroSamuraiRecomp-setup-v0.4.0.exe
ec833a97ce097c8616ce7a5f00d43b96ebdd4569d8abd84d28c8d719a070f325  AfroSamuraiRecomp-v0.4.0-Windows-x64.zip
```

</details>
