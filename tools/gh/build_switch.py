#!/usr/bin/env python3
"""Builds the Switch version of Final Fantasy XIII-2 from YOUR OWN game files on Linux or macOS: the same steps as
tools/gh/build_switch.ps1 (Windows). Started by build_switch.sh, which first fetches the tools and their Python.

    ./build_switch.sh --iso "/games/Final Fantasy XIII-2 (Europe).iso" --update /games/tu0000000b_00000000 [--dlc /games/dlc]
    (without options it asks for the paths)

Your files are only read and never uploaded. The result is SD/switch/ffxiii2-nx: copy the folder "switch" to the root of
the SD card. Each step leaves work/steps/<step>.ok; a run goes on after the last finished one (--from STEP redoes from there).
Steps: tools, extract, codegen, shaders, cache, switch, package, sdcard, cleanup.
"""
import argparse
import hashlib
import os
import re
import shutil
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
MAC = sys.platform == 'darwin'
STEPS = ['tools', 'extract', 'codegen', 'shaders', 'cache', 'switch', 'package', 'sdcard', 'cleanup']
MODULES = ['default', 'z0070', 'z0130', 'z0160', 'z0161']
# The known-good inputs: the EU disc's default.xex and title update 6's default.xexp.
XEX_SHA = '645745df61ea4466157dda317e0191424ccd47db46ee10f54c79db340dcdfe3b'
XEXP_SHA = '8d48ccf8aabff2da2a1da3e4e4315fcb765007ac0c4d293880874f7464224029'
# By name, not the group switch-dev: its devkitA64-gdb asks for a newer compiler than devkitPro has for Apple Silicon (2026-12-30).
DKP_PACKAGES = ['devkita64-gcc', 'devkita64-binutils', 'devkita64-newlib', 'devkita64-rules', 'libnx', 'deko3d', 'switch-tools', 'general-tools',
                'switch-zlib', 'switch-libzstd']
MADE = ['out', 'app/out', 'app/generated', 'app/generated_args', 'app/generated_zones', 'sdk/out']  # what a build makes


def repo(*parts):
    return os.path.join(REPO, *parts)


def say(text):
    print(f'\033[36m== {text}\033[0m' if sys.stdout.isatty() else f'== {text}', flush=True)


def note(text):
    print(f'   {text}', flush=True)


def fail(text):
    sys.exit(f'!! {text}')


def sha256(path):
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        while block := f.read(1 << 20):
            h.update(block)
    return h.hexdigest()


def memory_gb():
    return os.sysconf('SC_PAGE_SIZE') * os.sysconf('SC_PHYS_PAGES') >> 30


def remove(path):
    """Deletes a file or folder this build made; a link only as the link."""
    if os.path.islink(path) or os.path.isfile(path):
        os.remove(path)
    elif os.path.isdir(path):
        shutil.rmtree(path)


def copy_tree(src, dst, keep=()):
    """Every file of src into dst (nothing there is deleted); the names in keep stay as they are when they exist."""
    for folder, _, files in os.walk(src):
        to = os.path.normpath(os.path.join(dst, os.path.relpath(folder, src)))
        os.makedirs(to, exist_ok=True)
        for f in files:
            a, b = os.path.join(folder, f), os.path.join(to, f)
            if f in keep and os.path.exists(b):
                note(f'your {f} there is kept')
            elif not (os.path.exists(b) and os.path.getsize(a) == os.path.getsize(b) and os.path.getmtime(a) == os.path.getmtime(b)):
                shutil.copy2(a, b)


