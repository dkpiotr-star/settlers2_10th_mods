"""Makes the files that may not be published, because they are made from the game's own files, on the player's computer from the player's own game:
the pictures and models of the mods (bin\\s2mods\\data) and the map editor with the new tools (bin\\edytor_plus.exe).
No file of the game is changed. Usage: python setup.py [folder of the game]"""
import hashlib, os, re, shutil, struct, subprocess, sys, tempfile
from multiprocessing import Pool
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import rc00, editor
BUILDINGS = ['PB_R_%s01.dds' % n for n in ('Sawmill', 'Watchtower', 'Castle', 'Catapult', 'HunterHut', 'ForesterHut')] + ['PB_R_Watchtower01.gr2']
# the programs the mods are made for: name, version, when it was made, start and end of its code, sha256 of the code
KNOWN = [('S2DNG_addon.exe', 'Vikings 11758, Gold Edition', 1170230427, 0x1000, 0x25F6C9, '8677c1e8c720c9f7dadea6a4140bfc4a037980f3eae61e3490508cfae3a505f1'),
         ('S2DNG.exe', 'base game 11757, Gold Edition', 1170229264, 0x1000, 0x2537C9, '400153356a2195f57ccf6a6fad6fbf268fe7b86f490019f723da9c6d10d1ed2c'),
         ('S2DNG.exe', 'base game 11757, GOG', 1170181996, 0x400, 0x11B000, 'c49e399f9e7cd5a0a5c303788613e984ad59e0b8eef983076dc131bc7664babc')]
# the one from GOG is packed, so what its scripts may call cannot be read from the file
GOG_AI = b'ai_create ai_enableCatapults ai_enableCoinArrangement ai_enableRouteOptimizing ai_enableStreetOptimizing ai_setAllowedAttackCount ai_setAttackEnable ai_setAttackStrength ai_setHarborConstructionEnable ai_setInterceptingFactor ai_setMaximumMints ai_setMaximumSmithies ai_setMilitaryMode ai_setName ai_setStartSawmillCount '.replace(b' ', b'\0')
GFX = ['uiBuildings%d.dds' % i for i in range(3)] + ['uiElements0.dds', 'uiGame.dds']

def stop(text): print('\nERROR: ' + text); sys.exit(1)
def read(path):
    d = open(path, 'rb').read(); return rc00.unpack(d, os.path.basename(path)) if d[4:8] == b'rc00' else d
def have(folder, name): return any(f.lower() == name.lower() for f in os.listdir(folder))
def find(folder, name):                                   # the names in the game's folders are written in different ways
    for f in os.listdir(folder):
        if f.lower() == name.lower(): return os.path.join(folder, f)
    stop('%s is missing in %s' % (name, folder))
def opponents(s, exes):
    """The game's list of computer players with a fourth one. Lines the game does not know would end the script in the middle."""
    nl = '\r\n' if '\r\n' in s else '\n'; lines = s.split(nl)
    lines = [l if not (m := re.match(r'\s*properties\.(ai_\w+)', l)) or all(m[1].encode() + b'\0' in e for e in exes) else '-- unknown to the game: ' + l for l in lines]
    at = max(i for i, l in enumerate(lines) if 'properties.ai_create(' in l) + 1
    lines[at:at] = ['', '-- the new AI (better_ai.dll); 1 to 3 stay as they are', 'ai_learned = properties.ai_create("4")', 'properties.ai_setName(ai_learned, "Learned")']
    return nl.join(lines)
def known(d, made, start, end, code):
    """Is this the program the mods are made for? Its code is compared, not its size, so a harmless change elsewhere does not matter."""
    try:
        pe = struct.unpack_from('<I', d, 60)[0]; return struct.unpack_from('<I', d, pe + 8)[0] == made and hashlib.sha256(d[start:end]).hexdigest() == code
    except struct.error: return False
def wrap(job):
    source, target = job; d = open(source, 'rb').read(); name = os.path.basename(target); w = rc00.pack(d, name); assert rc00.unpack(w, name) == d
    with open(target, 'wb') as f: f.write(w)
    return name

