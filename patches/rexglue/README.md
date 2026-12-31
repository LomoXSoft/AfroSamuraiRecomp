# ReXGlue GPU plugin and runtime patches

## zzzzzzzzzzzzzzzzzzz-afro-input-poll.patch (runtime, BSD-3)

The keyboard and mouse driver used to discard motion older than the smoothing
setting (5 ms by default). At 24 FPS the game reads the pad about every 42 ms.
The driver now averages over at least the elapsed time between game reads.
Longer smoothing settings still work. A keyboard or mouse press mapped to A,
B, X or Y stays available for one read even if released between frames.
Multiple taps of the same button in a single frame count as one press.

The overlay checks for the menu shortcut every frame. That check and controller
connection queries leave the pending input alone. Focus loss and closing a
blocking dialog discard it. Input older than 200 ms expires to avoid replay
after a stall. Physical gamepads still use their original drivers.

Run the input regression from a Windows developer prompt after building the
patched SDK. It needs no game files. Use the same headers and runtime build.

```bat
set "SDK=..\rexglue-sdk"
set "BIN=%SDK%\out\win-amd64\Release"
clang-cl /std:c++latest /O2 /MD /EHsc /DNOMINMAX /DWIN32_LEAN_AND_MEAN ^
  /I"%SDK%\include" /I"%SDK%\out\build\win-amd64\include" ^
  /I"%SDK%\thirdparty\fmt\include" /I"%SDK%\thirdparty\simde" ^
  /I"%SDK%\thirdparty\spdlog\include" checks\test_input_poll.cpp ^
  /Fo"%BIN%\test_input_poll.obj" /Fe"%BIN%\test_input_poll.exe" /link "%BIN%\rexruntime.lib"
"%BIN%\test_input_poll.exe"
```

## zzzzzzzzzzzzzzzzzz-afro-gpu-choice.patch (runtime, BSD-3)

Windows lists the card that drives the screen first, on most laptops the
integrated one. The Direct3D 12 provider took that card. It now checks whether
it shares system memory and, if so, moves to the first dedicated card in
Windows' high performance order that can start Direct3D 12. The Vulkan provider
tries dedicated cards before an integrated one. PCs with one card, or with a
dedicated card listed first, keep the same card as before.

`GpuPreference` for this executable in Windows' graphics settings is respected:
power saving or a specific card turns the change off. So do `d3d12_adapter` and
`vulkan_device`. The log names the card in use (`DXGI adapter` or `Vulkan
device`). With more than one card, `afro gpu` lines say what Direct3D 12 found and
whether it switched.

To test the choice against made-up PCs, set `AFRO_PATCHED_SDK` to the patched
SDK source directory and run `python checks/test_gpu_choice.py` in a developer
prompt. It adds and removes one graphics settings entry for its own test program.

## zzzzzzzzzzzzzzzzz-afro-vulkan.patch (Windows GPU plugin and runtime, BSD-3)

The Windows build enables both graphics backends. Vulkan loads the driver
at runtime. The app probes presentation before guest startup so ReXGlue can
still take its default Direct3D 12 path on initialization failure.

The Vulkan patch reuses the texture cache's integer scale bits and the
button glyph matcher. The SPIR-V translator restores integer channels
after signedness and before exponent bias. New uniform fields follow the
tessellation fields to preserve the offsets used by helper shaders. The
quad depth adjustment applies only to actual quad geometry shader draws
on the host render target path. The Vulkan presenter uses FIFO for Host
VSync and reconnects when that setting changes.

## zzzzzzzzzzzzzzzz-afro-gpu-batches.patch (GPU plugin, BSD-3)

The D3D12 command processor compares float and Boolean/loop constants
bit for bit as it swaps incoming words into the register file on x64.
An identical packet leaves the buffer's current dirty flag alone. Changed
packets use the existing shader usage checks. Fetch constants still
invalidate texture and vertex bindings as before.

Shared memory requests for one range use a stack slot. The same code
validates, sorts and merges ranges, checks residency under the existing
lock and queues any missing pages for upload.

To test in a developer prompt, set `AFRO_PATCHED_SDK` to the patched SDK
source directory and run `python checks/test_gpu_batches.py`. The test
compiles the patched constant copy and range merge code with Clang
and compares their results against synthetic inputs.

## afro-clock-wait.patch (runtime, BSD-3)

