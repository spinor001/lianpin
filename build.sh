#!/bin/bash
set -eu
cd "$(dirname "$0")"
inc=build/usr/include
g++ -std=c++17 -Wall -O2 -fPIC -I"$inc"/LibIME -I"$inc"/Fcitx5/Core -I"$inc"/Fcitx5/Utils -I"$inc"/Fcitx5/Config "$@" -l:libIMEPinyin.so.0 -l:libIMECore.so.0 -l:libFcitx5Core.so.7 -l:libFcitx5Config.so.6 -l:libFcitx5Utils.so.2