def main():
    game = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, '..', '..')); B = os.path.join(game, 'bin'); mods = os.path.join(B, 's2mods')
    print('Game folder:', game)
    for n in ('data', os.path.join('bin', 'granny2.dll'), os.path.join('bin', 's2mods', 'better_ai.dll')):
        if not os.path.exists(os.path.join(game, n)): stop(n + ' is missing. Unpack the ZIP into the main folder of the game, the one with "bin" and "data".')
    good, other, code = [], [], []
    for name in dict.fromkeys(k[0] for k in KNOWN):
        exe = os.path.join(B, name)
        if not os.path.exists(exe): continue
        d = open(exe, 'rb').read(); code.append(GOG_AI if d.find(b'UPX!', 0, 0x400) > 0 else d); mine = [k for k in KNOWN if k[0] == name]
        if version := next((k[1] for k in mine if known(d, *k[2:])), None): good.append(name); print('bin\\%s is a known version (%s)' % (name, version))
        else: other.append((name, ' and the '.join(k[1] for k in mine), len(d), hashlib.sha256(d).hexdigest()))
    if not code: stop('neither bin\\S2DNG.exe nor bin\\S2DNG_addon.exe is there.')
    os.environ['S2_GRANNY'] = os.path.join(B, 'granny2.dll'); os.environ['S2_TOOLS'] = HERE; os.environ['PYTHONPATH'] = HERE
    work = tempfile.mkdtemp(prefix='s2mods_'); G, N = os.path.join(work, 'game'), os.path.join(work, 'new'); os.mkdir(G); os.mkdir(N)
    try:
        print('Reading the game\'s pictures'); vikings = have(os.path.join(game, 'data', 'gfx'), 'uiBuildings3.dds')      # the base game alone has three peoples
        for folder, names in (('buildings', BUILDINGS), ('gfx', GFX + ['uiBuildings3.dds'] * vikings)):
            for n in names: open(os.path.join(G, n), 'wb').write(read(find(os.path.join(game, 'data', folder), n)))
        run = lambda *a: subprocess.run([sys.executable, os.path.join(HERE, a[0])] + list(a[1:]), cwd=work, check=True)
        print('Building the lookout towers (about a minute)')
        four = [subprocess.Popen([sys.executable, os.path.join(HERE, 'pack.py'), n], cwd=work) for n in 'RNC' + 'V' * vikings]
        if any([p.wait() for p in four]): stop('the towers could not be built, see above')
        print('Drawing the icons'); run('icons.py'); run('commanders.py', 'game/uiElements0.dds', 'new/uiElements0.dds')
        import speed_icons; open(os.path.join(N, 'uiGame.dds'), 'wb').write(speed_icons.build(open(os.path.join(G, 'uiGame.dds'), 'rb').read()))
        s = read(find(os.path.join(game, 'data', 'scripts', 'properties'), 'ai.lua')).decode('latin1')
        open(os.path.join(N, 'ai.lua'), 'wb').write(opponents(s, code).encode('latin1'))
        print('Writing bin\\s2mods\\data'); jobs = []
        for n in os.listdir(N):
            to = os.path.join(mods, 'data', 'buildings' if n.startswith('PB_') else 'gfx' if n.startswith('ui') else os.path.join('scripts', 'properties')); os.makedirs(to, exist_ok=True); jobs.append((os.path.join(N, n), os.path.join(to, n)))
        with Pool(min(4, os.cpu_count() or 1)) as p:
            for n in p.imap_unordered(wrap, jobs): print('  ' + n)
    finally: shutil.rmtree(work, ignore_errors=True)
    e = os.path.join(B, 's2dngeditor.exe')
    if not os.path.exists(e): print('bin\\s2dngeditor.exe is missing, so the map editor is left out.')
    else:
        try:
            plus = editor.build(open(e, 'rb').read()); open(os.path.join(B, 'edytor_plus.exe'), 'wb').write(plus); print('bin\\edytor_plus.exe is ready')
        except (ValueError, StopIteration, IndexError, struct.error): print('The map editor is left out: bin\\s2dngeditor.exe is not the known one (11758). The one from GOG cannot be extended yet.')
    for name, version, size, sha in other:
        print('\nWARNING: your bin\\%s is another version (%d bytes, sha256 %s).' % (name, size, sha))
        print('The mods are made for the %s. In other versions they switch' % version + '\nthemselves off and the game runs as before. See "Which version of the game" on the project page.')
    if good: print('\nReady. Start the game as usual (the mods work with: %s)%s.' % (', '.join(good), ', the editor with EDITOR.bat' if os.path.exists(os.path.join(B, 'edytor_plus.exe')) else ''))
if __name__ == '__main__': main()