class Build:
    def __init__(self, a):
        self.a = a
        self.out = os.path.abspath(a.out or repo('SD'))
        self.work = os.path.abspath(a.work or repo('work'))
        self.host = os.path.abspath(a.host_tools or repo('.tools', 'host'))
        self.sd = os.path.join(self.out, 'switch', 'ffxiii2-nx')
        self.logs = repo('logs', time.strftime('build_%Y%m%d_%H%M%S'))
        for d in (self.sd, os.path.join(self.work, 'steps'), self.logs):
            os.makedirs(d, exist_ok=True)
        self.iso_folder = os.path.isdir(a.iso)
        self.disc = a.iso if self.iso_folder else '' if a.no_game_files else os.path.join(self.sd, 'game_root')
        self.tu = os.path.join(self.work, 'tu') if a.no_game_files else os.path.join(self.sd, 'update')
        self.assets = os.path.join(self.work, 'codegen_assets')
        self.cores = os.cpu_count() or 4
        ram = memory_gb()
        self.jobs = a.jobs or max(1, min(self.cores, ram // 2))
        self.scan_jobs = max(1, min(self.cores, ram // 3))
        note(f'computer: {self.cores} cores, {ram} GB memory -> {self.jobs} compile jobs, {self.scan_jobs} archive scans')
        self.env = dict(os.environ, PYTHONUTF8='1')
        if a.from_step:
            for s in STEPS[STEPS.index(a.from_step):]:
                remove(self.mark(s))

    def mark(self, step):
        return os.path.join(self.work, 'steps', step + '.ok')

    def need_free(self, gb, why):
        for p in {REPO, self.work, self.out}:
            free = shutil.disk_usage(p).free >> 30
            if free < gb:
                fail(f'only {free} GB free on the drive of {p}; {why} needs about {gb} GB. Free some space, then run again (it goes on where it stopped).')

    def run(self, what, log, args, cwd=REPO, env=None, may_fail=False):
        """A program with its output in the log of that name; stops the build when it fails."""
        path = os.path.join(self.logs, log)
        with open(path, 'a', encoding='utf-8') as f:
            f.write(f'\n$ {" ".join(args)}\n')
            f.flush()
            code = subprocess.run(args, cwd=cwd, env=dict(self.env, **(env or {})), stdin=subprocess.DEVNULL, stdout=f, stderr=subprocess.STDOUT).returncode
        if code and not may_fail:
            with open(path, encoding='utf-8', errors='replace') as f:
                print(''.join(f.readlines()[-25:]))
            fail(f'{what} failed (exit {code}): {path}')
        return code

    def py(self, what, log, args, **k):
        return self.run(what, log, [sys.executable, *args], **k)

    # ---- 1. tools ----------------------------------------------------------------------------------------------------
    def devkitpro(self):
        """The folder of a devkitPro with everything the build needs, or None."""
        for root in (self.a.devkitpro, os.environ.get('DEVKITPRO'), '/opt/devkitpro'):
            if root and all(os.path.exists(os.path.join(root, f)) for f in (
                    'devkitA64/bin/aarch64-none-elf-gcc', 'libnx/lib/libnx.a', 'libnx/lib/libdeko3d.a', 'tools/bin/elf2nro',
                    'tools/bin/nacptool', 'portlibs/switch/lib/libz.a', 'portlibs/switch/lib/libzstd.a')):
                return os.path.abspath(root)
        return None

    def step_tools(self):
        if self.devkitpro():
            return
        pacman = shutil.which('dkp-pacman') or next((p for p in ('/opt/devkitpro/pacman/bin/pacman',) if os.path.exists(p)), None) \
            or (shutil.which('pacman') if subprocess.run('grep -q dkp-libs /etc/pacman.conf 2>/dev/null', shell=True).returncode == 0 else None)
        first = []
        if not pacman and MAC:
            first = ['curl -fL -o /tmp/devkitpro-pacman-installer.pkg https://github.com/devkitPro/pacman/releases/latest/download/devkitpro-pacman-installer.pkg',
                     'sudo installer -pkg /tmp/devkitpro-pacman-installer.pkg -target /']
            pacman = '/opt/devkitpro/pacman/bin/pacman'
        elif not pacman and shutil.which('apt-get'):
            first = ['wget -O /tmp/install-devkitpro-pacman https://apt.devkitpro.org/install-devkitpro-pacman',
                     'chmod +x /tmp/install-devkitpro-pacman', 'sudo /tmp/install-devkitpro-pacman']
            pacman = 'dkp-pacman'
        elif not pacman:
            fail('devkitPro is missing (the Switch compiler). Install its pacman as https://devkitpro.org/wiki/devkitPro_pacman says for your system, '
                 f'then: sudo dkp-pacman -S {" ".join(DKP_PACKAGES)}; then run this again.')
        commands = first + [f'sudo {pacman} -Sy', f'sudo {pacman} -S --needed --noconfirm {" ".join(DKP_PACKAGES)}']
        say('tools: devkitPro (the Switch compiler, about 1 GB) is missing. These commands install it (sudo asks for your password):')
        for c in commands:
            print('     ' + c)
        if not self.a.yes and (not sys.stdin.isatty() or input('   Run them now? [y/N] ').strip().lower() not in ('y', 'yes', 'j', 'ja')):
            fail('run the commands above yourself, then start the build again')
        for c in commands:
            if subprocess.run(c, shell=True).returncode:
                fail(f'"{c}" failed. Install devkitPro as https://devkitpro.org/wiki/Getting_Started says (packages: {" ".join(DKP_PACKAGES)}), then start this again.')
        if not self.devkitpro():
            fail('devkitPro is still incomplete: ' + ', '.join(DKP_PACKAGES) + ' are needed (another place than /opt/devkitpro: --devkitpro)')

    def prepare(self):
        """What every run needs: the environment, the icon, the host tools where the repository's scripts look for them."""
        self.dkp = self.devkitpro() or fail('the tools step did not finish: run again with --from tools')
        import cmake
        import ninja
        self.cmake, self.ninja = os.path.join(cmake.CMAKE_BIN_DIR, 'cmake'), os.path.join(ninja.BIN_DIR, 'ninja')
        self.env.update(DEVKITPRO=self.dkp, ZSTD=os.path.join(self.host, 'zstd'), REXSDK_DIR=repo('sdk'), PATH=self.host + os.pathsep + self.env['PATH'])
        gcc = os.path.join(self.dkp, 'devkitA64/bin/aarch64-none-elf-gcc')
        self.gcc = subprocess.run([gcc, '-dumpfullversion'], capture_output=True, text=True).stdout.strip()
        note(f'devkitPro {self.dkp} (GCC {self.gcc})')
        self.icon = ''
        if self.a.icon:  # right away: a picture that cannot be read stops the build now, not after two hours
            self.icon = os.path.join(self.work, 'nro_icon.jpg')
            self.py('converting the icon picture', 'icon.log', [os.path.join(HERE, 'make_icon.py'), self.a.icon, self.icon, '--mode', self.a.icon_mode])
        for name, folder in (('uam', 'out/deko3d_tools/uam-build'), ('spirv-cross', 'out/deko3d_tools/spirv-cross-build'), ('args_late', 'out'),
                             ('fnv1a64.so', 'out'), ('glslangValidator', 'out/glslang/StandAlone')):
            os.makedirs(repo(folder), exist_ok=True)
            shutil.copy(os.path.join(self.host, name), repo(folder))  # (not copy2: tools/args_late.py builds an older one again)

    # ---- 2. extract --------------------------------------------------------------------------------------------------
    def step_extract(self):
        self.need_free(8 if self.a.no_game_files or self.iso_folder else 17, 'extracting the game and the build')
        os.makedirs(self.assets, exist_ok=True)
        os.makedirs(self.tu, exist_ok=True)
        iso_tool = os.path.join(HERE, 'iso_tool.py')
        if self.disc:
            if not self.iso_folder:
                say(f'extract: {self.a.iso} -> {self.disc} (about 8.7 GB: the game files for the SD card)')
                self.py('extracting the disc image', 'extract.log', [iso_tool, 'extract', self.a.iso, self.disc])
            for m in MODULES:
                if not os.path.isfile(os.path.join(self.disc, m + '.xex')):
                    fail(f"no {m}.xex in {self.disc} (not Final Fantasy XIII-2's disc?)")
                shutil.copy(os.path.join(self.disc, m + '.xex'), self.assets)
        else:
            say(f'extract: the five game modules from {self.a.iso} (--no-game-files: the rest stays out of the SD folder)')
            self.py('extracting the game modules', 'extract.log', [iso_tool, 'extract', self.a.iso, self.assets, '--only', *(m + '.xex' for m in MODULES)])
        say(f'extract: the title update -> {self.tu}')
        if os.path.isdir(self.a.update):
            if os.path.realpath(self.a.update) != os.path.realpath(self.tu):
                copy_tree(self.a.update, self.tu)
        else:
            self.py('extracting the title update', 'extract.log', [repo('tools', 'stfs_extract.py'), self.a.update, self.tu])
        for f in self.patches():
            shutil.copy(f, self.assets)
        xex, xexp = os.path.join(self.assets, 'default.xex'), os.path.join(self.assets, 'default.xexp')
        if not os.path.isfile(xexp):
            fail(f'no default.xexp in the title update {self.a.update} (not title update 6?)')
        for path, want, what in ((xex, XEX_SHA, "the Europe disc's"), (xexp, XEXP_SHA, "title update 6's")):
            if not self.a.skip_hash_check and sha256(path) != want:
                fail(f'{os.path.basename(path)} is not {what} (SHA-256 {sha256(path)}). Only the EU disc with title update 6 is supported (--skip-hash-check to try anyway).')

    def patches(self):
        """The title update's executable patches (default.xexp, z*.xexp)."""
        return [os.path.join(d, f) for d, _, files in os.walk(self.tu) for f in files if f.lower() in [m + '.xexp' for m in MODULES]]

    # ---- 3. codegen --------------------------------------------------------------------------------------------------
    def step_codegen(self):
        self.need_free(5, 'the code generation')
        say('codegen: default.xex + the four zone modules -> app/generated (about 20-40 minutes)')
        link = repo('app', 'assets')
        if os.path.exists(link) and not os.path.islink(link):
            fail('app/assets exists and is not a link made by this script: move it away yourself')
        remove(link)
        os.symlink(self.assets, link)
        for d in ('app/generated', 'app/generated_zones'):
            remove(repo(d))
        env = {'REXGLUE_DUMP_IMAGE': repo('out', 'renut_image.bin'), 'REX_MAX_JUMP_TABLE_ENTRIES': '1024'}
        for z in MODULES[1:]:
            note(f'codegen default.xex + {z}.xex')
            self.run(f'the code generator ({z})', f'codegen_{z}.log', [os.path.join(self.host, 'rexglue'), 'codegen', 'renut_manifest.toml', '--target', z, '--ignore-stamp'],
                     cwd=repo('app'), env=env)
        self.py('the module lists', 'codegen_modules.log', [repo('tools', 'ffxiii2_post_codegen_modules.py'), repo('app')])
        os.makedirs(repo('app', 'generated', 'hot'), exist_ok=True)
        note('the optimising post passes')
        self.py('the post passes', 'post_codegen.log', [repo('tools', 'post_codegen.py')])
        # As in the build tested on the console: every return address is stored (renut_config.toml: elide_lr_stores = false).
        self.py('the return addresses', 'post_codegen.log', [repo('tools', 'dead_lr_stores.py'), '--gen', repo('app', 'generated'), '--restore'])
        self.py('the hook check (a hooked function is called past its hook)', 'post_codegen.log', [repo('tools', 'hook_bypass_check.py')])

    # ---- 4. + 5. shaders, cache -------------------------------------------------------------------------------------
    def store(self):
        """The shader store: the translated shaders and the shader cache depend only on the game files, the DLC and the shader tools, not
        on the port's code. They are kept outside the repository; the next build with the same ones copies them back (seconds, not hours)."""
        if self.a.no_shader_store or self.a.skip_hash_check:
            return ''
        parts = [XEX_SHA, XEXP_SHA, sys.platform]
        for f in self.dlc_files():
            parts.append(f'{os.path.basename(f)}:{os.path.getsize(f)}')
        files = ['tools/deko3d_shaders.py', 'tools/deko3d_glsl.py', 'tools/deko3d_glsl_opt.py', 'tools/deko3d_shader_package.py', 'tools/renut_early_alpha.py',
                 'tools/renut_switch_shader_cache.py', 'tools/deko3d_variant_cache.py', 'tools/deko3d_dksh_dict.py', 'tools/renut_shader_dump.py',
                 'tools/pgr3_no_fallthrough.py', 'tools/ffxiii2_scan_shaders.py', 'app/config/ffxiii2/embedded_shaders.txt',
                 'app/config/ffxiii2/shader_variants.txt', 'app/thirdparty/reblue-XenosRecomp/XenosRecomp/shader_common.h']
        for f in [repo(f) for f in files] + [os.path.join(self.host, f) for f in ('XenosRecomp', 'spirv-cross', 'uam')]:
            parts.append(sha256(f))
        base = os.environ.get('FFX_SHADER_STORE') or os.path.expanduser('~/Library/Caches/FFXIII-2-NX-Builder' if MAC else '~/.cache/ffxiii-2-nx-builder')
        return os.path.join(base, hashlib.sha256('|'.join(parts).encode()).hexdigest()[:24])

    def dlc_files(self):
        if not self.a.dlc:
            return []
        if os.path.isfile(self.a.dlc):
            return [self.a.dlc]
        return sorted(os.path.join(self.a.dlc, f) for f in os.listdir(self.a.dlc) if os.path.isfile(os.path.join(self.a.dlc, f)) and not f.startswith('.'))

    def from_store(self):
        store = self.store()
        if store and self.a.from_step not in ('shaders', 'cache') and os.path.exists(os.path.join(store, 'complete.ok')):
            say(f'shaders + cache: from the shader store ({store})')
            copy_tree(os.path.join(store, 'renut_switch'), repo('app/out/renut_switch'))
            for f in ('deko3d_glsl.bin', 'deko3d_shaders.bin'):
                shutil.copy(os.path.join(store, f), self.sd)
            for s in ('shaders', 'cache'):
                self.done(s)

    def step_shaders(self):
        self.need_free(6, 'the shader translation')
        dump, scan, given = repo('out/renut_shader_dump'), repo('out/shader_scan'), repo('out/deko3d_input')
        work, package = repo('out/deko3d_shaders'), 'app/out/renut_switch'
        for d in (dump, scan, given, work):
            remove(d)
            os.makedirs(d)
        say('shaders: the containers in default.xex and in the game files')
        self.py('the shader dump', 'shader_dump.log', [repo('tools', 'renut_shader_dump.py'), '--image', repo('out', 'renut_image.bin'), '--out', dump])
        # The shaders the NRO carries built in (by hash): empty placeholders, read by name only (deko3d_shader_package.py --only).
        with open(repo('app/config/ffxiii2/embedded_shaders.txt')) as f:
            for name in f.read().split():
                open(os.path.join(dump, name + '.bin'), 'ab').close()
        scanner = [repo('tools', 'ffxiii2_scan_shaders.py'), '--out', scan, '--jobs', str(self.scan_jobs)]
        if self.disc:
            self.py('scanning the disc files', 'shader_scan.log', [*scanner, 'alba_data'], cwd=self.disc)
        else:
            self.py('scanning the disc image', 'shader_scan.log', [os.path.join(HERE, 'iso_tool.py'), 'scan', self.a.iso, '--out', scan, '--jobs', str(self.scan_jobs)])
        self.py('scanning the title update', 'shader_scan.log', [*scanner, os.path.basename(self.tu)], cwd=os.path.dirname(self.tu))
        dlc_x = os.path.join(self.work, 'dlc_x')
        for k, f in enumerate(self.dlc_files(), 1):
            os.makedirs(os.path.join(dlc_x, f'd{k}'), exist_ok=True)
            if self.py('extracting the DLC', 'dlc_extract.log', [repo('tools', 'stfs_extract.py'), f, os.path.join(dlc_x, f'd{k}')], may_fail=True):
                note(f'!! {os.path.basename(f)} is not an Xbox 360 package (left out of the shader scan; still copied to the SD folder)')
                continue
            self.py('scanning the DLC', 'shader_scan.log', [*scanner, f'd{k}'], cwd=dlc_x)
        remove(dlc_x)
        for folder, prefix in ((dump, ''), (scan, 'scan_')):
            for f in os.listdir(folder):
                if f.startswith(prefix) and os.path.getsize(os.path.join(folder, f)):
                    shutil.copy(os.path.join(folder, f), given)
        say(f'shaders: {len(os.listdir(given))} files of them -> HLSL -> SPIR-V -> GLSL -> the packages (about 30-90 minutes)')
        # As tools/switch_shaders.ps1 -Scan.
        early, spirv = os.path.join(work, 'early_alpha_hlsl'), os.path.join(work, 'spirv')
        os.makedirs(early)
        os.makedirs(spirv)
        common, xenos = repo('app/thirdparty/reblue-XenosRecomp/XenosRecomp/shader_common.h'), os.path.join(self.host, 'XenosRecomp')
        allow = {'BANJO_ALLOW_SHADER_FAILURES': '1'}  # a shader DXC refuses is left out (listed), not fatal
        log = 'shaders.log'
        self.run('XenosRecomp (first pass)', log, [xenos, given, os.path.join(work, 'early_alpha_pass1.cpp'), common, early], env={**allow, 'BANJO_HLSL_DUMP_ONLY': '1'})
        self.py('renut_early_alpha.py', log, [repo('tools', 'renut_early_alpha.py'), early])
        self.py('pgr3_no_fallthrough.py', log, [repo('tools', 'pgr3_no_fallthrough.py'), early, '--hash-file', repo('tools', 'pgr3_no_fallthrough_hashes.txt')])
        self.run('XenosRecomp (SPIR-V)', log, [xenos, given, os.path.join(work, 'shader_cache_deko3d.cpp'), common],
                 env={**allow, 'BANJO_HLSL_OVERRIDE': early, 'BANJO_DEKO3D_SPIRV_DIR': spirv})
        glsl, opt = os.path.join(work, 'glsl'), os.path.join(work, 'glsl_opt')
        self.py('deko3d_shaders.py', log, [repo('tools', 'deko3d_shaders.py'), '--spirv', spirv, '--out', work, '--jobs', str(self.cores)], env=allow)
        self.py('deko3d_glsl_opt.py', log, [repo('tools', 'deko3d_glsl_opt.py'), '--in', glsl, '--out', opt], env=allow)
        pack = [repo('tools', 'deko3d_shader_package.py'), '--glsl', opt, '--out', package]
        self.py('the shader package', log, pack, env=allow)
        shutil.copy(repo(package, 'deko3d_glsl.bin'), os.path.join(self.sd, 'deko3d_glsl.bin'))
        self.py("the NRO's shader package", log, [*pack, '--only', dump], env=allow)
        self.py("the NRO's shader table", log, [repo('tools', 'renut_switch_shader_cache.py'), '--cpp', os.path.join(work, 'shader_cache_deko3d.cpp'), '--all'], env=allow)
        for f in ('deko3d_glsl_switch.cpp', 'shader_cache_switch.cpp'):
            if not os.path.isfile(repo(package, f)):
                fail(f'the shader step did not make {package}/{f} ({self.logs}/{log})')
        for d in (given, scan, early, spirv, glsl):
            remove(d)

    def step_cache(self):
        self.need_free(6, 'the shader cache')
        say('cache: the variants of the recorded play-throughs + every generic variant (about 30-90 minutes)')
        work = repo('out/deko3d_shaders')
        recorded, words, final = (os.path.join(work, f) for f in ('cache_recorded.bin', 'dksh.dict', 'deko3d_shaders.bin'))
        a = [repo('tools', 'deko3d_variant_cache.py'), '--import-variants', repo('app/config/ffxiii2/shader_variants.txt')]
        lists = repo('app/config/ffxiii2/pipeline_lists')
        for f in sorted(os.listdir(lists)):
            a += ['--list', os.path.join(lists, f)]
        a += ['--shipped-only', '--res-copies', '--glsl', os.path.join(work, 'glsl_opt'), '--jobs', str(self.cores)]
        # First the recorded ones; from them the dictionary the console unpacks with; then all of them, packed (2 GB -> 0.6 GB).
        self.py('the shader cache (recorded)', 'cache.log', [*a, '--out', recorded])
        self.py('the shader cache (dictionary)', 'cache.log', [repo('tools', 'deko3d_dksh_dict.py'), recorded, words])
        self.py('the shader cache', 'cache.log', [*a, '--generic', '--merge', recorded, '--dksh-dict', words, '--out', final])
        shutil.copy(final, self.sd)
        store = self.store()
        if store:
            copy_tree(repo('app/out/renut_switch'), os.path.join(store, 'renut_switch'))
            for f in ('deko3d_glsl.bin', 'deko3d_shaders.bin'):
                shutil.copy(os.path.join(self.sd, f), store)
            open(os.path.join(store, 'complete.ok'), 'w').close()
            note(f'shader store: kept for the next build ({store}; about 0.8 GB, delete it whenever you like)')
        remove(work)

    # ---- 6. switch ---------------------------------------------------------------------------------------------------
    def step_switch(self):
        self.need_free(5, 'the Switch build')
        pgo = ''
        if not self.a.no_pgo:
            r = subprocess.run([sys.executable, repo('tools/pgo_for_gcc.py'), repo('pgo-inplace'), self.gcc, repo('out/pgo')], capture_output=True, text=True)
            pgo = r.stdout.strip()
            if r.returncode:
                note(f'!! {r.stderr.strip()}. This build goes without the speed profile (a slower game).')
        say(f'switch: the NRO (devkitA64, LTO{" + PGO" if pgo else ""}; about 30-60 minutes, {self.jobs} jobs)')
        build = repo('app/out/switch')
        remove(build)
        cfg = [self.cmake, '-S', repo('app'), '-B', build, '-G', 'Ninja', f'-DCMAKE_MAKE_PROGRAM={self.ninja}', '-DCMAKE_BUILD_TYPE=Release', '-DKATAMARI_RENUT_HOOKS=ON',
               f'-DCMAKE_TOOLCHAIN_FILE={repo("tools/switch/cmake/switch-devkitA64.cmake")}', f'-DREXSDK_DIR={repo("sdk")}',
               f'-DREXGLUE_SWITCH_NVK_SDK={self.dkp}/portlibs/switch', f'-DPYTHON_EXECUTABLE={sys.executable}', f'-DPython3_EXECUTABLE={sys.executable}',
               f'-DBANJO_GLSLANG_VALIDATOR={repo("out/glslang/StandAlone/glslangValidator")}', f'-DRENUT_DXC_TOOL={os.path.join(self.host, "dxc")}', '-DSASRT_HOT_GUARD_FORMS=OFF', '-DSASRT_HOT_IN_PLACE=ON',
               '-DBANJO_RENUT_RELEASE_SHADERS=OFF', '-DBANJO_SWITCH_LTO=ON', f'-DBANJO_SWITCH_LTO_JOBS={self.jobs}', f'-DFFXIII2_NRO_ICON={self.icon}']
        if pgo:
            cfg += ['-DBANJO_PGO=use', f'-DBANJO_PGO_DIR_IN_PLACE={pgo}']
        self.run('configuring the Switch build', 'switch_configure.log', cfg)
        if not shutil.which('make'):
            note('!! no "make" on this computer: GCC optimises on one core only at the end (much slower). ' + ('xcode-select --install' if MAC else 'Install the package "make"') + ' helps.')
        self.run('the Switch build', 'switch_build.log', [self.cmake, '--build', build, '-j', str(self.jobs)])
        shutil.copy(os.path.join(build, 'renut.nro'), os.path.join(self.sd, 'ffxiii2.nro'))

    # ---- 7. - 9. package, sdcard, cleanup ----------------------------------------------------------------------------
    def step_package(self):
        say(f'package: {self.sd}')
        if not os.path.exists(os.path.join(self.sd, 'ffxiii2.toml')):
            shutil.copy(repo('app/ffxiii2_switch.toml'), os.path.join(self.sd, 'ffxiii2.toml'))
        shutil.copy(repo('LICENSE'), os.path.join(self.sd, 'LICENSE.txt'))
        shutil.copy(repo('THIRD_PARTY_NOTICES.md'), self.sd)
        if self.a.dlc:
            os.makedirs(os.path.join(self.sd, 'dlc'), exist_ok=True)
            for f in self.dlc_files():
                shutil.copy(f, os.path.join(self.sd, 'dlc'))
        root = os.path.join(self.sd, 'game_root')
        if self.iso_folder and not self.a.no_game_files:
            self.need_free(10, 'copying the game files')
            say('package: copying your disc files into the SD folder (about 8.7 GB)')
            copy_tree(self.a.iso, root)
        # The runtime loads a module's patch as its sibling "game:\<name>.xexp": the patches must also lie beside the disc's .xex files.
        os.makedirs(root, exist_ok=True)
        for f in self.patches():
            shutil.copy(f, root)

    def step_sdcard(self):
        if self.a.sd_card:
            size = sum(os.path.getsize(os.path.join(d, f)) for d, _, files in os.walk(self.sd) for f in files)
            free = shutil.disk_usage(self.a.sd_card).free
            to = os.path.join(self.a.sd_card, 'switch', 'ffxiii2-nx')
            if free < size and not os.path.isdir(to):
                fail(f'only {free >> 30} GB free on {self.a.sd_card}, the SD folder needs {(size >> 30) + 1} GB')
            say(f'sdcard: copying the SD folder to {to} (nothing there is deleted)')
            copy_tree(self.sd, to, keep=('ffxiii2.toml',))
            os.sync()

    def step_cleanup(self):
        if self.a.keep_work:
            return
        say('cleanup: the files the build made (only the SD folder, the tools and the logs stay)')
        if os.path.islink(repo('app/assets')):
            os.remove(repo('app/assets'))
        for d in [repo(d) for d in MADE] + [os.path.join(self.work, d) for d in ('codegen_assets', 'tu', 'dlc_x', 'nro_icon.jpg')]:
            remove(d)

    def done(self, step):
        with open(self.mark(step), 'w') as f:
            f.write(time.strftime('%Y-%m-%d %H:%M:%S\n'))
        note(f'{step} done {time.strftime("%H:%M:%S")}')

    def all(self):
        for step in STEPS:
            if step == 'extract':
                self.prepare()
            if step == 'shaders' and not os.path.exists(self.mark(step)):
                self.from_store()
            if not os.path.exists(self.mark(step)):
                getattr(self, 'step_' + step)()
                self.done(step)
        if not self.a.keep_work:
            remove(os.path.join(self.work, 'steps'))
        nro = os.path.join(self.sd, 'ffxiii2.nro')
        say(f'done: {self.out} (NRO {os.path.getsize(nro) / 1048576:.1f} MB, SHA-256 {sha256(nro)})')
        print('Copied to the SD card.' if self.a.sd_card else 'Copy the folder "switch" in it to the root of your SD card.')
        print('Start the game from the Homebrew Menu in title-takeover mode (hold R while starting any game), not from the album.')
        if self.a.no_game_files:
            print("Your game files must already be on the card (switch/ffxiii2-nx/game_root and update).")
        print(f'Logs: {self.logs}')


def ask(text):
    """A path typed or dropped into the terminal (quotes and backslashes of the shell taken off)."""
    answer = input(text + ': ').strip()
    if len(answer) > 1 and answer[0] == answer[-1] and answer[0] in '\'"':
        return answer[1:-1]
    return re.sub(r'\\(.)', r'\1', answer)


def main():
    ap = argparse.ArgumentParser(prog='build_switch.sh', description="Builds the Switch version of Final Fantasy XIII-2 from your own game files.")
    ap.add_argument('--iso', help='your disc image of Final Fantasy XIII-2 (Europe), or a folder with its files')
    ap.add_argument('--update', help='title update 6: the file tu0000000b_00000000, or a folder with its files')
    ap.add_argument('--dlc', help='your DLC package, or a folder of them')
    ap.add_argument('--icon', help="any picture for the NRO's icon (default: icon.* in this folder)")
    ap.add_argument('--icon-mode', choices=['fit', 'fill', 'stretch'], default='fit')
    ap.add_argument('--sd-card', help='your SD card: the finished folder is copied there')
    ap.add_argument('--no-game-files', action='store_true', help='leave the game files out of the SD folder (they are on the card already)')
    ap.add_argument('--out', help='where the SD folder goes (default: SD in this folder)')
    ap.add_argument('--work', help='temporary files (default: work in this folder)')
    ap.add_argument('--devkitpro', help='an installed devkitPro (default: $DEVKITPRO, /opt/devkitpro)')
    ap.add_argument('--host-tools', help=argparse.SUPPRESS)
    ap.add_argument('--jobs', type=int, default=0, help='compile jobs (default: the cores, at most half the memory in GB)')
    ap.add_argument('--no-pgo', action='store_true', help='without the speed profile (a slower game)')
    ap.add_argument('--no-shader-store', action='store_true', help='translate the shaders again, keep no copy of them')
    ap.add_argument('--keep-work', action='store_true', help='keep the build folders')
    ap.add_argument('--skip-hash-check', action='store_true')
    ap.add_argument('--yes', action='store_true', help='install devkitPro without asking')
    ap.add_argument('--from', dest='from_step', choices=STEPS, help='redo from this step')
    a = ap.parse_args()
    if not a.iso:
        print('Final Fantasy XIII-2 for the Switch: build from your own game files.\nType the paths, or drop the files into this window.')
        a.iso = ask('Your disc image (.iso) of Final Fantasy XIII-2 (Europe), or the folder with its files')
        a.update = a.update or ask('Title update 6 (the file tu0000000b_00000000, or its folder)')
        a.dlc = a.dlc or ask('DLC package or folder of DLC packages (optional: press Enter to skip)')
    if not a.icon:
        a.icon = next((repo(f) for f in sorted(os.listdir(REPO)) if re.fullmatch(r'icon\.(png|jpe?g|bmp|gif|tiff?|webp|ico|tga|dds|psd|avif|heic)', f, re.I)), None)
    for name, what, must in (('iso', 'disc image', True), ('update', 'title update', True), ('dlc', 'DLC', False), ('icon', 'icon picture', False), ('sd_card', 'SD card', False)):
        path = getattr(a, name)
        if path or must:
            if not path or not os.path.exists(os.path.expanduser(path)):
                fail(f'no {what} at "{path or ""}" (--{name.replace("_", "-")})')
            setattr(a, name, os.path.abspath(os.path.expanduser(path)))
    Build(a).all()


if __name__ == '__main__':
    try:
        main()
    except KeyboardInterrupt:
        sys.exit('\n!! stopped; the same command goes on after the last finished step')
