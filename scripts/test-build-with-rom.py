#!/usr/bin/env python3
"""./build-with-rom.sh's checks, with made-up disc images and packages.

usage: python3 scripts/test-build-with-rom.py [--write-iso OUT.iso]

--write-iso only writes the made-up disc and prints the SHA-256 of its
executable, for a run of the whole script in a scratch checkout:
    MGSPO_TEST_EXECUTABLE_SHA256=<sha> ./build-with-rom.sh --rom OUT.iso
"""
import hashlib
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest
import zlib

ROOT = Path(__file__).resolve().parents[1]
BASE = 0x08804000


def elf(code, entry, *, info=b'', base=0):
    """A one-segment MIPS ELF: .text, then module info."""
    names = b'\0.text\0.rodata.sceModuleInfo\0.shstrtab\0'
    image, data_at = code + info, 84
    names_at = data_at + len(image)
    sections_at = (names_at + len(names) + 3) & ~3
    header = b'\x7fELF\x01\x01\x01'.ljust(16, b'\0') + struct.pack(
        '<HHIIIIIHHHHHH', 2, 8, 1, entry, 52, sections_at, 0x10A23001, 52, 32, 1, 40, 4, 3)
    segment = struct.pack('<8I', 1, data_at, base, data_at + len(code), len(image), len(image), 5, 16)
    sections = [(0,) * 10, (1, 1, 6, base, data_at, len(code), 0, 0, 4, 0),
                (7, 1, 2, base + len(code), data_at + len(code), len(info), 0, 0, 4, 0),
                (names.index(b'.shstrtab'), 3, 0, 0, names_at, len(names), 0, 0, 1, 0)]
    return (header + segment + image + names).ljust(sections_at, b'\0') + b''.join(
        struct.pack('<10I', *section) for section in sections)


def executable():
    code = struct.pack('<8I', 0x24100000, 0x0C000000 | (BASE + 0x18) >> 2, 0, 0x1000FFFD, 0, 0, 0x03E00008, 0x26100001)
    return elf(code, BASE, info=struct.pack('<HBB28s5I', 0, 1, 1, b'madeup', 0, 0, 0, 0, 0), base=BASE)


def stage(value):
    """A stage whose module_start returns `value`, with one more function."""
    return elf(struct.pack('<4I', 0x03E00008, 0x24020000 | value, 0x03E00008, 0x24420001), 0,
               info=struct.pack('<HBB28s5I', 0, 1, 1, b'mgp_stage', 0, 0, 0, 0, 0))


def disc_files():
    archive = b'\0' * 4 + zlib.compress(b'\0' * 16)
    files = {'/UMD_DATA.BIN': b'ULUS-10202|0000000000000000|0001|G', '/PSP_GAME/SYSDIR/BOOT.BIN': executable()}
    for value, name in enumerate(('st01', 'st02'), start=1):
        files['/PSP_GAME/USRDIR/stage/%s/%s.prx' % (name, name)] = stage(value)
        files['/PSP_GAME/USRDIR/stage/%s/_zar' % name] = archive
    return files


def iso(files):
    def record(name, lba, size, directory):
        raw = name if isinstance(name, bytes) else name.encode()
        length = 33 + len(raw) + (len(raw) + 1) % 2
        data = bytearray(length)
        data[0], data[25], data[32] = length, 2 if directory else 0, len(raw)
        struct.pack_into('<I', data, 2, lba)
        struct.pack_into('<I', data, 10, size)
        data[33:33 + len(raw)] = raw
        return bytes(data)

    folders = {''}
    for path in files:
        parts = path.split('/')[1:-1]
        folders |= {'/' + '/'.join(parts[:i + 1]) for i in range(len(parts))}
    where = {folder: 18 + i for i, folder in enumerate(sorted(folders))}
    sectors, lba, placed = {}, 18 + len(folders), {}
    for path, data in files.items():
        placed[path] = (lba, len(data))
        sectors[lba] = data
        lba += (len(data) + 2047) // 2048
    for folder in folders:
        rows = record(b'\0', where[folder], 2048, True) + record(b'\1', 18, 2048, True)
        rows += b''.join(record(child.rsplit('/', 1)[1], where[child], 2048, True)
                         for child in sorted(folders - {''}) if child.rsplit('/', 1)[0] == folder)
        rows += b''.join(record(path.rsplit('/', 1)[1] + ';1', at, size, False)
                         for path, (at, size) in placed.items() if path.rsplit('/', 1)[0] == folder)
        sectors[where[folder]] = rows
    volume = bytearray(2048)
    volume[:7] = b'\x01CD001\x01'
    volume[156:190] = record(b'\0', 18, 2048, True)
    sectors[16] = bytes(volume)
    image = bytearray(lba * 2048)
    for at, data in sectors.items():
        image[at * 2048:at * 2048 + len(data)] = data
    return bytes(image)


