#!/usr/bin/env bash
# Final Fantasy XIII-2 for the Switch: the builder for Linux and macOS (tools/gh/build_switch.py says what it does).
#   ./build_switch.sh                                       asks for your files
#   ./build_switch.sh --iso GAME.iso --update tu0000000b_00000000 [--dlc FOLDER] [--sd-card PATH]        ./build_switch.sh --help
# The tools (a Python, the shader translators, CMake; no game data) come from this project's releases once, into .tools/host.
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")"
case "$(uname -s)" in Darwin) OS=macos ;; Linux) OS=linux ;; *) echo "This is the builder for Linux and macOS. On Windows: FFXIII-2-NX Builder.bat" >&2; exit 1 ;; esac
case "$(uname -m)" in arm64|aarch64) CPU=arm64 ;; x86_64|amd64) CPU=x64 ;; *) CPU="$(uname -m)" ;; esac
LIST=tools/gh/host_tools.txt   # "<system> <SHA-256> <address>" a line
HOST=.tools/host
read -r _ SHA URL < <(grep "^$OS-$CPU " "$LIST" || echo "- - -")
if [ -x "$HOST/python/bin/python3" ] && { [ "$(cat "$HOST/.sha256" 2>/dev/null)" = "$SHA" ] || [ ! -e "$HOST/.sha256" ]; }; then
    :   # there already (without .sha256: your own build of them)
elif [ "$SHA" = - ]; then
    echo "No finished tools for $OS-$CPU. Make them once with: tools/gh/build_host_tools.sh (needs clang 19+, CMake, Ninja, Python 3)" >&2
    exit 1
else
    echo "== tools: $URL"
    mkdir -p .tools
    curl -fL --retry 3 --progress-bar -o .tools/host.tar.gz "$URL"
    GOT="$({ shasum -a 256 .tools/host.tar.gz 2>/dev/null || sha256sum .tools/host.tar.gz; } | cut -d' ' -f1)"
    if [ "$GOT" != "$SHA" ]; then echo "!! the download is damaged (SHA-256 $GOT, not $SHA): run this again" >&2; rm -f .tools/host.tar.gz; exit 1; fi
    rm -rf "$HOST" && mkdir -p "$HOST"
    tar -xzf .tools/host.tar.gz -C "$HOST"
    echo "$SHA" > "$HOST/.sha256"
    rm -f .tools/host.tar.gz
fi
exec "$HOST/python/bin/python3" tools/gh/build_switch.py "$@"