The kernel updates the guest timestamp every millisecond. On Windows the
timer queue now waits for either a high-resolution timer or a notification
that another timer was queued. The consumer checks the ring before sleeping
and after waking because a single notification can cover several requests.
The original queue still orders callbacks and handles cancellation. The
original polling wait remains available if Windows cannot create or arm
the timer, and on non-Windows builds.

To check the runtime from the repository root in a Windows developer prompt,
set `SDK` to the patched ReXGlue source directory and run:

```bat
set "BIN=%SDK%\out\win-amd64\Release"
clang-cl /std:c++latest /O2 /MD /EHsc /I"%SDK%\include" checks\test_timer_queue.cpp ^
  /Fo"%BIN%\test_timer_queue.obj" /Fe"%BIN%\test_timer_queue.exe" "%BIN%\rexruntime.lib" winmm.lib
"%BIN%\test_timer_queue.exe"
```

The check interrupts a long wait, cancels a callback, queues 2,048 requests
from four producers and measures a 1 ms repeating timer. Compare cycles per
tick and callback lateness on the same host. These timings measure the timer
thread alone. Measure combat FPS separately with `--afro_perf_log=true`.

## zzzzzzzzzzzzzzz-afro-120-perf.patch (GPU plugin and UI, BSD-3)

With 120 FPS selected, the Windows presenter draws the overlays with each
new game frame. The F1 frame rate setting updates this policy immediately.
After 100 ms without game frames, the UI can repaint on its own again.
At 30 and 60 FPS the earlier rule for blocking presents still applies.
Use `afro_present_diag` to count UI repaints. Setting
`afro_ui_repaint_with_frames=false` disables both rules for comparison.

At all frame rates, sequential Type-0 packets wholly within the context
registers (0x2000 through 0x23FF) use the ring buffer's byte-swapping read
and a direct volatile store. Other ranges and repeated writes to one register
keep their existing handlers. Set `afro_context_writes=false` at startup to
compare with the old path. To test wraparound, bounds and register contents,
set `AFRO_PATCHED_SDK` to the patched source tree and run
`python checks/test_context_writes.py` with a C++23 compiler on PATH.

## zzzzzzzzzzzzzz-afro-host-vsync.patch (D3D12 presenter and UI, BSD-3)

With `afro_host_vsync` enabled, the presenter publishes the display number
and refresh multiple to the frame limiter in `app/src/frame_pacing.cpp`.
On supported displays the presenter omits the tearing flag and the game
thread waits for vertical blank. The UI thread wakes for new frames.
When the driver blocks presentation, UI repaints follow guest frames
until those stop for 100 ms. Set `afro_present_diag` to log frame delivery
and the number of refreshes between new frames.

## zzzzzzzzzzzzz-afro-aspect-screens.patch (GPU plugin, our own)
Modifies BSD-3 ReXGlue code and is distributed under the same BSD 3-Clause
license; code only. At each swap the D3D12 command processor asks the executable
for the display aspect of this frame (`afro_display_aspect`, looked up by name in
the running executable, so other executables are not affected) before it hands
the picture to the presenter. With a wide aspect ratio setting, afrorecomp.exe
answers 16:9 while the start-up logos or a full-screen movie show, so they keep
their 16:9 shape with bars at the sides; otherwise the video
mode's aspect is used as before. The Vulkan path is not changed.

## xenia-d119505.patch (backport of xenia-canary d119505, part A)

Base: ReXGlue `development` @ `bd833a2a` (same commit as the SDK nightly
0.10.0.24-dev.gbd833a2). Upstream: xenia-canary commit d119505, "integer
num_format fetches on fixed-point textures".

License: these patches modify ReXGlue / Xenia code and is distributed under
their BSD 3-Clause license (Copyright (c) 2026 Tom Clay; portions Copyright
(c) 2022 Ben Vanik and Xenia project contributors). See the ReXGlue
repository's LICENSE. The rest of this repository is GPL-3.0.

## What it does (D3D12 GPU plugin only)
- Integer-fetch scaling for fixed-point textures (`TextureCache::GetIntegerScaleBits`,
  per-binding scale bits, system constant `texture_integer_scale_bits[32]`
  appended at the end of the cbuffer, DXBC fetch code). Format component widths
  are a table local to the plugin so the stock `rexruntime.dll` keeps working.
