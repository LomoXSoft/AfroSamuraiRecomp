#!/usr/bin/env bash
set -eu
cd -- "$(dirname -- "$0")"
if ! command -v python3 >/dev/null; then
  echo 'Install Python 3.9 or newer, then run Easy Setup again.' >&2
  exit 1
fi
exec python3 -B src/tools/linux/prepare.py "$@"
