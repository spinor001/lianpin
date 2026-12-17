"""Fetch the public Rime Ice extension and build a local libime dictionary."""
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
from tempfile import TemporaryDirectory
import urllib.request


METADATA = "https://api.github.com/repos/iDvel/rime-ice/contents/cn_dicts/ext.dict.yaml?ref=main"
SOURCE = "https://raw.githubusercontent.com/iDvel/rime-ice/main/cn_dicts/ext.dict.yaml"
MIN_ENTRIES = 100_000
MAX_BYTES = 32 * 1024 * 1024
WORD = re.compile(r"[一-鿿]{3,16}")
PINYIN = re.compile(r"[a-z]{1,6}(?: [a-z]{1,6}){2,15}")


def fetch(url, limit):
    request = urllib.request.Request(url, headers={"User-Agent": "Lianpin-Dictionary/1"})
    with urllib.request.urlopen(request, timeout=45) as response:
        data = response.read(limit + 1)
    if len(data) > limit:
        raise ValueError("下载文件过大")
    return data


def compile_dictionary(data, directory):
    # Only parse plain TSV word rows. Do not interpret YAML or external commands.
    source = directory / "words.txt"
    binary = directory / "extra.dict"
    checked = directory / "check.txt"
    count = 0
    with source.open("w", encoding="utf-8") as output:
        for row in data.decode("utf-8").splitlines():
            fields = row.split("\t")
            if len(fields) < 2:
                continue
            word, pinyin = fields[:2]
            if not WORD.fullmatch(word) or not PINYIN.fullmatch(pinyin):
                continue
            if len(word) != 1 + pinyin.count(" "):
                continue
            output.write(word + " " + pinyin.replace(" ", "'") + " 0\n")
            count += 1
    if count < MIN_ENTRIES:
        raise ValueError(f"有效词条过少 ({count})")
    subprocess.run(["libime_pinyindict", source, binary], check=True, timeout=90)
    subprocess.run(["libime_pinyindict", "-d", binary, checked], check=True, timeout=60)
    with checked.open("rb") as result:
        verified = sum(1 for _ in result)
    if verified < MIN_ENTRIES or verified < count * 0.98:
        raise ValueError(f"词库回读失败 ({verified}/{count})")
    return binary, verified


def update(directory):
    directory.mkdir(mode=0o700, parents=True, exist_ok=True)
    target = directory / "extra.dict"
    stamp = directory / "extra.version"
    info = json.loads(fetch(METADATA, 65536))
    size, revision = info["size"], info["sha"]
    if not 0 < size <= MAX_BYTES or not re.fullmatch("[a-f0-9]{40}", revision):
        raise ValueError("上游词库元数据无效")
    if target.is_file() and stamp.is_file():
        local = hashlib.sha256(target.read_bytes()).hexdigest()
        if stamp.read_bytes() == f"{revision} {local}\n".encode():
            print(f"扩展词库已是最新版本 ({revision[:10]})")
            return

    data = fetch(SOURCE, size)
    # Match the Git blob ID from the metadata request, including the Git header.
    blob = hashlib.sha1(b"blob %d\0" % len(data) + data).hexdigest()
    if len(data) != size or blob != revision:
        raise ValueError("词库内容与上游版本不匹配")
    with TemporaryDirectory(dir=directory) as temp:
        binary, count = compile_dictionary(data, Path(temp))
        digest = hashlib.sha256(binary.read_bytes()).hexdigest()
        version = Path(temp) / "extra.version"
        version.write_text(f"{revision} {digest}\n", encoding="ascii")
        # Atomic rename on the same filesystem. No Fcitx restart or DBus needed.
        binary.replace(target)
        version.replace(stamp)
    print(f"联拼词库已更新，共 {count} 条 ({revision[:10]})。下次激活联拼时生效。")


if __name__ == "__main__":
    os.umask(0o077)
    try:
        data_home = Path(os.getenv("XDG_DATA_HOME") or Path.home() / ".local/share")
        update(data_home / "lianpin")
    except (OSError, ValueError, KeyError, TypeError, subprocess.SubprocessError) as exc:
        sys.exit(f"联拼词库更新失败，继续使用本地词库。{exc}")