class FindRom(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.folder = Path(temporary.name)

    def find(self, *arguments, accept=executable()):
        environment = dict(os.environ)
        environment.pop('MGSPO_TEST_EXECUTABLE_SHA256', None)
        if accept is not None:
            environment['MGSPO_TEST_EXECUTABLE_SHA256'] = hashlib.sha256(accept).hexdigest()
        return subprocess.run([sys.executable, '-B', str(ROOT / 'scripts/find_rom.py'), '--folder', str(self.folder), *arguments],
                              env=environment, capture_output=True, text=True)

    def refused(self, text, *arguments, **options):
        result = self.find(*arguments, **options)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn(text, result.stderr)
        self.assertEqual(len(result.stderr.strip().splitlines()), 1, result.stderr)
        self.assertNotIn('Traceback', result.stderr)

    def test_finds_the_only_image_and_writes_its_executable(self):
        (self.folder / 'game.ISO').write_bytes(iso(disc_files()))
        out = self.folder / 'work/EBOOT.elf'
        result = self.find('--executable', str(out))
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(result.stdout.strip(), str((self.folder / 'game.ISO').resolve()))
        self.assertEqual(out.read_bytes(), executable())

    def test_no_image(self):
        self.refused('no disc image found. Put Metal Gear Solid: Portable Ops')

    def test_two_images(self):
        for name in ('a.iso', 'b.iso'):
            (self.folder / name).write_bytes(iso(disc_files()))
        self.refused('2 images of the game (a.iso, b.iso)')
        self.assertEqual(self.find(str(self.folder / 'b.iso')).returncode, 0)

    def test_wrong_images(self):
        image = self.folder / 'x.iso'
        self.refused('does not exist', str(image))
        image.write_bytes(b'not a disc')
        self.refused('not an ISO 9660 disc image')
        image.write_bytes(b'CISO' + bytes(40000))
        self.refused('compressed (.cso)')
        files = disc_files()
        files['/UMD_DATA.BIN'] = b'ULUS-10290|x'
        image.write_bytes(iso(files))
        self.refused('another game or region (ULUS-10290)')
        image.write_bytes(iso(disc_files()))
        self.refused('not the original of version 1.02', accept=None)

    def test_another_game_beside_it_is_ignored(self):
        (self.folder / 'game.iso').write_bytes(iso(disc_files()))
        (self.folder / 'other.iso').write_bytes(b'not a disc')
        result = self.find()
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn('ignored other.iso', result.stderr)


class PersonalMarker(unittest.TestCase):
    def check(self, build):
        with tempfile.TemporaryDirectory() as directory:
            build(Path(directory))
            return subprocess.run([str(ROOT / 'scripts/check-no-game-data.sh'), directory], capture_output=True, text=True)

    def test_marker_is_refused(self):
        marker = ROOT / 'packaging/android/personal/PERSONAL_BUILD.txt'
        result = self.check(lambda folder: (folder / marker.name).write_bytes(marker.read_bytes()))
        self.assertEqual(result.returncode, 1)
        self.assertIn('personal build', result.stdout)

    def test_recompiled_code_is_refused_in_a_large_library(self):
        # The name comes early and much follows: a reader that stops at the
        # first match used to report such a library as clean.
        text = b'register_recomp_unit_0001\0' + b'an ordinary string here\0' * 200000
        result = self.check(lambda folder: (folder / 'libmain.so').write_bytes(text))
        self.assertEqual(result.returncode, 1, result.stdout)
        self.assertIn('recompiled game code', result.stdout)

    def test_clean_package(self):
        self.assertEqual(self.check(lambda folder: (folder / 'libmain.so').write_bytes(b'nothing of a game')).returncode, 0)


class UpdaterOff(unittest.TestCase):
    def test_only_the_personal_manifest_turns_it_off(self):
        with tempfile.TemporaryDirectory() as directory:
            out = Path(directory) / 'm.xml'
            command = [sys.executable, str(ROOT / 'scripts/android-updater-manifest.py'),
                       str(ROOT / 'portablekit/packaging/android/AndroidManifest.xml'),
                       str(ROOT / 'packaging/android/gl-updater/src/main/AndroidManifest.xml'), 'x.y', 'portable-ops', str(out)]
            subprocess.run(command, check=True)
            self.assertNotIn('apps.ENABLED', out.read_text())
            subprocess.run(command + ['--disabled'], check=True)
            self.assertIn('android:name="pro.gustavolara.apps.ENABLED" android:value="false"', out.read_text())


if __name__ == '__main__':
    if sys.argv[1:2] == ['--write-iso']:
        Path(sys.argv[2]).write_bytes(iso(disc_files()))
        print(hashlib.sha256(executable()).hexdigest())
    else:
        unittest.main()
