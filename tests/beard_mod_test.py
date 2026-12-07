"""tools/beard_mod.py without game files: the style counts, the manifest it writes and reads, the environment check and the
game archive reader on a small archive the test builds itself.

Run: python tests/beard_mod_test.py -v
"""
import builtins
import contextlib
import io
import json
import struct
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / 'tools'))
import beard_mod as bm  # noqa: E402

try:
    from compression import zstd
except ImportError:   # before Python 3.14
    zstd = None


def mesh_line(head='fc121001', tag='U2', offset=4096, stride=16, first=3, last=40, runs='3-17,20,22-40'):
    return 'mesh %s %s %d %d %d %d %s %s %s' % (head, tag, offset, stride, first, last, '11' * stride, '22' * stride, runs)


class Counts(unittest.TestCase):
    def quiet(self, *args):
        with contextlib.redirect_stderr(io.StringIO()) as err:
            return bm.style_lists(*args), err.getvalue()

    def test_counts_inside_the_limits_pass(self):
        (upper, lower), err = self.quiet(2, 5)
        self.assertEqual((upper, lower), (bm.DONORS_UPPER[:2], bm.DONORS_LOWER[:5]))
        self.assertEqual(err, '')

    def test_counts_are_limited_at_both_ends(self):
        (upper, lower), err = self.quiet(-3, 99)
        self.assertEqual(upper, ())
        self.assertEqual(lower, bm.DONORS_LOWER)
        self.assertIn('--upper -3', err)
        self.assertIn('--lower 99', err)

    def test_the_donor_lists_are_as_long_as_the_limits(self):
        self.assertEqual((len(bm.DONORS_UPPER), len(bm.DONORS_LOWER)), (bm.MAX_UPPER, bm.MAX_LOWER))
        self.assertEqual((bm.MAX_UPPER, bm.MAX_LOWER), (4, 8))

    def test_every_head_and_donor_is_a_creator_or_npc_head(self):
        for name in bm.HEADS + bm.DONORS_UPPER + bm.DONORS_LOWER:
            self.assertRegex(name, r'^fc1[1-8]\d{4}$')


class Manifest(unittest.TestCase):
    def test_written_text_reads_back(self):
        lines = [mesh_line(), mesh_line(head='fc131003', tag='D8', first=0, last=0, runs='0')]
        m = bm.parse_manifest(bm.manifest_text(bm.DONORS_UPPER, bm.DONORS_LOWER[:3], lines))
        self.assertEqual((m['version'], m['upper'], m['lower']), (bm.MANIFEST_VERSION, 4, 3))
        self.assertEqual([(x['head'], x['upper'], x['n']) for x in m['meshes']], [('fc121001', True, 2), ('fc131003', False, 8)])
        self.assertEqual(m['meshes'][0]['vertices'], [(3, 17), (20, 20), (22, 40)])
        self.assertEqual((m['meshes'][0]['offset'], m['meshes'][0]['stride']), (4096, 16))

    def test_the_old_lines_are_unchanged_and_the_version_line_comes_first(self):
        text = bm.manifest_text(bm.DONORS_UPPER[:1], bm.DONORS_LOWER[:2], [mesh_line()])
        lines = text.splitlines()
        self.assertEqual(lines[0], 'xcx-facial-hair-styles 1')
        self.assertEqual(lines[1:3], ['upper 1', 'lower 2'])
        self.assertTrue(lines[3].startswith('mesh fc121001 U2 4096 16 3 40 '))
        self.assertEqual(lines[4:], ['# upper 1: fc121003', '# lower 1: fc121001', '# lower 2: fc121002'])
        self.assertTrue(text.endswith('\n'))

    def test_a_longer_list_is_cut_to_the_limits(self):
        m = bm.parse_manifest(bm.manifest_text(['a'] * 9, ['b'] * 20, []))
        self.assertEqual((m['upper'], m['lower']), (4, 8))

    def test_a_file_without_the_version_line_reads_as_version_1(self):
        m = bm.parse_manifest('upper 4\nlower 8\n' + mesh_line() + '\n# lower 1: fc121001\n')
        self.assertEqual((m['version'], m['upper'], m['lower'], len(m['meshes'])), (1, 4, 8, 1))

    def test_counts_are_limited_when_read(self):
        for text, want in (('upper -3\nlower 99\n', (0, 8)), ('upper 99\nlower -1\n', (4, 0)), ('upper 0\nlower 0\n', (0, 0))):
            m = bm.parse_manifest(text)
            self.assertEqual((m['upper'], m['lower']), want, text)

    def test_blank_comment_and_unknown_lines_are_skipped(self):
        m = bm.parse_manifest('\n# a note\nupper 2\nsomething else 5\n\nlower 3\n')
        self.assertEqual((m['upper'], m['lower'], m['meshes']), (2, 3, []))

    def test_a_newer_version_is_refused(self):
        with self.assertRaisesRegex(bm.ManifestError, 'line 1: format version 2'):
            bm.parse_manifest('xcx-facial-hair-styles 2\nupper 1\n')

    def test_malformed_lines_are_refused_with_their_line_number(self):
        bad = {
            'upper many': 'line 2',
            'xcx-facial-hair-styles': 'version line',
            'mesh fc121001 U2 4096 16': 'mesh line has 9 fields',
            mesh_line(head='fc999999'): 'not one of the heads',
            mesh_line(tag='U5'): 'not a style',
            mesh_line(tag='D9'): 'not a style',
            mesh_line(tag='X1'): 'not a style',
            mesh_line().replace(' 16 ', ' 0 ', 1): 'not a vertex range',
            mesh_line(stride=bm.MAX_STRIDE + 1): 'not a vertex range',
            mesh_line(first=40, last=3, runs='3-40'): 'not a vertex range',
            mesh_line().replace(' 11', ' zz', 1): 'does not parse',
            mesh_line().replace('1111 ', '11 ', 1): 'must be 16 bytes',
            mesh_line(runs='3-17,20,22-39'): 'ascending runs',
            mesh_line(runs='4-40'): 'ascending runs',
            mesh_line(runs='3-17,10-40'): 'ascending runs',
            mesh_line(runs='3-1-40'): 'does not parse',
        }
        for text, why in bad.items():
            with self.subTest(text=text), self.assertRaisesRegex(bm.ManifestError, why):
                bm.parse_manifest('upper 1\n' + text + '\n')


