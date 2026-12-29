"""Builds everything with the 32-bit gcc of w64devkit (https://github.com/skeeto/w64devkit, the x86 version) and makes the ZIP for a release.
Usage: python tools/build.py <folder of w64devkit> [name of one mod ...]        Results: build\\ and dist\\S2_mods_<version>.zip"""
import glob, hashlib, os, re, subprocess, sys, zipfile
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
for m in only or mods: gcc(*BARE, 'mods/src/%s.c' % m, '-o', 'build/%s.dll' % (('0_' if m in FIRST else '') + m), *LIBS); print('built', m)
if only: sys.exit()
gcc(*BARE, 'mods/src/loader.c', 'mods/src/d3d9.def', '-o', 'build/d3d9.dll', '-lkernel32', '-luser32', '-lgdi32', '-Wl,-e,_DllMainCRTStartup@12')
subprocess.run([sys.executable, 'goals_lua.py'], cwd='editor/src', check=True)
gcc('-shared', '-O2', '-Wall', '-static', '-s', '-Imods/src', 'editor/src/edytor_plus.c', '-o', 'build/edytor_plus.dll', '-Wl,--kill-at', '-lgdi32', '-luser32')
gcc('-O2', '-static', '-s', '-w', 'looks/rt.c', '-o', 'build/rt.exe', '-lm'); gcc('-O2', '-static', '-s', '-w', 'looks/gr2make.c', '-o', 'build/gr2make.exe')
Z = {'bin/d3d9.dll': 'build/d3d9.dll', 'bin/edytor_plus.dll': 'build/edytor_plus.dll', 'SETUP.bat': 'mods/text/SETUP.bat', 'EDITOR.bat': 'mods/text/EDITOR.bat',
     'bin/s2mods/LICENSE.txt': 'LICENSE', 'bin/s2mods/THIRD_PARTY.txt': 'THIRD_PARTY.md', 'bin/s2mods/EDITOR.txt': 'editor/README.txt'}
for m in mods: n = ('0_' if m in FIRST else '') + m + '.dll'; Z['bin/s2mods/' + n] = 'build/' + n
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
