#!/usr/bin/env fish
set -l root (realpath (dirname (status filename))/..)
cd "$root"; or exit 1
set -l idf "$HOME/esp/esp-idf-v5.4.5"
if set -q IDF_PATH
    set idf "$IDF_PATH"
end
source "$idf/export.fish"; or exit 1
set -l action build
if test (count $argv) -gt 0
    set action $argv[1]
end
set -l port /dev/ttyUSB0
if test (count $argv) -gt 1
    set port $argv[2]
end
switch $action
    case setup
        echo "ESP-IDF disponível em $idf"
    case build
        idf.py build
    case size
        idf.py size
    case flash
        idf.py -p "$port" -b 115200 flash
    case monitor
        idf.py -p "$port" -b 115200 monitor
    case flash-monitor
        idf.py -p "$port" -b 115200 flash monitor
    case '*'
        echo "Uso: dev.fish setup|build|size|flash|monitor|flash-monitor [porta]" >&2
        exit 2
end
