#!/bin/bash
set -eu
cfg="$HOME/.config/fcitx5"
saved="$HOME/.local/state/lianpin/original"
test -s "$saved/profile" && test -s "$saved/config" || exit 1
if systemctl --user is-enabled --quiet lianpin-dictionary.timer 2>/dev/null; then
    systemctl --user disable --now lianpin-dictionary.timer
fi
fcitx5-remote -e || true
sleep 1
install -m 600 "$saved/profile" "$cfg/profile"
install -m 600 "$saved/config" "$cfg/config"
for kind in addon inputmethod; do
    conf="$HOME/.local/share/fcitx5/$kind/lianpin.conf"
    if [ -f "$conf" ]; then mv --backup=numbered "$conf" "$saved/$kind.disabled"; fi
done
fcitx5 -rd </dev/null >/dev/null 2>&1
