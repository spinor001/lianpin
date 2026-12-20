#!/usr/bin/env bash
# Ubuntu 22.04 or 26.10 / GNOME / Fcitx5. Run from the desktop as the login user.
set -euo pipefail
cd "$(dirname "$0")"
umask 077
targets=(ibus ibus-libpinyin ibus-table-wubi ibus-table fcitx5-chinese-addons
         fcitx5-pinyin fcitx5-table fcitx5-module-pinyinhelper)
if [[ $(. /etc/os-release; echo "$ID-$VERSION_ID") == ubuntu-26.10 ]]; then
    targets+=(ibus-chewing ibus-m17n ibus-libpinyin-common ibus-table-cangjie
              ibus-table-cangjie-big ibus-table-cangjie3 ibus-table-cangjie5
              ibus-table-quick-classic fcitx5-module-cloudpinyin fcitx5-pinyin-gui)
fi
keep=(fcitx5 libime-data libime-data-language-model libimecore0 libimepinyin0)
cfg="$HOME/.config/fcitx5/profile"
icon="$HOME/.local/share/fcitx5/inputmethod/lianpin.conf"
state="$HOME/.local/state/lianpin"
schema=org.gnome.desktop.input-sources
die() { echo "$*" >&2; exit 1; }
installed() {
    [[ $(dpkg-query -W -f='${db:Status-Status}' "$1" 2>/dev/null) == installed ]]
}
check_plan() {
    local plan
    plan=$(LC_ALL=C apt-get -s --no-auto-remove remove "${remove[@]}") || return 1
    printf '%s\n' "$plan" | awk '/^(Remv|Inst|Purg) /'
    # Compare every proposed change, including removals pulled in by dependencies.
    diff -u <(printf 'Remv %s\n' "${remove[@]}" | sort) \
        <(awk '/^(Remv|Inst|Purg) /{print $1,$2}' <<<"$plan" | sort) ||
        die 'APT 计划与指定清单不同，停止操作。'
}
stop_fcitx() {
    fcitx5-remote -e || true
    sleep 1
    trap 'fcitx5 -rd </dev/null >/dev/null 2>&1 || true' ERR
}
restart_fcitx() {
    trap - ERR
    fcitx5 -rd </dev/null >/dev/null 2>&1
    sleep 1
    fcitx5-remote -m lianpin | grep -qx lianpin || die '请检查 Fcitx5 是否加载了联拼。'
}
main() {
    local mode=${1:---preview} backup pkg key
    local -a remove=()
    [[ $EUID != 0 ]] || die '请以桌面用户运行，不要给整个脚本加 sudo。'
    [[ $(. /etc/os-release; echo "$ID-$VERSION_ID")  =~ ^ubuntu-(22[.]04|26[.]10)$ ]] ||
        die '仅支持 Ubuntu 22.04 和 26.10。'
    if [[ $mode == --restore && $# == 2 ]]; then
        [[ $2 =~ ^cleanup\.[a-zA-Z0-9]+$ ]] || die '请提供备份名称。'
        backup="$state/$2"
        for key in packages profile lianpin.conf sources mru-sources; do
            [[ -s "$backup/$key" ]] || die "备份缺少 $key"
        done
        # Never pass arbitrary backup contents to sudo.
        for pkg in "${targets[@]}"; do
            if grep -Fxq "$pkg" "$backup/packages"; then remove+=("$pkg"); fi
        done
        (( ${#remove[@]} )) || die '没有可恢复的软件包。'
        sudo apt-get --no-remove install "${remove[@]}"
        stop_fcitx
        install -m600 "$backup/profile" "$cfg"
        install -m644 "$backup/lianpin.conf" "$icon"
        for key in sources mru-sources; do
            gsettings set "$schema" "$key" "$(cat "$backup/$key")"
        done
        restart_fcitx
        echo '已恢复清理前的软件包和输入源。'
        return
    fi
    [[ $# -le 1 && ( $mode == --apply || $mode == --preview ) ]] ||
        die '用法：bash remove-other-imes.sh [--preview | --apply | --restore cleanup.备份编号]'
    for pkg in "${targets[@]}"; do
        if installed "$pkg"; then remove+=("$pkg"); fi
    done
    if (( ! ${#remove[@]} )); then echo '清单中的旧输入法均已卸载，无需操作。'; return; fi
    echo '将保留联拼和美式英文键盘。以下卸载会影响整台电脑的所有账户。'
    check_plan
    if [[ $mode == --preview ]]; then echo '仅预览，未修改系统。'; return; fi
    for pkg in "${keep[@]}"; do installed "$pkg" || die "缺少依赖 $pkg"; done
    [[ -s $cfg && -s $icon && -s profile && -s inputmethod.conf ]] || die '请先安装联拼。'
    fcitx5-remote -m lianpin | grep -qx lianpin || die '联拼不可用。'
    [[ $(fcitx5-remote -q) == Default ]] || die '本脚本仅用于默认输入法组。'
    echo '将重设当前用户的 Fcitx5 输入法组及 GNOME 键盘布局，重启输入法。'
    read -rp '已确认联拼可输入中文且其他账户不需要旧输入法？输入 YES 继续：' answer
    [[ $answer == YES ]] || die '已取消。'
    mkdir -p "$state"
    backup=$(mktemp -d "$state/cleanup.XXXXXXXX")
    cp "$cfg" "$icon" "$backup/"
    printf '%s\n' "${remove[@]}" > "$backup/packages"
    for key in sources mru-sources; do
        gsettings get "$schema" "$key" > "$backup/$key"
    done
    echo "恢复命令：bash remove-other-imes.sh --restore ${backup##*/}"
    sudo -v
    check_plan
    sudo apt-mark manual "${keep[@]}"
    sudo apt-get --no-auto-remove remove "${remove[@]}"
    stop_fcitx
    install -m600 profile "$cfg"
    install -m644 inputmethod.conf "$icon"
    for key in sources mru-sources; do
        gsettings set "$schema" "$key" "[('xkb', 'us')]"
    done
    restart_fcitx
    echo '完成。请测试中文输入和左 Shift 英文切换。'
}
if [[ ${BASH_SOURCE[0]} == "$0" ]]; then main "$@"; fi
