# RecompLauncher on Linux and SteamOS

Build a private test archive from a committed revision at the repository root.

```sh
python3 tools/linux/make_release_assets.py --launcher-only --ref HEAD --out out
python3 checks/test_linux_launcher.py out/AfroSamuraiRecomp-v*-Linux-Proton.tar.gz
```

For a release, the existing `--ref v<version> --out out` command produces the
standalone source tarball, its matching desktop installer and the launcher
archive, `AfroSamuraiRecomp-v<version>-Linux-Proton.tar.gz` (`Linux-x64` up to v0.4.2).
The name says Proton because the game inside is the Windows one. The RecompLauncher store
only lists native Linux builds, so it doesn't offer this archive. Players add it
with **Add a build** (see the [player instructions](../../README.md#linux-and-steam-deck-easy-setup-experimental)).
Keep `afrorecomp-linux-src-*.tar.gz` for the desktop installer. The launcher
archive is a Linux setup and launch wrapper for the Windows game.

The launcher selects programs for the downloaded build. Keep the executable
Linux scripts at the root of their own archive. The Windows ZIP stays separate.
The Linux manifest inherits the same disc checks, license, options, settings
and save paths. Its setup script takes one optional `--game=<path>` argument
so the launcher can omit the original disc during updates. The license flag
comes only from the required checkbox.

The source is in `src`. The build cache in `.afro-build` is separate from
the published `game/bin` and `game/gamedata`. The build ID, copy identity
and three required output files decide whether to reuse the installation.
A changed disc is staged before the build and swapped in with the new game
only after compilation succeeds. The launch script translates the data path
for Proton's Z drive. Without umu-run it searches Steam's default locations
and compatibilitytools.d. Set `PROTONPATH` to a custom Proton directory.

The automated test substitutes a compiler and a Proton runner in a temporary
copy. Before publishing a new archive, test a real local build on SteamOS
with a retail disc. Check Play, a settings change and save restore, then
rebuild with the original disc disconnected. The store entry uses the
Windows ZIP, so check the launcher health report for it too.
