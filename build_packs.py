"""Build optional, offline libime dictionaries. Never read personal input records."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import csv
import hashlib
import heapq
import io
import json
import math
import os
from pathlib import Path
import re
import subprocess
import sys
import zlib
from tempfile import TemporaryDirectory
from urllib.parse import quote
from urllib.request import urlopen

ROOT = Path(__file__).resolve().parent
CACHE = ROOT / 'build/sources'
SYSTEM = '/usr/share/libime/sc.dict'
# Limit per file, then maximum score adjustment (log scale, never positive).
CORE = {'zi': (8000, -0.5), 'jichu': (260000, 0), 'duoyin': (5000, -0.2),
        'diming': (30000, -0.35), 'mingren': (15000, -0.4), 'yiren': (5000, -0.6)}
SPECIAL = {'huaxue', 'yaopin', 'yixue', 'wuzhong', 'fangyan', 'shici'}
THU = {'IT', 'chengyu', 'caijing', 'law'}
WORD = re.compile(r'[\u3400-\u9fff]{1,16}')
TONES = str.maketrans('āáǎàēéěèīíǐìōóǒòūúǔùüǖǘǚǜ', 'aaaaeeeeiiiioooouuuuvvvvv')


def categories(options):
    result = {'wanxiang': dict(CORE)}
    if options.special:
        result['wanxiang'].update({k: (10000, -0.8) for k in SPECIAL})
    if not options.core_only:
        names = THU | ({'animal', 'car', 'diming', 'food', 'medical', 'lishimingren'}
                       if options.special else set())
        result['thuocl'] = {'THUOCL_' + k: (20000, -0.4) for k in names}
    if options.ice:
        result['ice'] = {'base': (80000, -0.4), 'ext': (80000, -0.6)}
    if options.area:
        result['area'] = {'ok_data_level' + options.area: (50000, -0.5)}
    if options.hot:
        result['hot'] = {'luna_pinyin': (10000, -0.3)}
    return result


def read_url(url, limit):
    with urlopen(url, timeout=90) as response:
        data = response.read(limit + 1)
    if not data or len(data) > limit:
        raise ValueError(f'文件为空或过大：{url}')
    return data


def verify(data, digest):
    if hashlib.sha1(b'blob %d\0' % len(data) + data).hexdigest() != digest:
        raise ValueError('Git blob 与清单不一致')


def cached_path(key, name, digest):
    # Refreshing the hot list must not evict the offline pinned snapshot.
    return CACHE / key / digest / name if key == 'hot' else CACHE / key / name


def fetch(job):
    key, repo, commit, name, digest, offline = job
    path = cached_path(key, name, digest)
    if path.is_file():
        try:
            verify(path.read_bytes(), digest)
            return
        except ValueError:
            pass
    if offline:
        raise ValueError(f'离线缓存缺失或校验失败：{path}')
    url = f'https://raw.githubusercontent.com/{repo}/{commit}/{quote(name)}'
    data = read_url(url, 64 * 1024 * 1024)
    verify(data, digest)
    path.parent.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=path.parent) as tmp:
        temp = Path(tmp) / 'source'
        temp.write_bytes(data)
        temp.replace(path)


def prepare(selected, options):
    lock = json.loads((ROOT / 'dictionary-sources.json').read_text(encoding='utf-8'))
    jobs, sources = [], {}
    for key, limits in selected.items():
        info = lock[key]
        if key == 'hot' and options.hot == 'latest':
            url = f"https://api.github.com/repos/{info['repo']}/git/trees/HEAD?recursive=1"
            tree = json.loads(read_url(url, 2**20))
            blobs = {e['path']: e['sha'] for e in tree['tree'] if e['type'] == 'blob'}
            if blobs['LICENSE'] != info['files']['LICENSE']:
                raise ValueError('热词上游协议文件已变更，请先复核')
            info['commit'] = tree['sha']
            info['files'] = {name: blobs[name] for name in info['files']}
        info['files'] = {p: sha for p, sha in info['files'].items()
                         if p.startswith('LICENSE') or Path(p).name.split('.')[0] in limits}
        if not limits.keys() <= {Path(p).name.split('.')[0] for p in info['files']}:
            raise ValueError(f'{key} 文件清单不完整')
        info['url'] = f"https://github.com/{info['repo']}/tree/{info['commit']}"
        sources[key] = info
        for name, sha in info['files'].items():
            jobs.append((key, info['repo'], info['commit'], name, sha, options.offline))
    with ThreadPoolExecutor(4) as pool:
        list(pool.map(fetch, jobs))
    return sources


def records(key, stream):
    if key == 'area':
        for row in csv.DictReader(stream):
            depth = int(row['deep'])
            if depth not in range(4):
                continue
            name, code = row['name'], row['pinyin']
            weight = (10000, 3000, 300, 10)[depth]
            yield name, code, weight
            suffix = row['ext_name'][len(name):]
            spelling = {'省': 'sheng', '市': 'shi', '区': 'qu', '县': 'xian', '镇': 'zhen',
                        '乡': 'xiang', '街道': 'jie dao', '旗': 'qi'}.get(suffix)
            if spelling and row['ext_name'].startswith(name):
                yield row['ext_name'], code + ' ' + spelling, weight
        return
    if key == 'thuocl':
        from pypinyin import lazy_pinyin
    for line in stream:
        fields = line.rstrip('\r\n').split('\t')
        if len(fields) < 2 or not WORD.fullmatch(fields[0].strip()):
            continue
        word = fields[0].strip()
        if key == 'thuocl':
            if len(word) == 1:
                continue
            code, raw = ' '.join(lazy_pinyin(word)), fields[1]
        else:
            code = fields[1]
            raw = fields[2] if len(fields) >= 3 else '1'
        if re.fullmatch('[0-9]{1,12}', raw.strip()):
            yield word, code, int(raw)


def entries(key, stream, system, allowed):
    for word, code, weight in records(key, stream):
        if not WORD.fullmatch(word):
            continue
        syllables = code.translate(TONES).split()
        if len(word) != len(syllables) or not allowed.issuperset(syllables):
            continue
        full = "'".join(syllables)
        if (word, full) not in system:
            yield weight, word, full


def merge(words, rows, cap, ceiling):
    # Rank within each file, never add document counts to personal frequencies.
    # Avoid alphabetical bias when many rows (e.g. Ice ext) share one weight.
    best = heapq.nlargest(cap, rows, key=lambda r: (r[0], zlib.crc32(r[1].encode())))
    if not best:
        return 0
    scale = math.log1p(max(1, best[len(best) // 1000][0]))
    for weight, word, code in best:
        score = ceiling - 1.5 * (1 - min(1., math.log1p(weight) / scale))
        pair = (word, code)
        words[pair] = max(words.get(pair, -100.), score)
    return len(best)


def dump(binary, text):
    subprocess.run(['libime_pinyindict', '-d', binary, text], check=True, timeout=120)
    with text.open(encoding='utf-8') as stream:
        return {(word, code) for word, code, score in map(str.split, stream)}


def compile_pack(words, tmp):
    source = tmp / 'pack.txt'
    binary = tmp / 'packs.dict'
    with source.open('w', encoding='utf-8') as out:
        for (word, code), score in sorted(words.items()):
            out.write(f'{word} {code} {score:.4f}\n')
    subprocess.run(['libime_pinyindict', source, binary], check=True, timeout=240)
    verified = dump(binary, tmp / 'checked.txt')
    if len(verified) < 100000 or len(verified & words.keys()) < 0.98 * len(words):
        raise ValueError(f'词库回读不完整：{len(verified)}/{len(words)}')
    return binary, len(verified)


def build(options):
    selected = categories(options)
    sources = prepare(selected, options)
    destination = ROOT / 'build/packs'
    if options.install:
        destination = Path(os.getenv('XDG_DATA_HOME') or Path.home() / '.local/share') / 'lianpin'
    destination.mkdir(mode=0o700, parents=True, exist_ok=True)
    with TemporaryDirectory(dir=destination) as work:
        tmp = Path(work)
        system = dump(SYSTEM, tmp / 'system.txt')
        # Only use spellings accepted by the local version of libime.
        allowed = {s for _, code in system for s in code.split("'")}
        words = {}
        for key, info in sources.items():
            for name, digest in info['files'].items():
                data = cached_path(key, name, digest).read_bytes()
                verify(data, digest)
                if name.startswith('LICENSE'):
                    (tmp / f'packs-{key}-{name}').write_bytes(data)
                    continue
                cap, ceiling = selected[key][Path(name).name.split('.')[0]]
                with io.TextIOWrapper(io.BytesIO(data), encoding='utf-8-sig') as stream:
                    count = merge(words, entries(key, stream, system, allowed), cap, ceiling)
                if not count and not name.endswith('/zi.dict.yaml'):
                    raise ValueError(f'没有可用扩展词条：{name}')
                print(f'{key}/{name}: {count}', flush=True)
        binary, count = compile_pack(words, tmp)
        manifest = {'sources': sources, 'entries': count,
                    'sha256': hashlib.sha256(binary.read_bytes()).hexdigest(),
                    'changes': '筛选、去调、THUOCL 注音、地名补后缀、去重、分源调权、libime 编译'}
        (tmp / 'packs.json').write_text(json.dumps(manifest, indent=2, ensure_ascii=False) + '\n', encoding='utf-8')
        for file in tmp.glob('packs-*'):
            file.replace(destination / file.name)
        (tmp / 'packs.json').replace(destination / 'packs.json')
        binary.replace(destination / 'packs.dict')
        print(f"{destination / 'packs.dict'}：{count} 条。" + ('重启 Fcitx5 后生效。' if options.install else '未安装。'))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--core-only', action='store_true', help='跳过 THUOCL，不需要 pypinyin')
    parser.add_argument('--special', action='store_true', help='增加专业、诗词等分类')
    parser.add_argument('--ice', action='store_true', help='选用雾凇 base 和 ext（GPL 及第三方来源）')
    parser.add_argument('--area', choices=['3', '4'], help='选用 AreaCity 三级或四级数据（须确认授权）')
    parser.add_argument('--hot', choices=['pinned', 'latest'], help='选用搜狗流行新词快照或最新版本（须确认授权）')
    parser.add_argument('--offline', action='store_true', help='只读已校验缓存')
    parser.add_argument('--install', action='store_true', help='写入当前用户 XDG 数据目录，默认只构建')
    options = parser.parse_args()
    if options.offline and options.hot == 'latest':
        parser.error('离线模式请用 --hot pinned')
    if not options.core_only:
        try:
            import pypinyin
        except ImportError:
            parser.error('需要 pypinyin（见 README），或用 --core-only')
    os.umask(0o077)
    try:
        build(options)
    except (OSError, KeyError, ValueError, subprocess.SubprocessError) as exc:
        sys.exit(f'构建失败，未替换 packs.dict：{exc}')


if __name__ == '__main__':
    main()
