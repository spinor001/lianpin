"""Offline pack conversion tests, independent of Fcitx and the user's data."""
import argparse
import hashlib
import io
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

import build_packs as packs


class Conversion(unittest.TestCase):
    def test_rime(self):
        sample = io.StringIO('---\nname: example\n...\n# header\n'
                             '女儿\tnǚ ér\t8\n重庆\tchóng qìng\t123\n'
                             '重行\tzhòng xíng\t5\n重行\tchóng háng\t7\n'
                             '错\tcuo zi\t9\n无\thm\t9\n错\tcuo\t-2\n'
                             '大数据\tda shu ju\n')
        allowed = set('nv er chong qing zhong xing hang cuo zi da shu ju'.split())
        actual = list(packs.entries('wanxiang', sample, {('重庆', "chong'qing")}, allowed))
        self.assertEqual(actual, [(8, '女儿', "nv'er"), (5, '重行', "zhong'xing"),
                                  (7, '重行', "chong'hang"), (1, '大数据', "da'shu'ju")])

    def test_area(self):
        csv = io.StringIO('deep,name,pinyin,ext_name\n1,六安,lu an,六安市\n')
        self.assertEqual(list(packs.records('area', csv)),
                         [('六安', 'lu an', 3000), ('六安市', 'lu an shi', 3000)])

    def test_weight_and_dedup(self):
        words = {}
        rows = [(2, '案件', "an'jian"), (90, '按键', "an'jian"), (1, '安检', "an'jian")]
        packs.merge(words, rows, 2, 0)
        self.assertEqual(len(words), 2)
        self.assertGreater(words['按键', "an'jian"], words['案件', "an'jian"])
        copy = words.copy()
        packs.merge(words, rows, 2, -1)
        self.assertEqual(words, copy)

    def test_integrity(self):
        data = b'abc'
        digest = hashlib.sha1(b'blob 3\0abc').hexdigest()
        packs.verify(data, digest)
        with self.assertRaises(ValueError):
            packs.verify(b'abd', digest)

    def test_no_install_on_failure(self):
        options = argparse.Namespace(install=True, special=False, core_only=True,
                                     ice=False, hot=None, area=None, offline=True)
        with TemporaryDirectory() as folder, patch.dict('os.environ', XDG_DATA_HOME=folder), \
                patch.object(packs, 'prepare', return_value={}), \
                patch.object(packs, 'dump', return_value=set()), \
                patch.object(packs, 'compile_pack', side_effect=ValueError('invalid')):
            home = Path(folder) / 'lianpin'
            home.mkdir()
            for name in ('packs.dict', 'frequency.tsv', 'memory.tsv', 'imported.tsv'):
                (home / name).write_bytes(b'unchanged')
            with self.assertRaisesRegex(ValueError, 'invalid'):
                packs.build(options)
            self.assertEqual(len(list(home.iterdir())), 4)
            self.assertTrue(all(f.read_bytes() == b'unchanged' for f in home.iterdir()))


if __name__ == '__main__':
    unittest.main()
