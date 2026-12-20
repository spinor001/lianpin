#!/bin/bash
set -eu
cd "$(dirname "$0")"
if [[ $# -gt 1 || ( $# == 1 && $1 != --keep-pinyin ) ]]; then
    echo '用法：bash install.sh [--keep-pinyin]' >&2
    exit 1
fi
if [[ ${1-} == --keep-pinyin ]]; then
    test -f /usr/share/fcitx5/inputmethod/pinyin.conf
fi
cfg="$HOME/.config/fcitx5"
saved="$HOME/.local/state/lianpin/original"
data="$HOME/.local/share/fcitx5"
lib="$HOME/.local/lib/lianpin"
mkdir -p "$data/addon" "$data/inputmethod" "$lib" "$saved"
test -s build/liblianpin.so
test -s "$cfg/config"
test -s "$cfg/profile"
cp -n "$cfg/config" "$cfg/profile" "$saved/"
mkdir -p "$HOME/.config/lianpin"
if [[ ! -e "$HOME/.config/lianpin/phrases.txt" ]]; then
    install -m600 phrases.txt "$HOME/.config/lianpin/phrases.txt"
fi
install -m755 build/liblianpin.so "$lib/new.so"
mv "$lib/new.so" "$lib/liblianpin.so"
sed "s|@LIB@|$lib/liblianpin|" addon.conf > "$data/addon/lianpin.conf"
install -m644 inputmethod.conf "$data/inputmethod/lianpin.conf"
fcitx5-remote -e || true
sleep 1
trap 'bash restore.sh' ERR
install -m600 profile "$cfg/profile"
if [[ ${1-} == --keep-pinyin ]]; then
    # Keep Shift as an English/Chinese toggle. Ctrl+Shift still cycles engines.
    sed -i '/^\[GroupOrder\]/i [Groups/0/Items/2]\nName=pinyin\nLayout=\n' "$cfg/profile"
    sed -i -E 's/^# \[Hotkey\]$/[Hotkey]/;s/^(# )?EnumerateWithTriggerKeys=True/EnumerateWithTriggerKeys=False/' "$cfg/config"
fi
sed -i -E 's/^# \[Behavior\]$/[Behavior]/;s/^(# )?ActiveByDefault=False/ActiveByDefault=True/' "$cfg/config"
fcitx5 -rd </dev/null >/dev/null 2>&1
sleep 1
fcitx5-remote -m lianpin | grep -x lianpin
