#!/usr/bin/env bash
# Start WolfCore Engine. This file only calls ./WolfCore-Engine, the way Source games use a .sh next to their program.
exec "$(cd "$(dirname "$(readlink -f "$0")")" && pwd)/WolfCore-Engine" "$@"
