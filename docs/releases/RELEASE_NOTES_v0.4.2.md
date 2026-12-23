# AfroSamuraiRecomp v0.4.2 – Experimental Vulkan for Windows

## Downloads

**Choose one setup option** from the first four rows. You'll need your own USA or European Xbox 360 disc image or extracted game files.

| Platform or purpose | Download | What to do |
| --- | --- | --- |
| **Windows** | [AfroSamuraiRecomp-setup-v0.4.2.exe](https://github.com/LomoXSoft/AfroSamuraiRecomp/releases/download/v0.4.2/AfroSamuraiRecomp-setup-v0.4.2.exe) | Run the installer. If the game is already installed, choose **Update**. |
| **Steam Deck or Linux with RecompLauncher** | [AfroSamuraiRecomp-v0.4.2-Linux-x64.tar.gz](https://github.com/LomoXSoft/AfroSamuraiRecomp/releases/download/v0.4.2/AfroSamuraiRecomp-v0.4.2-Linux-x64.tar.gz) | Windows game through Proton. Add it with **Add a build** (steps below). Don't install it from the store page. |
| **Linux or Steam Deck** | [AfroSamuraiRecomp-Linux-v0.4.2.desktop](https://github.com/LomoXSoft/AfroSamuraiRecomp/releases/download/v0.4.2/AfroSamuraiRecomp-Linux-v0.4.2.desktop) | Run the standalone installer. On Steam Deck, use Desktop Mode. |
| **RecompLauncher on Windows** | [AfroSamuraiRecomp-v0.4.2-Windows-x64.zip](https://github.com/LomoXSoft/AfroSamuraiRecomp/releases/download/v0.4.2/AfroSamuraiRecomp-v0.4.2-Windows-x64.zip) | Install or update through RecompLauncher. It downloads this ZIP automatically. |
| Windows source package | [AfroSamuraiRecomp-setup-v0.4.2-files.bin](https://github.com/LomoXSoft/AfroSamuraiRecomp/releases/download/v0.4.2/AfroSamuraiRecomp-setup-v0.4.2-files.bin) | Windows setup downloads this automatically. |
| Linux source package | [afrorecomp-linux-src-v0.4.2.tar.gz](https://github.com/LomoXSoft/AfroSamuraiRecomp/releases/download/v0.4.2/afrorecomp-linux-src-v0.4.2.tar.gz) | The standalone Linux installer downloads this automatically. |
| Optional verification | [SHA256SUMS.txt](https://github.com/LomoXSoft/AfroSamuraiRecomp/releases/download/v0.4.2/SHA256SUMS.txt) | Compare the SHA-256 hash of your download with the matching entry. |

### Steam Deck and Linux with RecompLauncher

The store page only offers the Windows ZIP, and its setup stops on Linux. Use **Add a build** instead:

1. In Desktop Mode, install Proton through Steam or GE-Proton through RecompLauncher. Keep 20 GiB free on a Linux drive.
2. Extract the [Linux x64 archive](https://github.com/LomoXSoft/AfroSamuraiRecomp/releases/download/v0.4.2/AfroSamuraiRecomp-v0.4.2-Linux-x64.tar.gz) into its own empty folder.
3. In RecompLauncher, turn on **Settings → Developers → Developer tools**, choose **Add a build** and select that folder.
4. Press **Play**, choose your Xbox 360 ISO or extracted disc folder, review the Microsoft license and start setup.

This is the Windows game running through Proton, not a native Linux version. This method was tested on a Steam Deck with v0.4.1.

Linux and Steam Deck use Proton. For steadier frame pacing on Steam Deck, choose **30 FPS**. The new graphics API selector is Windows-only.

## How to try Vulkan

Windows players can now try **Vulkan** if they see graphical glitches or performance problems with Direct3D 12. **Direct3D 12 remains the default.** Updating alone won't change your renderer.

1. Close the game and update to **v0.4.2**. The first update builds both graphics backends and may take longer than usual.
2. In **RecompLauncher**, open the game's settings and choose **Graphics → Graphics API → Vulkan (experimental)**. With the **standalone Windows launcher**, hold Shift while starting the game and choose **Settings → Experimental → Graphics API → Vulkan**.
3. Start the game. To confirm the renderer, look for `afro: graphics API Vulkan` in `afro.log`.

If Vulkan can't create the graphics provider or presenter, the game tries Direct3D 12 automatically. If you see problems after startup, switch back to **Direct3D 12** in the same menu and restart. You can also use `--gpu=d3d12` or `--gpu=vulkan` for one launch. RTV and ROV apply only to Direct3D 12.

Vulkan supports button prompts, ultrawide movie framing and Host VSync. This release also adapts the integer texture and quad depth fixes for Vulkan.

## Testing and feedback

Testing covered the European disc on a Radeon RX 9060 XT, including combat at the 30 and 60 FPS settings, 2× resolution, FSR, FXAA and automatic fallback with the Vulkan driver unavailable.

**Intel Iris Xe** — The player who couldn't run v0.4.0 confirmed that v0.4.2 runs as expected on their system. Vulkan remains experimental. Performance varies by GPU and scene.

If you try Vulkan on integrated graphics, please compare the same scene at the same resolution and frame rate on both renderers. [Report the results](https://github.com/LomoXSoft/AfroSamuraiRecomp/issues) with your GPU, driver version, disc region and `afro.log`. Please leave game files out of reports.
