#!/bin/bash
# macOS: double-click (the first time: right click, Open). Asks for your files, then builds; the window shows the progress.
cd "$(dirname "$0")" && ./build_switch.sh
echo; read -n 1 -s -r -p "Press any key to close."
