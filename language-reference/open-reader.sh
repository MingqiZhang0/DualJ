#!/usr/bin/env sh
cd "$(dirname "$0")" || exit 1
xdg-open index.html >/dev/null 2>&1 &
