#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Validate and stage the seven retained Batch 16f binaries, without rebuilding."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import stat
import zipfile

LOCK = json.loads(Path(__file__).with_name('runtime-lock.json').read_text())


def require(ok, reason):
    if not ok:
        raise ValueError(reason)


def digest(path):
    h = hashlib.sha256()
    with path.open('rb') as f:
        for block in iter(lambda: f.read(1024 * 1024), b''):
            h.update(block)
    return h.hexdigest()


def verify(directory):
    require(directory.is_dir() and not directory.is_symlink(), 'Invalid runtime directory')
    require({p.name for p in directory.iterdir()} == set(LOCK['libraries']),
            'Unexpected runtime inventory')
    for name, record in LOCK['libraries'].items():
        p = directory / name
        st = p.lstat()
        require(stat.S_ISREG(st.st_mode) and st.st_size == record['size'],
                'Wrong runtime file: ' + name)
        require(digest(p) == record['sha256'], 'Runtime SHA-256 mismatch: ' + name)
        with p.open('rb') as f:
            h = f.read(20)
        require(h[:7] == b'\x7fELF\x02\x01\x01' and h[16:20] == b'\x03\x00\xb7\x00',
                'Not an AArch64 little-endian shared object: ' + name)


def stage(archive, directory):
    require(archive.is_file() and digest(archive) == LOCK['archive_sha256'],
            'Runtime archive SHA-256 mismatch')
    # Exclusive destination. On failure retain partial files for inspection;
    # verify rejects a partial stage. Never overwrite an earlier stage.
    directory.mkdir(mode=0o700, parents=False, exist_ok=False)
    with zipfile.ZipFile(archive) as z:
        for name, record in LOCK['libraries'].items():
            entry = 'runtime-bundle/device/lib/' + name
            matches = [i for i in z.infolist() if i.filename == entry]
            require(len(matches) == 1 and matches[0].file_size == record['size'],
                    'Invalid archive entry: ' + name)
            with z.open(matches[0]) as src, (directory / name).open('xb') as dst:
                shutil.copyfileobj(src, dst, 1024 * 1024)
            (directory / name).chmod(0o444)
    verify(directory)


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    sub = p.add_subparsers(dest='mode', required=True)
    s = sub.add_parser('stage')
    s.add_argument('archive', type=Path)
    s.add_argument('directory', type=Path)
    s = sub.add_parser('verify')
    s.add_argument('directory', type=Path)
    a = p.parse_args()
    if a.mode == 'stage':
        stage(a.archive, a.directory)
    else:
        verify(a.directory)
    print('RUSTICL_RUNTIME_HASHES_VERIFIED (7 ARM64 libraries)')