- cvar `afro_int_fetch_scale` (default true): the fix, can be turned off for A/B tests.
- cvar `afro_int_fetch_log` (default false): logs each affected texture format once.
- cvar `afro_rt_log` (default false) / `afro_rt_log_max`: diagnostic log of host
  render-target sets, EDRAM ownership transfers and resolves.

Not ported: part B (gamma PWL in resolve shaders; needs shader sources + FXC)
and the Vulkan path.

## afro-edram-no-wrap.patch (our own, not upstream)
Written for this project (independent of `xenia-d119505.patch`); it modifies
BSD-3 ReXGlue code and is distributed under the same BSD 3-Clause license.
Adds cvar `afro_edram_no_wrap` (default true): on the host render target path
(RTV) a render target's estimated EDRAM range is clamped at tile 2048 instead
of wrapping round to tile 0. Without it the end-of-frame depth-only pass
(`[d0]` at tile 736, estimated 2048 tiles) takes ownership of the colour image
at tiles 0-720, and the lossy colour->depth->colour transfer blacks out the
frame when the game skips the pass that restores it (camera cuts, combat).
ROV is not affected. Logs once: `afro edram no-wrap: clamped ...`.
`--afro_edram_no_wrap=false` disables it for A/B tests.

## afro-xma-fix-log.patch (runtime: XMA audio decoder, `rexruntime.dll`)
Modifies BSD-3 ReXGlue code (Copyright (c) 2026 Tom Clay; portions Copyright
(c) 2022 Ben Vanik and Xenia project contributors) and is distributed under the
same BSD 3-Clause license. It contains code only, no game data.
- cvar `afro_xma_substream` (default true), our own fix: cinematic dialogue is
  stored as multi-stream (5.1) XMA, three interleaved stereo streams with the
  voice in the centre stream. The decoder restarted at packet 0 of every new
  input block, so streams 1-2 decoded stream 0's packets and the centre channel
  was lost (lines silent or cut off at camera cuts). The fix continues each
  stream at its next packet in the next block.
- cvar `afro_xma_fix` (default true): backport of Xenia-canary's
  `XmaContext::Work()` loop and `output_buffer_valid` handling (only invalidate
  the output buffer when it is really full, drain the current frame, stop on no
  progress). Credit: Xenia-canary project contributors.
- cvars `afro_xma_log`, `afro_xma_log_all`, `afro_xma_log_max` (default off):
  diagnostic log of XMA context state.
Set `--afro_xma_substream=false` / `--afro_xma_fix=false` for A/B tests.

## afro-xma-frameless-chain.patch (runtime: XMA audio decoder, `rexruntime.dll`)
Same license as above (BSD 3-Clause, modifies ReXGlue code; code only).
- cvar `afro_xma_frameless_chain` (default true): when a stream's next packet
  holds no frame start (the frame spans the whole packet), keep following that
  stream's own packet chain (skip counts), also into the next input block,
  instead of jumping to packet 0 of the next block, which belongs to another
  stream. Fixes cutscene lines that went silent after a camera cut and stayed
  silent (e.g. the second boss cutscene).
- `--afro_xma_log=true` also logs `afro xma ctx N chain ...` lines.

## zz-afro-renderdoc-guest-capture.patch (GPU plugin, `rexgpu-xenos.dll`)
Applied after `zz-afro-perf-log.patch`. Instrumentation only. It does not change
shading. RenderDoc's own capture ends on `Present`, and this presenter can
`Present` the same guest image again, so those captures are only
`DrawInstanced(4, 1)`. Guest draws stay in a deferred list until
`EndSubmission` replays them. If RenderDoc launched the process, creating
`afro_renderdoc_capture.request` next to `afrorecomp.exe` (or in the install
folder) captures the next guest frame: `StartFrameCapture` when that frame
opens, `EndFrameCapture` after its closing `ExecuteCommandLists`, before
`PaintAndPresent`. `--afro_renderdoc_capture=1` does the same once per process.
Default is off. Nothing is captured when RenderDoc is not attached.

## zzz-afro-quad-depth-offset.patch (GPU plugin, `rexgpu-xenos.dll`)
Same license (BSD 3-Clause). Applied last. Experimental, default `off`. Not a
console-correct fix and not a change to every draw.

