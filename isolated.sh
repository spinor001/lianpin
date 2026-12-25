#!/bin/bash
set -eu
cd "$(dirname "$0")"
exec dbus-run-session -- bash -eu <<'ISOLATED'
unset DISPLAY WAYLAND_DISPLAY
tmp=$(mktemp -d "$PWD/build/isolated.XXXXXXXX")
pid=
stop() {
    if [[ -n "$pid" ]]; then
        fcitx5-remote -e 2>/dev/null || kill "$pid" 2>/dev/null || true
        wait "$pid" || true
        pid=
    fi
}
trap 'stop; rm -rf -- "$tmp"' EXIT
export XDG_DATA_HOME="$tmp/data" XDG_CONFIG_HOME="$tmp/config" XDG_CACHE_HOME="$tmp/cache"
mkdir -p "$XDG_DATA_HOME"/fcitx5/{addon,inputmethod} "$XDG_CONFIG_HOME"/{fcitx5,lianpin}
sed "s|@LIB@|$PWD/build/liblianpin|" addon.conf > "$XDG_DATA_HOME/fcitx5/addon/lianpin.conf"
cp inputmethod.conf "$XDG_DATA_HOME/fcitx5/inputmethod/lianpin.conf"
cp profile "$XDG_CONFIG_HOME/fcitx5/profile"
cp phrases.txt "$XDG_CONFIG_HOME/lianpin/"
sed "s/^ActiveByDefault=False/ActiveByDefault=True/" "$HOME/.config/fcitx5/config" > "$XDG_CONFIG_HOME/fcitx5/config"
mkdir -p "$XDG_DATA_HOME/lianpin"
python3 - <<'PYTEST'
from migrate import aggregate
from pathlib import Path
import os
rows = aggregate(["行 xing 0", "行 hang 0"], ["测试导入 ce'shi'dao'ru 0", "册式 ce'shi 0"],
                 ["测试导入 成功", "测试导入 成功", "行", "行 123 行"])
assert rows == {("ceshi","册式"):1, ("ceshidaoru","测试导入"):2, ("?","成功"):2, ("?","行"):3,
                ("@测试导入","成功"):2}
target = Path(os.environ["XDG_DATA_HOME"]) / "lianpin/imported.tsv"
target.write_text("".join(f"{k}\t{w}\t{n}\n" for (k,w),n in rows.items()))
PYTEST
if [[ ${LIANPIN_TEST_PACK:-} == fixture ]]; then
    echo "星屿联拼词库 xing'yu'lian'pin'ci'ku 0" > "$tmp/fixture.txt"
    libime_pinyindict "$tmp/fixture.txt" "$XDG_DATA_HOME/lianpin/packs.dict"
elif [[ -n ${LIANPIN_TEST_PACK:-} ]]; then
    cp -- "$LIANPIN_TEST_PACK" "$XDG_DATA_HOME/lianpin/packs.dict"
fi
for stage in first restart; do
    fcitx5 -D --disable=all --enable=keyboard,dbus,dbusfrontend,lianpin >"build/test-$stage.log" 2>&1 &
    pid=$!
    gdbus wait --session --timeout 8 org.fcitx.Fcitx5
    kill -0 "$pid"
    /usr/bin/python3 test.py "$stage"
    stop
done
ISOLATED
