# AfroSamuraiRecomp v0.4.2 – Experimental Vulkan for Windows

## Downloads

**Choose one setup option** from the first four rows. You'll need your own USA or European Xbox 360 disc image or extracted game files.

| Platform or purpose | Download | What to do |
| --- | --- | --- |
| **Windows** | [AfroSamuraiRecomp-setup-v0.4.2.exe](https://github.com/LomoXSoft/AfroSamuraiRecomp/releases/download/v0.4.2/AfroSamuraiRecomp-setup-v0.4.2.exe) | Run the installer. If the game is already installed, choose **Update**. |
| **Linux or Steam Deck** | [AfroSamuraiRecomp-Linux-v0.4.2.desktop](https://github.com/LomoXSoft/AfroSamuraiRecomp/releases/download/v0.4.2/AfroSamuraiRecomp-Linux-v0.4.2.desktop) | Run the standalone installer. On Steam Deck, use Desktop Mode. |
| **RecompLauncher on Windows** | [AfroSamuraiRecomp-v0.4.2-Windows-x64.zip](https://github.com/LomoXSoft/AfroSamuraiRecomp/releases/download/v0.4.2/AfroSamuraiRecomp-v0.4.2-Windows-x64.zip) | Install or update through RecompLauncher. It downloads this ZIP automatically. |
| **RecompLauncher on Linux or Steam Deck** | [AfroSamuraiRecomp-v0.4.2-Linux-x64.tar.gz](https://github.com/LomoXSoft/AfroSamuraiRecomp/releases/download/v0.4.2/AfroSamuraiRecomp-v0.4.2-Linux-x64.tar.gz) | Choose **Linux x64** in RecompLauncher. If it's missing, follow the [manual Easy Setup instructions](https://github.com/LomoXSoft/AfroSamuraiRecomp/blob/v0.4.2/README.md#linux-and-steam-deck-easy-setup-experimental). |
| Windows source package | [AfroSamuraiRecomp-setup-v0.4.2-files.bin](https://github.com/LomoXSoft/AfroSamuraiRecomp/releases/download/v0.4.2/AfroSamuraiRecomp-setup-v0.4.2-files.bin) | Windows setup downloads this automatically. |
| Linux source package | [afrorecomp-linux-src-v0.4.2.tar.gz](https://github.com/LomoXSoft/AfroSamuraiRecomp/releases/download/v0.4.2/afrorecomp-linux-src-v0.4.2.tar.gz) | The standalone Linux installer downloads this automatically. |
| Optional verification | [SHA256SUMS.txt](https://github.com/LomoXSoft/AfroSamuraiRecomp/releases/download/v0.4.2/SHA256SUMS.txt) | Compare the SHA-256 hash of your download with the matching entry. |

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

**Intel Iris Xe** — The player who reported the issue confirmed that switching to Vulkan in v0.4.2 resolved it on their system. Vulkan remains experimental. Performance varies by GPU and scene.

If you try Vulkan on integrated graphics, please compare the same scene at the same resolution and frame rate on both renderers. [Report the results](https://github.com/LomoXSoft/AfroSamuraiRecomp/issues) with your GPU, driver version, disc region and `afro.log`. Please leave game files out of reports.