`afro_quad_depth_offset` is `half` by default, or `full` or `off`. The launcher
does not show this choice. It is init-only: an explicit command-line value or
`REX_AFRO_QUAD_DEPTH_OFFSET` overrides the default for that process. `off` is
the original integer bias.

When the mode is `full` or `half`, a draw is changed only if all of these hold:
host render-target path (not ROV), not tessellated, guest primitive is a quad
list, quad lists are still expanded by the geometry shader, and the guest
constant polygon offset converts to a nonzero D3D integer bias. The rasterizer
constant `DepthBias` is then 0. `SlopeScaledDepthBias` stays. The quad geometry
shader adds `clip.z += C * clip.w`, with the same C on all four vertices.
`full` uses `bias/16777216` viewport-depth units (the exponent the integer was
sized for). `half` uses half of that. C is divided by the viewport depth range
of that draw. A zero or non-finite range uploads 0, so that draw loses the
constant as well. Zero-offset draws, including the depth-only passes that share
the shader but have bias 0, keep the original geometry shader and the original
bias. Depth-only draws that do have a nonzero constant are shifted too.

The pipeline description still stores the original integer, so it does not
collide with a real zero-bias pipeline. The geometry shader variant is chosen
when the pipeline is created. Changing the mode needs a new process.

The add happens before clipping. A vertex already within about |C| of the near
or far plane can cross it. This build does not claim that does not happen.

## zz-afro-perf-log.patch (GPU plugin, `rexgpu-xenos.dll`)
Same license (BSD 3-Clause, modifies ReXGlue code; code only). Diagnostics for
the FPS drops, all default off:
- `afro_perf_log` (false): per-second summary `afro perf 1s: ...` plus
  `afro perf slow frame N: ...` for frames longer than `afro_perf_slow_ms`
  (37): draws, copies, RT changes, EDRAM transfers, new pipelines/shaders,
  texture loads, uploads, readbacks and their GPU-sync stalls, occlusion
  queries, and time split into idle / waits / busy. Capped by `afro_perf_log_max`.
- `afro_occlusion_async` (false), experimental: occlusion queries no longer
  stall the CPU per query; results are written when the GPU submission finishes.

## zzzz-afro-button-glyphs.patch (GPU plugin and runtime)
Same license (BSD 3-Clause, modifies ReXGlue code; code only, no game art).
Applied after `zzz-afro-quad-depth-offset.patch`. Button prompts that follow
the controller.

- Runtime (`src/input/sdl/sdl_input_driver.cpp`): `afro_pad_family` records the
  family of the pad that last pressed a button or pulled a trigger (the first
  connected pad sets it before that): 1 Xbox, 2 PlayStation, 3 Nintendo,
  4 Steam (Valve vendor ID). It uses `SDL_GetGamepadType`, the type SDL meant
  for button labels.
- GPU plugin (`src/graphics/afro_glyphs.*`, texture caches): the game draws each
  prompt as its own DXT5 texture, 64x64 for A/B/X/Y and the D-pad, 64x128 for
  the triggers and 128x64 for the shoulders. When one loads, its base level is untiled and hashed (FNV-1a 64).
  Known hashes come from RenderDoc captures of the Europe disc. For a non-Xbox
  family, the loaded levels are replaced by `glyphs\<family>\<NAME>.png` next to
  the exe (fitted, centred, mipmapped and BC3-compressed when first used).
  Xbox keeps the game's icons. When the family changes, the prompt textures
  reload.
- Runtime (`src/input/mnk/mnk_input_driver.cpp`): with keyboard-as-controller
  (`mnk_mode`), the keyboard is family 5. It is set at start when no pad has
  claimed the icons, and again whenever a key bound to a pad button is pressed.
  A pad takes over when it connects first or when one of its buttons is pressed.
  Mouse buttons bound to pad buttons count as keyboard too. The default binds
  are changed for an action game: X left click (attack), Y right click,
  B E (kick), RT Q (block), LT R (focus), A Space, Back Esc (was Z/Tab),
  Start X/Enter, D-pad the arrow keys, camera the mouse or Shift+arrows (the
  upstream defaults have these two swapped). `keybind_*` still override them.
