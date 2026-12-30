#!/usr/bin/env python3
"""FFXIII-2: the PGO profile for another release of the same GCC.

GCC reads a profile only when its version word is its own ("B61*" = 16.1), although 16.2 counts the same way: devkitPro's update
from 16.1 to 16.2 would have made every new build a slower one without a word. This copies the profile with the word changed. A
function the other release sees differently is left out by GCC itself (it compares each function's shape). Another major
release: no copy, exit 1 (its counters may mean something else).

    python tools/pgo_for_gcc.py PROFILE_FOLDER GCC_VERSION OUT_FOLDER          prints the folder to use
"""
import glob
import os
import shutil
import sys


def word(version):
    major, minor = (int(p) for p in version.split('.')[:2])
    return bytes([ord('A') + major // 10, ord('0') + major % 10, ord('0') + minor, ord('*')])[::-1]


def main():
    profile, version, out = sys.argv[1:4]
    files = glob.glob(os.path.join(glob.escape(profile), '*.gcda'))
    if not files:
        sys.exit(f'pgo_for_gcc: no profile in {profile}')
    want, have = word(version), open(files[0], 'rb').read(8)[4:8]
    if want == have:
        print(profile)
        return
    if want[2:] != have[2:]:
        sys.exit(f'pgo_for_gcc: the profile is of GCC {have[::-1].decode()}, this is {want[::-1].decode()}: another major release')
    shutil.rmtree(out, ignore_errors=True)
    shutil.copytree(profile, out)
    for f in glob.glob(os.path.join(glob.escape(out), '*.gcda')):
        with open(f, 'r+b') as g:
            data = g.read(8)
            assert data[:4] == b'adcg' and data[4:8] == have, f
            g.seek(4)
            g.write(want)
    print(out)


if __name__ == '__main__':
    main()