class CheckMod(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.folder = Path(self.tmp.name)
        self.addCleanup(self.tmp.cleanup)

    def write(self, manifest, files=('fc121001.wimdo', 'fc121001.wismt')):
        (self.folder / bm.MANIFEST_NAME).write_text(manifest)
        (self.folder / 'romfs' / 'chr' / 'fc').mkdir(parents=True, exist_ok=True)
        for name in files:
            (self.folder / 'romfs' / 'chr' / 'fc' / name).write_bytes(b'x')

    def check(self):
        with contextlib.redirect_stdout(io.StringIO()) as out, contextlib.redirect_stderr(io.StringIO()) as err:
            return bm.check_mod(str(self.folder)), out.getvalue(), err.getvalue()

    def test_a_finished_mod_passes(self):
        self.write(bm.manifest_text(bm.DONORS_UPPER[:2], bm.DONORS_LOWER[:1], [mesh_line(tag='U1'), mesh_line(tag='U2'), mesh_line(tag='D1')]))
        code, out, err = self.check()
        self.assertEqual((code, err), (0, ''))
        self.assertIn('format version 1, 2 mustache styles, 1 beard styles, 3 meshes on 1 heads', out)

    def test_a_style_without_a_mesh_fails(self):
        self.write(bm.manifest_text(bm.DONORS_UPPER[:2], (), [mesh_line(tag='U1')]))
        code, _, err = self.check()
        self.assertEqual(code, 1)
        self.assertIn('fc121001 has no mesh line for mustache 2', err)

    def test_a_missing_model_file_fails(self):
        self.write(bm.manifest_text(bm.DONORS_UPPER[:1], (), [mesh_line(tag='U1')]), files=('fc121001.wimdo',))
        code, _, err = self.check()
        self.assertEqual(code, 1)
        self.assertIn('romfs/chr/fc/fc121001.wismt', err)

    def test_no_manifest_and_a_broken_manifest_fail(self):
        self.assertEqual(self.check()[0], 1)
        self.write('upper 1\nmesh nonsense\n')
        code, _, err = self.check()
        self.assertEqual(code, 1)
        self.assertIn('line 2', err)

    def test_a_manifest_without_meshes_fails(self):
        self.write('upper 1\nlower 1\n')
        self.assertEqual(self.check()[0], 1)


class Environment(unittest.TestCase):
    def test_an_old_python_is_named(self):
        with mock.patch.object(sys, 'version_info', (3, 12, 4, 'final', 0)):
            with self.assertRaisesRegex(SystemExit, r'needs Python 3\.14 or newer.*Python 3\.12\.4'):
                bm.check_environment(False)

    @unittest.skipIf(zstd is None, 'Python 3.14 or newer is needed')
    def test_missing_numpy_and_scipy_say_how_to_install_them(self):
        real = builtins.__import__

        def refuse(name, *args, **kwargs):
            if name.split('.')[0] in ('numpy', 'scipy'):
                raise ImportError(name)
            return real(name, *args, **kwargs)
        with mock.patch.object(builtins, '__import__', refuse):
            with self.assertRaisesRegex(SystemExit, r'(?s)needs numpy and scipy.*pip install numpy==.*--smooth 0'):
                bm.check_environment(True)
            bm.check_environment(False)   # --smooth 0 needs neither


class Xxh64(unittest.TestCase):
    def test_known_values(self):
        # the reference vectors of the xxHash specification (seed 0), and the sts.arh path hash the docs quote for the empty string
        self.assertEqual(bm.xxh64(b''), 0xef46db3751d8e999)
        self.assertEqual(bm.xxh64(b'a'), 0xd24ec4f1a98c6e5b)
        self.assertEqual(bm.xxh64(b'abc'), 0x44bc2cf5ad770999)

    def test_long_input_uses_the_four_lane_loop(self):
        # 100 bytes: longer than 32, so the stripe loop, the 8 byte, 4 byte and single byte tails all run
        data = bytes(range(100))
        self.assertNotEqual(bm.xxh64(data), bm.xxh64(data[:-1]))
        self.assertEqual(bm.xxh64(data), bm.xxh64(bytes(data)))
        self.assertLess(bm.xxh64(data), 1 << 64)


@unittest.skipIf(zstd is None, 'Python 3.14 or newer is needed')
class ArchiveReader(unittest.TestCase):
    """A RomFS folder with a two member sts.arh / sts.ard: one stored as it is, one behind the 0x30 byte xbc1 header with zstd data."""

    RAW = b'plain member bytes'
    PACKED = bytes(range(256)) * 8

    def build(self, folder):
        packed = b'xbc1' + bytes(0x2c) + zstd.compress(self.PACKED)
        members = [('/chr/fc/fc121001.wimdo', self.RAW, 0), ('/chr/fc/fc121001.wismt', packed, len(self.PACKED))]
        arh, ard = b'arh2' + struct.pack('<I', len(members)) + bytes(8), b''
        records = []
        for path, data, unpacked in members:
            records.append((bm.xxh64(path.encode()), len(data), unpacked))
            ard += data + bytes(-len(ard + data) % 16)
        arh += b''.join(struct.pack('<QII', *r) for r in records)
        rom = arh + bytes(-len(arh) % 16)
        files = [dict(path='sts.arh', offset=0, size=len(arh))]
        files.append(dict(path='sts.ard', offset=len(rom), size=len(ard)))
        rom += ard
        (folder / 'romfs.bin').write_bytes(rom)
        (folder / 'index.json').write_text(json.dumps(dict(files=files)))

    def test_both_kinds_of_member_are_read(self):
        with tempfile.TemporaryDirectory() as tmp:
            self.build(Path(tmp))
            arc = bm.Archive(tmp)
            try:
                self.assertEqual(arc.get('/chr/fc/fc121001.wimdo'), self.RAW)
                self.assertEqual(arc.get('/chr/fc/fc121001.wismt'), self.PACKED)
                with self.assertRaises(KeyError):
                    arc.get('/chr/fc/fc121002.wimdo')
            finally:
                arc.rom.close()   # Windows can't delete a folder with an open file

    def test_a_folder_that_is_not_a_romfs_gets_a_plain_message(self):
        with tempfile.TemporaryDirectory() as tmp:
            with self.assertRaisesRegex(SystemExit, r'not an extracted RomFS folder.*index\.json and romfs\.bin'):
                bm.Archive(tmp)
            (Path(tmp) / 'romfs.bin').write_bytes(b'')
            (Path(tmp) / 'index.json').write_text(json.dumps(dict(files=[])))
            with self.assertRaisesRegex(SystemExit, r'no sts\.arh and sts\.ard'):
                bm.Archive(tmp)


class Command(unittest.TestCase):
    def setUp(self):
        # main() sets the module's placement settings and style lists from its options
        names = ('UPPER', 'LOWER', 'WRAP', 'WRAP_CLEAR', 'MOUTH_ON', 'CUT_UNDER', 'SMOOTH', 'BEARD_DROP', 'SMOOTH_FIX', 'BEARD_STRETCH', 'BEARD_SHRINK',
                 'END_TRIM', 'REAR_RISE')
        saved = {n: getattr(bm, n) for n in names}
        self.addCleanup(lambda: [setattr(bm, n, v) for n, v in saved.items()])

    def run_main(self, *argv):
        with contextlib.redirect_stdout(io.StringIO()), contextlib.redirect_stderr(io.StringIO()) as err:
            try:
                return bm.main(list(argv)), err.getvalue()
            except SystemExit as e:
                return e.code, err.getvalue()

    def test_building_needs_romfs_and_out(self):
        code, err = self.run_main('--out', 'x')
        self.assertEqual(code, 2)
        self.assertIn('--romfs and --out are needed', err)

    def test_unknown_heads_are_named_before_any_file_is_read(self):
        code, err = self.run_main('--romfs', 'nowhere', '--out', 'x', '--heads', 'fc111002,fc999999')
        self.assertEqual(code, 2)
        self.assertIn('--heads takes some of', err)

    def test_no_style_at_all_is_refused(self):
        code, err = self.run_main('--romfs', 'a', '--out', 'b', '--upper', '-1', '--lower', '0')
        self.assertEqual(code, 2)
        self.assertIn('no style to build', err)

    def test_subdivide_is_bounded(self):
        code, err = self.run_main('--romfs', 'a', '--out', 'b', '--subdivide', '9')
        self.assertEqual(code, 2)
        self.assertIn('invalid choice', err)

    def test_check_mode_runs_without_game_files(self):
        with tempfile.TemporaryDirectory() as tmp:
            code, _ = self.run_main('--check', tmp)
        self.assertEqual(code, 1)


if __name__ == '__main__':
    unittest.main()