- Mouse look: upstream sent the pixels moved since the game's last poll, so
  the camera speed changed with the polling rate and small moves stayed inside
  the game's stick dead zone. The right stick now follows the mouse speed
  averaged over `afro_mouse_window_ms` (5), and any movement starts at
  `afro_mouse_deadzone` (0.55) of full deflection. `mnk_sensitivity` (2.0 here,
  1.0 upstream) scales it. The launcher's Advanced settings dialog has a slider
  for each (Mouse sensitivity, Mouse dead zone, Mouse smoothing), saved as
  `mouse_sensitivity` and `mouse_deadzone` (hundredths) and
  `mouse_smoothing_ms` in the launcher config.
- `afro_button_glyphs` (`auto`): `auto` follows the last used pad or the
  keyboard, or `xbox`, `playstation`, `nintendo`, `steam`, `keyboard`.
- The launcher's **Control** row sets these: Auto (default: `mnk_mode` on,
  icons follow the device in use), Controller (`mnk_mode` off), Keyboard
  (`mnk_mode` on, key cap icons). Auto and Keyboard also turn on `mnk_mouse`
  (the mouse moves the camera; `mnk_sensitivity` scales it). Saved as `control=` in the launcher config.
- `afro_glyph_log` (false): logs every small DXT5 texture with its hash and
  saves it as `glyph_dump\<w>x<h>_<hash>.dds` next to the exe, to find the
  prompts not identified yet.

Icon files are named by the Xbox button position the game asks for: on
Nintendo, `A.png` shows the B label that sits where Xbox A is. A missing file
keeps the game icon.

## zzzzz-afro-input-lock.patch (runtime, `rexruntime.dll`)
Same license (BSD 3-Clause, modifies ReXGlue code; code only). Applied last.
Fixes the keyboard-as-controller crash (`--mnk_mode=true`): the game closed
after 25 to 110 seconds with `0xc0000374` (heap corruption in `ntdll.dll`),
with or without the other patches.

`InputSystem` rebuilds `devices_` and `device_owners_` on every
`GetState`, `GetCapabilities`, `SetState` and `GetKeystroke`, and guest threads
call those at the same time. With no lock, two threads cleared and refilled the
same vectors of `DeviceInfo` (which hold `std::string`s). A device whose name
does not fit the small-string buffer, such as `Keyboard and Mouse`, turns every
call into heap allocations, so the race showed up quickly in mnk mode. A
`std::recursive_mutex` now guards those entry points (recursive because
`GetState` calls `GetStateForUI`). The UI thread only touches `InputSystem`
at setup and shutdown, so the lock cannot wait on it.

Tested: 3 minutes in the main menu and 2.5 minutes of play with the keyboard,
no crash (before the patch: 3 crashes in 3 runs).

