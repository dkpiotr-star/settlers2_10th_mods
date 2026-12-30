"""Builds everything with the 32-bit gcc of w64devkit (https://github.com/skeeto/w64devkit, the x86 version) and makes the ZIP for a release.
Usage: python tools/build.py <folder of w64devkit> [name of one mod ...]        Results: build\\ and dist\\S2_mods_<version>.zip"""
import concurrent.futures, glob, hashlib, os, re, shutil, subprocess, sys, zipfile
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); os.chdir(ROOT)
if len(sys.argv) < 2: sys.exit(__doc__)
os.environ['PATH'] = os.path.join(os.path.abspath(sys.argv[1]), 'bin') + os.pathsep + os.environ['PATH']
FIRST = {'traffic'}                                       # gets "0_" before its name: it is loaded first, so its marks lie under the windows
BARE = '-shared -O2 -Wall -Wextra -Wno-missing-field-initializers -fno-builtin -fno-stack-protector -fno-asynchronous-unwind-tables -mno-stack-arg-probe -nostdlib -s'.split()
LIBS = '-lkernel32 -luser32 -lgdi32 -ld3d9 -Wl,-e,_DllMainCRTStartup@12'.split()
def gcc(*a): subprocess.run(['gcc', *a, '-Wl,--no-insert-timestamp'], check=True)
text = lambda p: open(p, encoding='utf-8').read()
version = re.search(r'"S2 mods ([\d.]+)"', text('mods/src/loader.c'))[1]
assert 'PACKAGE "%s"' % version in text('mods/src/command_log.c'), 'loader.c and command_log.c name different versions'
os.makedirs('build', exist_ok=True); os.makedirs('dist', exist_ok=True)
mods = [m for f in sorted(glob.glob('mods/src/*.c')) if (m := os.path.basename(f)[:-2]) != 'loader']
only = sys.argv[2:]
# Every mod is built twice: from the sources as they are for Vikings, and from a copy with the addresses and expected bytes of the base game
AT, BYTES = {}, {}
for l in text('mods/base_11757.txt').split('\n'):
    if l[:1] in '# ' or not l: continue
    a, b = l.split(' ')
    if ':' in a: BYTES[int(a.split(':')[0], 16), int(a.split(':')[1])] = ''.join('\\x' + b[i:i + 2] for i in range(0, len(b), 2))
    else: AT[int(a, 16)] = int(b, 16)
def for_base(s):
    kept = []
    s = re.sub(r'BASE_AT\(0x\w+\)', lambda m: kept.append(m[0]) or '@%d@' % (len(kept) - 1), s)
    s = re.sub(r'^    \{ "[^"]*", (0x00[4-6][0-9A-Fa-f]{5}), \d+, .*\n', lambda m: m[0] if int(m[1], 16) in AT else '', s, flags=re.M)      # SIGS
    def known(m):
        a, b = int(m[1], 16), m[3]; n = len(b) // 4
        return '%s%s"%s"' % (m[1], m[2], BYTES.get((a, n), '" NO_BYTES_%06X "' % a))
    s = re.sub(r'(?<!writeCode\()(0x00[4-6][0-9A-Fa-f]{5})(, (?:\d+, )?)"((?:\\x[0-9A-Fa-f]{2})+)"', known, s)
    s = re.sub(r'\b0x(?:00)?([4-6][0-9A-Fa-f]{5})\b', lambda m: '0x%08X' % AT[int(m[1], 16)] if int(m[1], 16) in AT else 'NO_PLACE_' + m[1], s)      # an unknown one that is used stops the compiler
    return re.sub('@(\\d+)@', lambda m: kept[int(m[1])], s)
shutil.rmtree('build/base_src', ignore_errors=True); os.makedirs('build/base_src'); os.makedirs('build/base', exist_ok=True)
for f in glob.glob('mods/src/*.[ch]'): open('build/base_src/' + os.path.basename(f), 'w', encoding='utf-8', newline='\n').write(for_base(text(f)))
def build(m):
    n = ('0_' if m in FIRST else '') + m
    gcc(*BARE, 'mods/src/%s.c' % m, '-o', 'build/%s.dll' % n, *LIBS); gcc(*BARE, '-DS2_BASE', 'build/base_src/%s.c' % m, '-o', 'build/base/%s.dll' % n, *LIBS); print('built', m)
with concurrent.futures.ThreadPoolExecutor(4) as pool: list(pool.map(build, only or mods))
if only: sys.exit()
gcc(*BARE, 'mods/src/loader.c', 'mods/src/d3d9.def', '-o', 'build/d3d9.dll', '-lkernel32', '-luser32', '-lgdi32', '-Wl,-e,_DllMainCRTStartup@12')
subprocess.run([sys.executable, 'goals_lua.py'], cwd='editor/src', check=True)
gcc('-shared', '-O2', '-Wall', '-static', '-s', '-Imods/src', 'editor/src/edytor_plus.c', '-o', 'build/edytor_plus.dll', '-Wl,--kill-at', '-lgdi32', '-luser32')
gcc('-O2', '-static', '-s', '-w', 'looks/rt.c', '-o', 'build/rt.exe', '-lm'); gcc('-O2', '-static', '-s', '-w', 'looks/gr2make.c', '-o', 'build/gr2make.exe')
Z = {'bin/d3d9.dll': 'build/d3d9.dll', 'bin/edytor_plus.dll': 'build/edytor_plus.dll', 'SETUP.bat': 'mods/text/SETUP.bat', 'EDITOR.bat': 'mods/text/EDITOR.bat',
     'bin/s2mods/LICENSE.txt': 'LICENSE', 'bin/s2mods/THIRD_PARTY.txt': 'THIRD_PARTY.md', 'bin/s2mods/EDITOR.txt': 'editor/README.txt'}
for m in mods: n = ('0_' if m in FIRST else '') + m + '.dll'; Z['bin/s2mods/' + n] = 'build/' + n; Z['bin/s2mods/base/' + n] = 'build/base/' + n
for n in ('README.txt', 's2mods.ini', 'PACK_LOGS.bat'): Z['bin/s2mods/' + n] = 'mods/text/' + n
for n in ('setup', 'editor', 'rc00', 'atlas', 'tower', 'pack', 'icons', 'dds', 'commanders', 'speed_icons'): Z['bin/s2mods_setup/%s.py' % n] = 'looks/%s.py' % n
for n in ('rt.exe', 'gr2make.exe'): Z['bin/s2mods_setup/' + n] = 'build/' + n
out = 'dist/S2_mods_%s.zip' % version
with zipfile.ZipFile(out, 'w', zipfile.ZIP_DEFLATED) as z:
    for n in sorted(Z):
        d = open(Z[n], 'rb').read()
        if n.endswith(('.txt', '.bat', '.ini')): d = d.replace(b'\r\n', b'\n').replace(b'\n', b'\r\n')
        z.writestr(zipfile.ZipInfo(n, (2020, 1, 1, 0, 0, 0)), d, zipfile.ZIP_DEFLATED)
print(out, len(Z), 'files', os.path.getsize(out), 'bytes, sha256', hashlib.sha256(open(out, 'rb').read()).hexdigest())
