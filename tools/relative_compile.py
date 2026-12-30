#!/usr/bin/env python3
"""FFXIII-2: the Switch build's compiler launcher: every path inside the repository relative to the build folder.

GCC finds a function in a PGO profile by its source file's path as the command line spells it, too. With CMake's absolute
paths the profile in pgo-inplace/ fitted only the folder it was recorded in: a build in any other folder, so every build
from GitHub, lost most of it without a word. With "../../../app/src/x.cpp" the command is the same everywhere (the build
folder has to lie three levels down, app/out/<name>, as all of ours do). GCC names a profile's file by the object's, and
CMake puts a source outside its own folder under the whole path (or a hash, when that is long): -dumpdir gives it the
source's place in the repository instead.

    python relative_compile.py ROOT compiler args...        (app/CMakeLists.txt sets it as CMAKE_<LANG>_COMPILER_LAUNCHER)
"""
import os
import re
import subprocess
import sys


def relative(args, root, cwd):
    """args with ROOT (either kind of slash, any case of the drive) as the way there from cwd; not GCC's profile folders, nor
    macros (an #include of one looks from the source's folder)."""
    way = os.path.relpath(root, cwd).replace('\\', '/')
    here = os.path.relpath(cwd, root).replace('\\', '/')
    parts = [re.escape(p) for p in re.split(r'[\\/]+', root.rstrip('\\/'))]
    pattern = re.compile(r'[\\/]+'.join(parts) + r'(?=[\\/]|$)((?:[\\/]+' + r'[\\/]+'.join(map(re.escape, here.split('/'))) + r'(?=[\\/]|$))?)',
                         re.I if os.name == 'nt' else 0)

    def way_to(m):
        return '.' if m.group(1) else way
    return [a if a.startswith(('-fprofile-', '-D')) else pattern.sub(way_to, a) for a in args]


def dumpdir(args, root, cwd):
    """-dumpdir <the target's folder>/<the source's folder in the repository>/ for a compile with -o and -c, else nothing."""
    if '-c' not in args or '-o' not in args[:-1] or '-dumpdir' in args:
        return []
    target = re.match(r'(?:.*[\\/])?CMakeFiles[\\/][^\\/]+\.dir[\\/]', args[args.index('-o') + 1])
    if not target:
        return []
    source = os.path.abspath(os.path.join(cwd, args[args.index('-c') + 1]))
    base, mark = (cwd, 'b') if not os.path.relpath(source, cwd).startswith('..') else (root, 'r')
    folder = os.path.dirname(os.path.relpath(source, base)).replace('\\', '/')
    return ['-dumpdir', target.group(0).replace('\\', '/') + mark + '/' + (folder + '/' if folder else '')]


def main():
    root, args, cwd = os.path.abspath(sys.argv[1]), sys.argv[2:], os.getcwd()
    return subprocess.call([args[0]] + dumpdir(args[1:], root, cwd) + relative(args[1:], root, cwd))


if __name__ == '__main__':
    if len(sys.argv) == 2 and sys.argv[1] == '--test':
        r = relative(['-I/r x/app/../sdk/include', '-I/r x', '/r x/app/out/switch/CMakeFiles/a.hxx', '-c', '/r x/app/src/a.cpp', '-fprofile-use=/r x/pgo',
                      '-I/r xy/z', '-DX="/r x/app/q"'], '/r x', '/r x/app/out/switch')
        assert r == ['-I../../../app/../sdk/include', '-I../../..', './CMakeFiles/a.hxx', '-c', '../../../app/src/a.cpp', '-fprofile-use=/r x/pgo',
                     '-I/r xy/z', '-DX="/r x/app/q"'], r
        d = dumpdir(['-o', 'x/CMakeFiles/a.dir/r_x/sdk/src/h.cpp.o', '-c', '/r x/sdk/src/h.cpp'], '/r x', '/r x/app/out/switch')
        assert d == ['-dumpdir', 'x/CMakeFiles/a.dir/r/sdk/src/'], d
        d = dumpdir(['-o', 'CMakeFiles/a.dir/g.cpp.o', '-c', '/r x/app/out/switch/g.cpp'], '/r x', '/r x/app/out/switch')
        assert d == ['-dumpdir', 'CMakeFiles/a.dir/b/'], d
        print('ok')
        sys.exit(0)
    sys.exit(main())
