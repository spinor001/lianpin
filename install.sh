#!/bin/bash
set -eu
cd "$(dirname "$0")"
cfg="$HOME/.config/fcitx5"
saved="$HOME/.local/state/lianpin/original"
data="$HOME/.local/share/fcitx5"
lib="$HOME/.local/lib/lianpin"
mkdir -p "$data/addon" "$data/inputmethod" "$lib" "$saved"
test -s build/liblianpin.so
test -s "$cfg/config"
test -s "$cfg/profile"
cp -n "$cfg/config" "$cfg/profile" "$saved/"
install -m755 build/liblianpin.so "$lib/new.so"
mv "$lib/new.so" "$lib/liblianpin.so"
sed "s|@LIB@|$lib/liblianpin|" addon.conf > "$data/addon/lianpin.conf"
install -m644 inputmethod.conf "$data/inputmethod/lianpin.conf"
fcitx5-remote -e || true
sleep 1
trap 'bash restore.sh' ERR
install -m600 profile "$cfg/profile"
sed -i 's/^ActiveByDefault=False/ActiveByDefault=True/' "$cfg/config"
fcitx5 -rd </dev/null >/dev/null 2>&1
sleep 1
fcitx5-remote -m lianpin | grep -x lianpin
