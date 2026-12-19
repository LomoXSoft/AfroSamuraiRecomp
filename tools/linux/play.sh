#!/usr/bin/env bash
# The Linux archive has a native setup step and a Windows game.
set -euo pipefail
root=$(cd -- "$(dirname -- "$0")" && pwd -P)
bin="$root/game/bin"
if [[ ! -f "$bin/afrorecomp.exe" || ! -f "$root/game/gamedata/default.xex" ]]; then
  echo 'Run Easy Setup with your Afro Samurai disc first.' >&2
  exit 1
fi

# RecompLauncher sees a Linux start script, so the data path arrives in Unix form.
data=${RECOMPLAUNCHER_DATA:-"$root/recompdata"}
mkdir -p "$data" "$root/.proton"
data=$(cd -- "$data" && pwd -P)
export RECOMPLAUNCHER_DATA="Z:${data//\//\\}"
export RECOMPLAUNCHER=1
cd "$bin"
if command -v umu-run >/dev/null; then
  export WINEPREFIX="$root/.proton/pfx" GAMEID=umu-default
  exec umu-run "$bin/afrorecomp.exe" "$@"
fi

# SteamOS normally has Proton already. Also support GE-Proton installed by
# RecompLauncher, a Flatpak Steam library, or an explicit Proton location.
shopt -s nullglob
for steam in "${STEAM_COMPAT_CLIENT_INSTALL_PATH:-$HOME/.local/share/Steam}" \
             "$HOME/.steam/root" "$HOME/.steam/steam" "$HOME/.var/app/com.valvesoftware.Steam/data/Steam"; do
  runner="${PROTONPATH:-}/proton"
  if [[ ! -x "$runner" || "$runner" == /proton ]]; then
    candidates=("$steam"/steamapps/common/*Proton*/proton "$steam"/compatibilitytools.d/*Proton*/proton)
    (( ${#candidates[@]} )) || continue
    runner=$(printf '%s\n' "${candidates[@]}" | sort -V | tail -1)
  fi
  [[ -x "$runner" ]] || continue
  export STEAM_COMPAT_CLIENT_INSTALL_PATH="$steam" STEAM_COMPAT_DATA_PATH="$root/.proton"
  exec "$runner" run "$bin/afrorecomp.exe" "$@"
done
echo 'Install Proton in Steam or GE-Proton in RecompLauncher settings, then press Play again.' >&2
exit 1
