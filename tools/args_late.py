#!/usr/bin/env python3
"""FFXIII-2: arguments in registers, the very last step of the generated code (the Switch build only).

    python tools/args_late.py [--gen app/generated] [--out app/generated_args]

The base's generator can pass r3-r10, f1-f13 and lr of direct calls as C++ values (args_in_registers), but the steps of
tools/post_codegen.py do not know that form. So the same algorithm runs here on their finished text: this script writes the
steps' macros out as simple statements (the Switch build's meaning of each), tools/args_late.cpp converts the functions and
leaves alone every one with a statement it cannot read. app/generated stays as it is; app/CMakeLists.txt (FFNS_ARGS_LATE)
compiles app/generated_args/renut_recomp.*.cpp in place of its files. A call written with the name a hook may take
(sub_X, not __imp__sub_X) keeps the old form. -DFFNS_ARGS_POISON=ON (CMake) is the test: registers a function no longer
hands back are filled with garbage.
"""
import argparse
import glob
import os
import re
import subprocess
import sys
import tempfile
from multiprocessing import Pool

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

IND = re.compile(r'^\s*')
FLUSH = 'REX_CARD_FLUSH_G();'


def expand(line, leaf):
    """The simple lines of one line of a function's body."""
    body = line.rstrip('\r\n')
    code = body.split('//')[0].rstrip()
    s = code.strip()
    if not s:
        return [body]
    ind = IND.match(body).group(0)
    if leaf:
        if s.startswith('REX_LEAF_LOCAL(') and 'PPCVRegister' not in s:
            return []
        s = re.sub(r'REX_LEAF_(?:STORE|DEAD_R|DEAD_F)\(l_[rf]\d+, [rf]\d+\);\s*', '', s)
        s = re.sub(r'\bl_([rf]\d+)\b', r'ctx.\1', s)
        if not s:
            return []
    if s.startswith('REX_DEAD_DEF(') or s.startswith('REX_LR_WRITE_SAME('):
        # the whole statement is dropped only when it is the only one of the line
        return [] if balanced_call(s) else [ind + s]
    m = re.fullmatch(r'REX_LR_READ\((\w+)\);', s)
    if m:
        return [f'{ind}{m.group(1)}.u64 = ctx.lr;']
    m = re.fullmatch(r'REX_LR_WRITE\((\w+)\);', s)
    if m:
        return [f'{ind}ctx.lr = {m.group(1)}.u64;']
    m = re.fullmatch(r'REX_LOOP_LOCAL\(PPCRegister, (\w+), [\w.]+\);', s)
    if m:
        return [f'{ind}PPCRegister {m.group(1)}{{}};']
    m = re.fullmatch(r'REX_LOOP_IN\((\w+), (ctx\.[rf]\d+)\);', s)
    if m:
        return [f'{ind}{m.group(1)}.u64 = {m.group(2)}.u64;']
    m = re.fullmatch(r'REX_LOOP_OUT\((\w+), (ctx\.[rf]\d+)\);', s)
    if m:
        return [f'{ind}{m.group(2)}.u64 = {m.group(1)}.u64;']
    # returns with something before them
    m = re.fullmatch(r'(if \(.*\) )?\{?\s*(?:\{\s*)?((?:REX_CARD_FLUSH_G\(\);\s*)?)return;\s*(?:\}\s*)?\}?', s)
    if m and s != 'return;' and s.count('{') == s.count('}'):
        out = []
        if m.group(1):
            out.append(f'{ind}{m.group(1)}{{')
        if m.group(2):
            out.append(f'{ind}{FLUSH}')
        out.append(f'{ind}return;')
        if m.group(1):
            out.append(f'{ind}}}')
        return out
    # tail calls: a call and a return
    m = re.fullmatch(r'(\{ REX_CARD_FLUSH_G\(\); )?REX_MUSTTAIL return (\w+)\(ctx, base\);( \})?', s)
    if m and bool(m.group(1)) == bool(m.group(3)):
        return ([f'{ind}{FLUSH}'] if m.group(1) else []) + [f'{ind}{m.group(2)}(ctx, base);', f'{ind}return;']
    # a flush before a call stands on its own line
    m = re.fullmatch(r'\{ REX_CARD_FLUSH_G\(\); (.*;) \}((?: REX_R1_\w+\(\);)?)', s)
    if m and not m.group(1).startswith(('if ', 'goto ', 'return')):
        return [f'{ind}{FLUSH}', f'{ind}{m.group(1)}{m.group(2)}']
    m = re.fullmatch(r'\{ REX_CARD_FLUSH_G\(\); goto (loc_\w+); \}', s)
    if m:
        return [f'{ind}{FLUSH}', f'{ind}goto {m.group(1)};']
    m = re.fullmatch(r'(if \(.*\) )\{ REX_CARD_FLUSH_G\(\); goto (loc_\w+); \}', s)
    if m:
        return [f'{ind}{m.group(1)}{{', f'{ind}{FLUSH}', f'{ind}goto {m.group(2)};', f'{ind}}}']
    return [ind + s] if leaf or s != code.strip() else [body]


INDIRECT = re.compile(r'^(\s*)REX_CALL_INDIRECT_FUNC_AT\w*\(0x([0-9A-F]{8}), (\d+), ctr\.u32\);((?: REX_R1_\w+\(\);)?)$')
PROMOTED = {}  # (function, site): its usual targets


