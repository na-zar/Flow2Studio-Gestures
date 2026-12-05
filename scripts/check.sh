#!/bin/sh
# Bounded, hardware-free checks. No app launch, firmware build, or downloads.
set -eu
studio_root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
exec python3 "$studio_root/scripts/check.py" "$@"
