#!/usr/bin/env bash
# Start WolfCore Engine. This file only calls ./wolfcore, the way Source games use a .sh next to their binary.
exec "$(cd "$(dirname "$(readlink -f "$0")")" && pwd)/wolfcore" "$@"
