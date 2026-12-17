#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
if (( EUID == 0 )); then
    echo '请用当前桌面账户运行，无需 sudo。' >&2
    exit 1
fi
command -v libime_pinyindict >/dev/null || {
    echo '请先安装 libime-bin。' >&2
    exit 1
}
units="${XDG_CONFIG_HOME:-$HOME/.config}/systemd/user"
lib="$HOME/.local/lib/lianpin"
mkdir -p "$units" "$lib"
install -m644 update_dictionary.py "$lib/update_dictionary.py"
install -m644 lianpin-dictionary.service lianpin-dictionary.timer "$units/"
systemctl --user daemon-reload
systemctl --user enable --now lianpin-dictionary.timer
systemctl --user start lianpin-dictionary.service
systemctl --user list-timers lianpin-dictionary.timer --no-pager
