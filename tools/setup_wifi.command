#!/bin/zsh

export PATH="/opt/homebrew/bin:/usr/local/bin:$PATH"
cd -- "$(dirname -- "$0")/.." || exit 1
python3 tools/configure_wifi.py "$@"
result=$?
printf '\nPress Return to close this window.\n'
read -r
exit "$result"