def promotions():
    """app/indirect_promotions_late.txt (the PC census of 2026-11-09, tools/indirect_promotions.py): the
    indirect calls that nearly always go to one or two functions. The targets no hook takes."""
    path = os.path.join(ROOT, 'app', 'indirect_promotions_late.txt')
    if not os.path.isfile(path):
        return {}
    sys.path.insert(0, os.path.join(ROOT, 'tools'))
    import direct_calls
    hooks = direct_calls.hooked()
    out = {}
    for line in open(path, encoding='utf-8'):
        w = line.split('#')[0].split()
        if len(w) >= 3:
            targets = [t for t in w[2:] if f'sub_{t}' not in hooks and f'__imp__sub_{t}' not in hooks and t not in hooks]
            if targets:
                out[w[0], int(w[1])] = targets
    return out


def promote(line):
    """An indirect call as direct calls of its usual targets, and the indirect call for any other."""
    m = INDIRECT.match(line.split('//')[0].rstrip())
    targets = PROMOTED.get((m.group(2), int(m.group(3)))) if m else None
    if not targets:
        return [line]
    ind, out = m.group(1), []
    for t in targets:
        out += [f'{ind}if (ctr.u32 == 0x{t}u) {{', f'{ind}\t__imp__sub_{t}(ctx, base);{m.group(4)}', f'{ind}}}']
    other = ' && '.join(f'ctr.u32 != 0x{t}u' for t in targets)
    return out + [f'{ind}if ({other}) {{', '\t' + line, f'{ind}}}']


def balanced_call(s):
    depth = 0
    for i, c in enumerate(s):
        if c == '(':
            depth += 1
        elif c == ')':
            depth -= 1
            if depth == 0:
                return s[i + 1:].strip() == ';'
    return False


LOCAL = re.compile(r'^\s*PPCRegister ([rf]\d+)\{\};$')


def own_names(body):
    """A function's own local rN gets another name: args_late.cpp makes locals of that name for the ctx registers."""
    names = {m.group(1) for b in body for m in [LOCAL.match(b)] if m}
    if not names:
        return body
    rx = re.compile(r'(?<![\w.])(' + '|'.join(sorted(names)) + r')\b')
    out = []
    for b in body:
        code, sep, note = b.partition('//')
        out.append(rx.sub(r'\1own', code) + sep + note)
    return out


START = re.compile(r'^(?:DEFINE_REX_FUNC\(\w+\) \{|static inline void inl_\w+\(PPCContext& __restrict REX_CTX_NAME, uint8_t\* base\) \{)\s*$')


def normalise(text):
    out, body, inside = [], [], False
    skip = None
    for line in text.split('\n'):
        line = line.rstrip('\r')
        if not inside:
            out.append(line)
            if START.match(line):
                inside, body = True, []
            continue
        if line == '}':
            leaf = any('REX_LEAF_LOCAL(PPCRegister' in b for b in body)
            body = [y for b in body for x in expand(b, leaf) for y in promote(x)]
            out.extend(own_names(body))
            out.append(line)
            inside = False
            continue
        # the interlocked forms: the Switch build has REX_INTERLOCKED
        if line.startswith('#if defined(REX_INTERLOCKED)'):
            skip = False
            continue
        if skip is not None and line.startswith('#else  // (tools/interlocked.py)'):
            skip = True
            continue
        if skip is not None and line.startswith('#endif  // (tools/interlocked.py)'):
            skip = None
            continue
        if skip:
            continue
        body.append(line)
    if inside:
        sys.exit('args_late: a function without its end')
    return '\n'.join(out)


def one(job):
    src, dst, promoted = job
    PROMOTED.update(promoted)
    text = open(src, encoding='utf-8', newline='').read()
    open(dst, 'w', encoding='utf-8', newline='').write(normalise(text))


def core():
    """The converter, built when it is not there or older than its source."""
    src = os.path.join(ROOT, 'tools', 'args_late.cpp')
    exe = os.path.join(ROOT, 'out', 'args_late' + ('.exe' if os.name == 'nt' else ''))
    if os.path.isfile(exe) and os.path.getmtime(exe) >= os.path.getmtime(src):
        return exe
    clang = 'C:/devkitPro/msys2/clang64/bin/clang++.exe'
    cxx = clang if os.path.isfile(clang) else 'g++'
    subprocess.run([cxx, '-std=c++20', '-O2', *(['-static'] if cxx == clang else []), '-I',
                    os.path.join(ROOT, 'sdk', 'thirdparty', 'fmt', 'include'), src, '-o', exe], check=True)
    return exe


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--gen', default=os.path.join(ROOT, 'app', 'generated'))
    ap.add_argument('--out', default=os.path.join(ROOT, 'app', 'generated_args'))
    a = ap.parse_args()
    files = glob.glob(os.path.join(a.gen, 'renut_recomp.*.cpp'))
    if not files:
        sys.exit(f'args_late: no generated files in {a.gen}')
    exe = core()
    os.makedirs(a.out, exist_ok=True)
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as tmp:
        plain, done = os.path.join(tmp, 'n'), os.path.join(tmp, 'o')
        os.makedirs(plain)
        promoted = promotions()
        with Pool() as p:
            p.map(one, [(f, os.path.join(plain, os.path.basename(f)), promoted) for f in files], 4)
        sites = sum(open(os.path.join(plain, n), encoding='utf-8').read().count('if (ctr.u32 != 0x') for n in os.listdir(plain))
        print(f'args_late: {sites} indirect calls with their usual targets called directly ({len(promoted)} listed)')
        subprocess.run([exe, plain, done], check=True)
        changed = 0
        for f in files:  # only what changed, so a build makes only that again
            name = os.path.basename(f)
            new = open(os.path.join(done, name), 'rb').read()
            to = os.path.join(a.out, name)
            if not os.path.isfile(to) or open(to, 'rb').read() != new:
                open(to, 'wb').write(new)
                changed += 1
    print(f'args_late: {changed} of {len(files)} files written into {a.out}')


if __name__ == '__main__':
    main()
