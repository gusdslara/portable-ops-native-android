#!/usr/bin/env python3
"""Find and identify the player's Portable Ops ISO for ./build-with-rom.sh.

usage: scripts/find_rom.py [--executable OUT.elf] [--folder DIR] [ISO]

Without ISO, looks at the .iso files in the repository root. An image is
identified by what is on it, never by its name: the disc id, and the SHA-256 of
the game's executable, which is what the recompiled code belongs to. Prints
the ISO's path and, with --executable, writes the decrypted executable (the
disc's own BOOT.BIN). On failure one line on stderr says what to put where.
"""
import argparse
import hashlib
import os
from pathlib import Path
import importlib.util
import re
import struct
import sys

ROOT = Path(__file__).resolve().parents[1]
WANTED = 'Metal Gear Solid: Portable Ops (USA, ULUS-10202) as an .iso'


def known_executable():
    """The executable the port accepts (profiles/po/host/po_profile.cpp)."""
    text = (ROOT / 'profiles/po/host/po_profile.cpp').read_text()
    return re.search(r'\.executable_sha256 = "([0-9a-f]{64})"', text).group(1)


def stage_images():
    spec = importlib.util.spec_from_file_location('stage_images', ROOT / 'scripts/stage-images.py')
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


class Unusable(Exception):
    pass


def executable_of(path, digest):
    with open(path, 'rb') as file:
        head = file.read(4)
        file.seek(16 * 2048 + 1)
        volume = file.read(5)
    if head in (b'CISO', b'ZISO'):
        raise Unusable('compressed (.cso); convert it to a plain .iso')
    if volume != b'CD001':
        raise Unusable('not an ISO 9660 disc image')
    try:
        image, files = stage_images().iso_files(path)
        with image:
            def read(name):
                offset, size = files[name]
                image.seek(offset)
                return image.read(size)

            identity = read('/umd_data.bin').split(b'|')[0].decode('latin1') if '/umd_data.bin' in files else ''
            if identity and identity != 'ULUS-10202':
                raise Unusable('it is another game or region (%s)' % identity)
            if '/psp_game/sysdir/boot.bin' not in files:
                raise Unusable('it has no PSP_GAME/SYSDIR/BOOT.BIN')
            data = read('/psp_game/sysdir/boot.bin')
    except (struct.error, IndexError, KeyError) as error:
        raise Unusable('its file system cannot be read (%s)' % error)
    if hashlib.sha256(data).hexdigest() != digest:
        raise Unusable('its BOOT.BIN is not the original of version 1.02 (patched or damaged image)')
    return data


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--executable', type=Path)
    parser.add_argument('--folder', type=Path, default=ROOT)
    parser.add_argument('iso', nargs='?', type=Path)
    options = parser.parse_args()
    if options.iso and not options.iso.is_file():
        sys.exit('error: %s does not exist' % options.iso)
    paths = [options.iso] if options.iso else sorted(
        path for path in options.folder.iterdir() if path.is_file() and path.suffix.lower() in ('.iso', '.cso'))
    if not paths:
        sys.exit('error: no disc image found. Put %s in %s' % (WANTED, options.folder))
    # Tests use a made-up disc (scripts/test-build-with-rom.py).
    digest = os.environ.get('MGSPO_TEST_EXECUTABLE_SHA256') or known_executable()
    usable, refused = [], []
    for path in paths:
        try:
            usable.append((path, executable_of(path, digest)))
        except (Unusable, OSError) as error:
            refused.append('%s: %s' % (path.name, error))
    if len(usable) > 1:
        sys.exit('error: %d images of the game (%s). Keep one, or choose with --rom FILE'
                 % (len(usable), ', '.join(path.name for path, _ in usable)))
    if not usable:
        sys.exit('error: no usable disc image (%s). Put %s in %s' % ('; '.join(refused), WANTED, options.folder))
    for reason in refused:
        print('ignored %s' % reason, file=sys.stderr)
    path, data = usable[0]
    if options.executable:
        options.executable.parent.mkdir(parents=True, exist_ok=True)
        options.executable.write_bytes(data)
    print(path.resolve())


if __name__ == '__main__':
    main()
