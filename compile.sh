#!/bin/bash
set -eu
cd "$(dirname "$0")"
mkdir -p build
if [ ! -f build/usr/include/LibIME/libime/pinyin/pinyinime.h ]; then
    (cd build
     apt-get --print-uris download libfcitx5core-dev libfcitx5config-dev libfcitx5utils-dev libimepinyin-dev libimecore-dev > list
     python3 ../download.py)
fi
bash build.sh -shared lianpin.cpp lexicon.cpp mixed.cpp -o build/liblianpin.so -Wl,-z,defs
