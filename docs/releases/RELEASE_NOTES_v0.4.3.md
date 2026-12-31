# AfroSamuraiRecomp v0.4.3 – Keyboard and mouse input fixes

## Downloads

**Choose one setup option** from the first four rows. You'll need your own USA or European Xbox 360 disc image or extracted game files.

| Platform or purpose | Download | What to do |
| --- | --- | --- |
| **Windows** | [AfroSamuraiRecomp-setup-v0.4.3.exe](https://github.com/LomoXSoft/AfroSamuraiRecomp/releases/download/v0.4.3/AfroSamuraiRecomp-setup-v0.4.3.exe) | Run the installer. If the game is already installed, choose **Update**. |
| **Steam Deck or Linux with RecompLauncher** | [AfroSamuraiRecomp-v0.4.3-Linux-Proton.tar.gz](https://github.com/LomoXSoft/AfroSamuraiRecomp/releases/download/v0.4.3/AfroSamuraiRecomp-v0.4.3-Linux-Proton.tar.gz) | Use **Add a build** with this Proton package. See the steps below. |
| **Linux or Steam Deck** | [AfroSamuraiRecomp-Linux-v0.4.3.desktop](https://github.com/LomoXSoft/AfroSamuraiRecomp/releases/download/v0.4.3/AfroSamuraiRecomp-Linux-v0.4.3.desktop) | Run the standalone installer. On Steam Deck, use Desktop Mode. |
| **RecompLauncher on Windows** | [AfroSamuraiRecomp-v0.4.3-Windows-x64.zip](https://github.com/LomoXSoft/AfroSamuraiRecomp/releases/download/v0.4.3/AfroSamuraiRecomp-v0.4.3-Windows-x64.zip) | Install or update through RecompLauncher. It downloads this ZIP automatically. |
| Windows source package | [AfroSamuraiRecomp-setup-v0.4.3-files.bin](https://github.com/LomoXSoft/AfroSamuraiRecomp/releases/download/v0.4.3/AfroSamuraiRecomp-setup-v0.4.3-files.bin) | Windows setup downloads this automatically. |
| Linux source package | [afrorecomp-linux-src-v0.4.3.tar.gz](https://github.com/LomoXSoft/AfroSamuraiRecomp/releases/download/v0.4.3/afrorecomp-linux-src-v0.4.3.tar.gz) | The standalone Linux installer downloads this automatically. |
| Optional verification | [SHA256SUMS.txt](https://github.com/LomoXSoft/AfroSamuraiRecomp/releases/download/v0.4.3/SHA256SUMS.txt) | Compare the SHA-256 hash of your download with the matching entry. |

## What's changed

- **Keyboard and mouse** — Quick camera movements and short taps mapped to **A, B, X or Y** could disappear between frames, especially at low frame rates. The game now keeps them until the next input check. This applies to Windows and Proton. Physical gamepad input is unchanged.
- **Laptops with two GPUs** — The Windows build now prefers the dedicated GPU when available. Your per-game Windows graphics preference still takes priority.
- **Linux and Steam Deck** — The Easy Setup archive now ends in `Linux-Proton.tar.gz`. It still runs the Windows game through Proton.

## Steam Deck and Linux with RecompLauncher

1. Install Proton through Steam or GE-Proton through RecompLauncher. On Steam Deck, use Desktop Mode. Allow 20 GiB of free space on a Linux drive.
2. Extract the **Linux-Proton** archive linked above into its own empty folder.
3. Enable **Settings → Developers → Developer tools**, then use **Add a build** and select that folder. The Windows ZIP uses a different setup program.
4. Press **Play**, select your Xbox 360 ISO or extracted disc folder, review the Microsoft license and start setup.

For steadier frame pacing on Steam Deck, choose **30 FPS**. See the [Linux and Steam Deck guide](https://github.com/LomoXSoft/AfroSamuraiRecomp/blob/v0.4.3/README.md#linux-and-steam-deck-easy-setup-experimental) for details.

## Testing and feedback

The input fix passed tests on Windows and under GE-Proton on Ubuntu. In a low-frame-rate Proton test, the game received all 17 simulated mouse movements and all 17 short clicks. This test measured input delivery. Low frame rates can still delay what you see on screen.

Testing on Fedora with Intel Iris Xe and on a physical dual-GPU laptop is still pending. If you feel a delay, please [report it](https://github.com/LomoXSoft/AfroSamuraiRecomp/issues) with your input device, the affected actions, your FPS in that scene (**F3**) and `afro.log`.
