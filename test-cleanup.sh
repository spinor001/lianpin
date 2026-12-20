#!/bin/bash
# Test only simulated plans. Do not call apt or alter desktop settings.
set -euo pipefail
cd "$(dirname "$0")"
source ./remove-other-imes.sh
remove=(ibus fcitx5-pinyin)
apt-get() {
    [[ "$*" == '-s --no-auto-remove remove ibus fcitx5-pinyin' ]] || exit 2
    printf '%s\n' "$fixture"
}
fixture=$'Remv fcitx5-pinyin [5.0]\nRemv ibus [1.5]'
check_plan >/dev/null
for extra in 'Remv gnome-shell [42]' 'Remv libime-data [1]' 'Inst unexpected [1]'; do
    if (fixture+=$'\n'"$extra"; check_plan) >/dev/null 2>&1; then
        echo "Unexpected plan allowed: $extra" >&2
        exit 1
    fi
done
if (fixture='Remv ibus [1]'; check_plan) >/dev/null 2>&1; then exit 1; fi
echo 'Cleanup plan tests PASS'

# Substitute both the home directory and every desktop/package operation.
if [[ $EUID != 0 && $(. /etc/os-release; echo "$ID-$VERSION_ID") =~ ^ubuntu-(22[.]04|26[.]10)$ ]]; then
    sandbox=$(mktemp -d)
    export HOME=$sandbox
    state="$sandbox/state"
    cfg="$sandbox/profile"
    icon="$sandbox/lianpin.conf"
    echo previous-profile > "$cfg"
    echo previous-icon > "$icon"
    installed() { [[ $1 == ibus || $1 == fcitx5-pinyin || " ${keep[*]} " == *" $1 "* ]]; }
    sudo() { echo "$*" >> "$sandbox/commands"; }
    gsettings() { if [[ $1 == get ]]; then echo "[]"; fi; }
    fcitx5-remote() { case "$1" in -m) echo lianpin;; -q) echo Default;; esac; }
    fcitx5() { :; }
    sleep() { :; }
    main --preview > /dev/null
    test ! -e "$sandbox/commands"
    main --apply <<< YES > /dev/null
    cmp profile "$cfg"
    cmp inputmethod.conf "$icon"
    grep -Fxq 'apt-get --no-auto-remove remove ibus fcitx5-pinyin' "$sandbox/commands"
    saved=("$state"/cleanup.*)
    main --restore "${saved[0]##*/}" > /dev/null
    grep -Fxq 'apt-get --no-remove install ibus fcitx5-pinyin' "$sandbox/commands"
    grep -Fxq previous-profile "$cfg"
    grep -Fxq previous-icon "$icon"
    echo 'Simulated cleanup and restore PASS'
fi
