# goals.lua -> goals_lua.h (the game reads Windows-1250)
t=open('goals.lua',encoding='utf-8').read().encode('cp1250').split(b'\n')
o='static const char RUN[] =\n'
for l in t[:-1]: o+='    "'+''.join(('\\%03o'%c if c>126 or c in (34,92) else '\\t' if c==9 else chr(c)) for c in l)+'\\r\\n"\n'
open('goals_lua.h','w',encoding='ascii').write(o+';\n')
