#!/bin/bash
set -eu
cd "$(dirname "$0")"
unset DISPLAY WAYLAND_DISPLAY
mkdir -p build/test/{data/fcitx5/{addon,inputmethod},config/fcitx5}
export XDG_DATA_HOME=$PWD/build/test/data XDG_CONFIG_HOME=$PWD/build/test/config
sed "s|@LIB@|$PWD/build/liblianpin|" addon.conf > "$XDG_DATA_HOME/fcitx5/addon/lianpin.conf"
cp inputmethod.conf "$XDG_DATA_HOME/fcitx5/inputmethod/lianpin.conf"
cp profile "$XDG_CONFIG_HOME/fcitx5/profile"
sed "s/^ActiveByDefault=False/ActiveByDefault=True/" "$HOME/.config/fcitx5/config" > "$XDG_CONFIG_HOME/fcitx5/config"
fcitx5 -D --disable=all --enable=keyboard,dbus,dbusfrontend,lianpin,pinyin,punctuation >build/test.log 2>&1 &
pid=$!
trap 'kill "$pid" 2>/dev/null || true' EXIT
sleep .4
kill -0 "$pid"
/usr/bin/python3 test.py
