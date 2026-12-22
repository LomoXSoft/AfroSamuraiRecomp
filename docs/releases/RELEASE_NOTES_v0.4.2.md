# AfroSamuraiRecomp v0.4.2 – Experimental Vulkan for Windows

Windows players can now try **Vulkan** if they see graphical glitches or performance problems with Direct3D 12. **Direct3D 12 remains the default.** Updating alone won't change your renderer.

## How to try Vulkan

1. Close the game and update to **v0.4.2**. The first update builds both graphics backends and may take longer than usual.
2. In **RecompLauncher**, open the game's settings and choose **Graphics → Graphics API → Vulkan (experimental)**. With the **standalone Windows launcher**, hold Shift while starting the game and choose **Settings → Experimental → Graphics API → Vulkan**.
3. Start the game. To confirm the renderer, look for `afro: graphics API Vulkan` in `afro.log`.

If Vulkan can't create the graphics provider or presenter, the game tries Direct3D 12 automatically. If you see problems after startup, switch back to **Direct3D 12** in the same menu and restart. You can also use `--gpu=d3d12` or `--gpu=vulkan` for one launch. RTV and ROV apply only to Direct3D 12.

Vulkan supports button prompts, ultrawide movie framing and Host VSync. This release also adapts the integer texture and quad depth fixes for Vulkan.

## Testing and feedback

Testing covered the European disc on a Radeon RX 9060 XT, including combat at the 30 and 60 FPS settings, 2× resolution, FSR, FXAA and automatic fallback with the Vulkan driver unavailable. **Intel Iris Xe is still unverified.** Performance varies by GPU and scene.

If you try Vulkan on integrated graphics, please compare the same scene at the same resolution and frame rate on both renderers. [Report the results](https://github.com/LomoXSoft/AfroSamuraiRecomp/issues) with your GPU, driver version, disc region and `afro.log`. Please leave game files out of reports.

## Downloads

- **Windows** — Run [Windows setup](https://github.com/LomoXSoft/AfroSamuraiRecomp/releases/download/v0.4.2/AfroSamuraiRecomp-setup-v0.4.2.exe) and choose **Update** for an existing installation. It downloads the [matching source package](https://github.com/LomoXSoft/AfroSamuraiRecomp/releases/download/v0.4.2/AfroSamuraiRecomp-setup-v0.4.2-files.bin) automatically. RecompLauncher uses the [Windows x64 ZIP](https://github.com/LomoXSoft/AfroSamuraiRecomp/releases/download/v0.4.2/AfroSamuraiRecomp-v0.4.2-Windows-x64.zip).
- **Linux and Steam Deck** — Keep using Proton. The new selector is Windows-only. Use [Linux Easy Setup](https://github.com/LomoXSoft/AfroSamuraiRecomp/releases/download/v0.4.2/AfroSamuraiRecomp-v0.4.2-Linux-x64.tar.gz) with [these instructions](https://github.com/LomoXSoft/AfroSamuraiRecomp/blob/v0.4.2/README.md#linux-and-steam-deck-easy-setup-experimental), or run the standalone [desktop installer](https://github.com/LomoXSoft/AfroSamuraiRecomp/releases/download/v0.4.2/AfroSamuraiRecomp-Linux-v0.4.2.desktop). It downloads the [Linux source archive](https://github.com/LomoXSoft/AfroSamuraiRecomp/releases/download/v0.4.2/afrorecomp-linux-src-v0.4.2.tar.gz). For steadier frame pacing on Steam Deck, choose **30 FPS**.

All installations require your own USA or European Xbox 360 disc image or extracted game files.
