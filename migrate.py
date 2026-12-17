"""Import legacy Fcitx5 Pinyin counts locally. Never print dictionary entries."""
import argparse
from collections import Counter, defaultdict
import os
from pathlib import Path
import re
import subprocess
from tempfile import TemporaryDirectory


def aggregate(system, user, history):
    readings = defaultdict(set)
    custom = defaultdict(set)
    for rows, index in ((system, readings), (user, custom)):
        for line in rows:
            word, spelling, _ = line.split()
            code = spelling.replace("'", "").lower()
            if re.fullmatch(r"[a-z]{1,64}", code):
                index[word].add(code)

    def valid(word):
        return re.fullmatch("[\u3400-\u9fff]{1,16}", word)

    words, pairs = Counter(), Counter()
    for line in history:
        previous = None
        for word in line.split():
            if not valid(word):
                previous = None
                continue
            words[word] += 1
            if previous and previous != word:
                pairs["@" + previous, word] += 1
            previous = word

    for word in custom:
        if valid(word):
            words.setdefault(word, 1)
    for word, count in words.items():
        codes = custom.get(word) or readings[word]
        # Do not guess a pronunciation from unannotated history.
        code = next(iter(codes)) if len(codes) == 1 else "?"
        pairs[code, word] = count
    return pairs


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--extra-words", type=Path, help="附加的本机词表，每行一个中文词")
    args = parser.parse_args()
    os.umask(0o077)
    data = Path(os.getenv("XDG_DATA_HOME") or Path.home() / ".local/share")
    old, target = data / "fcitx5/pinyin", data / "lianpin"
    target.mkdir(exist_ok=True)
    with TemporaryDirectory(dir=target) as tmp:
        def decode(name, source):
            dest = Path(tmp) / name
            command = ["libime_history"] if name == "history" else ["libime_pinyindict", "-d"]
            subprocess.run([*command, source, dest], check=True, stdout=subprocess.DEVNULL,
                           stderr=subprocess.DEVNULL)
            return dest.read_text(encoding="utf8").splitlines()

        history = decode("history", old / "user.history")
        if args.extra_words:
            for line in args.extra_words.read_text(encoding="utf8").splitlines():
                if re.fullmatch("[㐀-鿿]{1,16}", line):
                    history.append(line)
        rows = aggregate(decode("system", "/usr/share/libime/sc.dict"),
                         decode("user", old / "user.dict"),
                         history)
        if not rows:
            raise SystemExit("未找到可迁移的中文词条")
        output = Path(tmp) / "imported.tsv"
        with output.open("x", encoding="utf8") as stream:
            for (code, word), count in sorted(rows.items()):
                stream.write(f"{code}\t{word}\t{count}\n")
        output.replace(target / output.name)
        print("拼音词条", sum(k.isalpha() for k, w in rows),
              "未确定读音", sum(k == "?" for k, w in rows),
              "上下文词对", sum(k.startswith("@") for k, w in rows))


if __name__ == "__main__":
    main()
