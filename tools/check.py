"""Looks for what must not be published: files of the game or of other patches, logs, personal folders and e-mail addresses.
More words of your own (names, for example) can stand in tools/private_words.txt, one per line; that file is never committed."""
import os, re, sys
os.chdir(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
OK = {'.c', '.h', '.py', '.lua', '.txt', '.md', '.ini', '.bat', '.def', '.yml', ''}
BAD = [r'[A-Za-z]:[\\/]+(?:Users|Gry|Games)\b', r'/[c-z]/(?:Users|Gry)\b', r'[\w.+-]+@[\w-]+\.[a-z]{2,}']
if os.path.exists('tools/private_words.txt'): BAD += [re.escape(w) for w in open('tools/private_words.txt', encoding='utf-8').read().split('\n') if w.strip()]
bad = 0
for r, ds, fs in os.walk('.'):
    ds[:] = [d for d in ds if d not in ('.git', '__pycache__') and not (r == '.' and d in ('build', 'dist'))]
    for f in fs:
        p = os.path.join(r, f)
        if f == 'private_words.txt': continue
        if r.replace('\\', '/') == './docs/images' and f.endswith(('.jpg', '.png')): continue         # pictures for README.md, looked at by hand
        if os.path.splitext(f)[1].lower() not in OK or os.path.getsize(p) > 400000: print(p, ': this kind of file does not belong here'); bad += 1; continue
        for n, l in enumerate(open(p, encoding='utf-8', errors='replace'), 1):
            for b in BAD:
                if m := re.search(b, l.replace('dkpiotr-star/', ''), re.I): print('%s:%d: %s' % (p, n, m[0])); bad += 1
print('nothing found' if not bad else '%d places to look at' % bad); sys.exit(bad > 0)