## zzzzzz-afro-gpu-fast-path.patch (GPU plugin, `rexgpu-xenos.dll`)
Same license (BSD 3-Clause, modifies ReXGlue code; code only). Applied last.
Two changes to the GPU command thread (`src/graphics/command_processor.cpp`),
found by sampling that thread on the heaviest stretch of the game (the bridge
after the first level's opening cutscene, about 6,000 draws per frame):
- Register writes no longer call `GetRegisterInfo` (a large switch) on every
  write just to feed a debug log line nobody sees: about 9% of the thread.
- `WAIT_REG_MEM` (the command stream waiting on a value the game writes) polls
  with yields for up to `afro_wait_reg_spin_us` microseconds (default 2000)
  before falling back to the original whole-millisecond `Sleep`. The game's
  render thread and the GPU thread hand off through these waits several times
  per frame, and the sleeps were about 22% of the thread. `0` restores the
  original behaviour.
- Type-0 packets (the game's sequential register writes, ~17% of the thread
  with one virtual call per value) go through `WriteRegisterRangeFromRing`,
  like `SET_CONSTANT` already did: shader, fetch and bool/loop constant blocks
  are copied at once and marked dirty once; any other range still calls
  `WriteRegister` per value.

Measured on the bridge with `--afro_perf_log=true`: GPU thread busy time per
frame went from about 4.5 to 3.6–4.2 µs per draw, and the low points from
21–25 FPS to about 30 FPS.

## zzzzzzz-afro-mouse-recapture.patch (runtime, `rexruntime.dll`)
Same license (BSD 3-Clause, modifies ReXGlue code; code only). Applied last.
With keyboard and mouse on (launcher Control: Auto or Keyboard), the mouse
camera hides and locks the cursor (`src/input/mnk/mnk_input_driver.cpp`). In
fullscreen the cursor could stay on screen from the start until an alt-tab, which
releases and takes that capture again. The driver now does the same itself:
- once, about 120 input polls (some 2 seconds) after the first capture, while the
  game finishes starting up;
- when the window gains focus;
- when the window is resized (entering or leaving fullscreen);
- when the button icons switch device (`afro_pad_family` changes: keyboard to a
  pad or back).

Each time it logs `afro mnk: mouse capture taken again (startup|focus|resize|device switch)`.
The next input poll withdraws the capture if the game no longer wants the mouse.

## zzzzzzzz-afro-keyboard-glyph-binds.patch (GPU plugin, `rexgpu-xenos.dll`)
Same license (BSD 3-Clause, modifies ReXGlue code; code only). Applied last.
Keyboard button prompts (`src/graphics/afro_glyphs.cpp`) follow the key bindings.
For each prompt it reads the matching `keybind_*` setting of the runtime; when the
binding differs from the default it shows `glyphs\keyboard\key_<first key>.png`
(modifiers dropped, so `Shift+Q` shows Q) instead of the drawn default icon. The
key caps come from `tools/make_glyphs.ps1`. A missing cap keeps the default icon
and logs a warning.

## zzzzzzzzz-afro-pad-remap.patch (runtime `rexruntime.dll`, GPU plugin `rexgpu-xenos.dll`)
Same license (BSD 3-Clause, modifies ReXGlue code; code only). Applied last.
Controller button remap set by the launcher's Key bindings window. Three new runtime
settings, `afro_padmap_xbox` (also generic pads and Steam), `afro_padmap_playstation`
and `afro_padmap_nintendo`, each 16 button names (Xbox positions) giving, for
A,B,X,Y,LB,RB,LT,RT,Back,Start,LS,RS,Up,Down,Left,Right, the physical button that
drives it; empty leaves the pad as it is. The SDL driver
(`src/input/sdl/sdl_input_driver.cpp`) applies it to the state and keystrokes of each
pad by its family (a trigger driving a button counts past 30/255, a button driving a
trigger gives 0 or 255). The button prompts (`src/graphics/afro_glyphs.cpp`) show the
icon of the physical button: `glyphs\<family>\<button>.png`, with `glyphs\xbox`
used only for remapped Xbox buttons and `DPAD_UP/LEFT/RIGHT.png` for the other arms.

## zzzzzzzzzz-afro-interlude.patch (runtime, `rexruntime.dll`)
Same license (BSD 3-Clause, modifies ReXGlue code; code only). Applied last.
Two small helpers for the app's loading interlude (`app/src/frame_pacing.cpp`,
`afro_interlude_full`), declared in `include/rex/input/input_system.h`:
- `AfroNoteDialogOpen` / `AfroDialogOpenCount` / `AfroDialogOpenHash`: every voice
  line the game opens (`.xma` under `\dialog\`, ambient "noise" lines left out,
  a reopen within 0.5 s counted once), in order. `NtCreateFile`
  (`src/kernel/xboxkrnl/xboxkrnl_io.cpp`) reports them. The interlude loops its
  lines, so the first one coming round again marks one full pass.
- `AfroVoiceSilenceSeconds`: seconds since the last voice line ended, its length
  read from the XMA file under `game_data_root` (XMA2 sample rate, last seek
  entry). Some interludes (Okiku's) play their lines once and then stay quiet.
- `AfroButtonPresses`: A, B, X, Y, Start and Back presses on any pad (the keyboard
  pad included), counted in `InputSystem::GetStateForUI`, to skip the interlude.
- For the app, which looks them up with `GetProcAddress` (the setup links it
  against the prebuilt SDK, whose import library lacks patch-added functions):
  plain C exports `afro_button_presses`, `afro_dialog_open_count`,
  `afro_dialog_open_hash`, `afro_voice_silence_seconds`, and for the in-game
  options menu `afro_pad_buttons(user)` (the buttons held, read even while the
  guest's input is blocked) and `afro_ui_input_block(on)` (the guest reads a
  neutral pad while on; what is still held when it goes off stays masked).

## zzzzzzzzzzz-afro-fsr.patch (runtime, `rexruntime.dll`)
Same license (BSD 3-Clause, modifies ReXGlue code; code only). Applied last.
The Upscaling setting (launcher Settings -> Graphics, the in-game options and
RecompLauncher; `app/src/upscale.h`).
- `src/ui/CMakeLists.txt`: `REX_HAS_FIDELITYFX_SDK` is now defined for `rexui`
  without the FidelityFX SDK download (`REXGLUE_ENABLE_FIDELITYFX`, off in this
  build). In the presenter that define only gates the spatial AMD FidelityFX
  effects, FSR 1 (EASU upscaling passes, then RCAS sharpening) and CAS. They run
  from the precompiled shaders already in `src/ui/shaders/bytecode`. The temporal
  `fsr2` / `fsr3` path needs the SDK's runtime (`REX_HAS_FIDELITYFX_RUNTIME`) and
  is still not built; chosen anyway, it runs as FSR 1.
- With it come the presenter cvars `present_effect` (`bilinear`, the default and
  the original look, `cas`, `fsr`, `fsr2`, `fsr3`), `present_fsr_sharpness_reduction`
  (0 to 2 stops, 0 is the sharpest, default 0.2), `present_cas_additional_sharpness`
  (0 to 1, default 0), `present_fsr_max_upsampling_passes` (1 to 4, default 4)
  and `present_fsr_quality_mode` (temporal path only).
- Live changes: the presenter reads these once when it starts (they were
  `kRequiresRestart`). It now registers a change callback for each of them (once
  per process) and rebuilds its paint settings on the UI thread
  (`Presenter::AfroOnPaintCvarChanged` -> `ReloadGuestOutputPaintConfigFromUIThread`),
  for the newest presenter, which is tracked under a mutex and cleared when it is
  destroyed. They are `kHotReload` now. The callbacks are not in `ReXApp`
  (`src/ui/rex_app.cpp`), where upstream keeps its window cvar callbacks: the
  setup builds `ReXApp` into `afrorecomp.exe` from the prebuilt SDK, so a patch
  there would not reach the game.
- `afro.log` shows the effect in use: `afro presenter (start|change):
  present_effect=fsr fsr_sharpness_reduction=0.20 cas_additional_sharpness=0.00`.
- FSR upscales only when the output is larger than the game's picture (1280x720
  at 1x internal resolution): one EASU pass per 2x step, then RCAS. At the same
  size `fsr` sharpens with CAS instead, so `present_fsr_sharpness_reduction` has no
  effect there. CAS sharpens, or resamples up to 2x and stretches the rest bilinearly.
- The define stays private to `rexui`, as in upstream's FidelityFX build. The
  classes whose layout it changes (`Presenter`, `D3D12Presenter`) are only built
  and used inside `rexruntime.dll`; the GPU plugin and the app reach the
  presenter through exported functions.

## zzzzzzzzzzzz-afro-fxaa-live.patch (GPU plugin, `rexgpu-xenos.dll`)
Same license (BSD 3-Clause, modifies ReXGlue code; code only). Applied last.
The Anti-aliasing setting. The GPU plugin's `swap_post_effect` (`none`, `fxaa`,
`fxaa_extreme`; precompiled FXAA shaders, already in the stock plugin) runs FXAA
on the game's picture at each swap, before the presenter's upscaling. It was read
once at start-up (`kRequiresRestart`). `GraphicsSystem::SetupGuestGpu`
(`src/graphics/graphics_system.cpp`) now registers a change callback that hands
the new effect to the command processor (`SetDesiredSwapPostEffect`, which already
switches it on the GPU thread between frames), and `Shutdown` removes the callback
before the command processor goes away. The cvar is `kHotReload`. A change shows
from the next game frame, so not while the in-game options pause the game.
`afro.log` gets `afro swap_post_effect (start|change): fxaa`.

## Build
`tools\build_gpu_plugin.bat` applies every `patches\rexglue\*.patch` in name
order to `<root>\rexglue-sdk`, builds only `rexgpu-xenos.dll` and
`rexruntime.dll` and copies them next to the exe (the stock DLLs are kept as
`*.dll.stock`). Already-applied patches are detected even when later patches
touch the same lines (the whole stack is checked on a scratch git index, the
working tree is not touched) and remembered with stamp files in
`rexglue-sdk\.git\afro-patches`. `tools\build_win.bat` restores the patched
DLLs at the end, so the two scripts can be run in either order.
