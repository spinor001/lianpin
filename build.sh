#!/bin/bash
set -eu
cd "$(dirname "$0")"
inc=build/usr/include
standard=c++20
if [[ $(. /etc/os-release; echo "$ID-$VERSION_ID") == ubuntu-22.04 ]]; then
    standard=c++17
fi
g++ -std="$standard" -Wall -O2 -fPIC -I"$inc"/LibIME -I"$inc"/Fcitx5/Core -I"$inc"/Fcitx5/Utils -I"$inc"/Fcitx5/Config "$@" -l:libIMEPinyin.so.0 -l:libIMECore.so.0 -l:libFcitx5Core.so.7 -l:libFcitx5Config.so.6 -l:libFcitx5Utils.so.2
