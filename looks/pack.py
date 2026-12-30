# pack.py R N C V : bakes, writes the model and both texture sheets of the towers to new\
import sys,os,struct,subprocess,time,numpy as np
def write(command):                                       # the game's library writes through a temporary file; now and then two at once get in each other's way
    for i in range(6):
        if subprocess.run(command).returncode == 0: return
        time.sleep(.3 * (i + 1))
    subprocess.run(command, check=True)
from PIL import Image
import tower,dds,atlas
OUT='new/'; os.makedirs(OUT,exist_ok=True)
D={'R':('L',-.97229,-.73098,1.9568,-.10893,1.4809,-1.9315,.78),'N':('L',-.91256,-.686,-.014406,.014276,1.3692,2.3716,.78),'C':('U',-1.5478,-.74071,0,0,0,2.3544,.98),'V':('U',-1.2034,-.63669,0,0,0,2.2509,.92)}
def points(m):
    t=m.tangents(); n=len(m.V); o=np.zeros(n,[('p','<f4',3),('w','u1',4),('b','u1',4),('n','<f4',3),('t','<f4',3),('u','<f4',2),('l','<f4',2)]); o['p']=m.V[:,:3]; o['w'][:,0]=255; o['b'][:,0]=m.B; o['n']=m.V[:,3:6]; o['t']=t; o['u']=m.V[:,6:8]; o['l']=m.V[:,8:10]; assert o.itemsize==60; return struct.pack('<ii',n,len(m.T))+o.tobytes()+m.T.tobytes()
if __name__=='__main__':
    for n in sys.argv[1:]:
        m=tower.make(n); im=tower.bake(n,40); open(n+'.bin','wb').write(points(m)); write([os.environ['S2_TOOLS']+'/gr2make.exe','game/PB_R_Watchtower01.gr2',n+'.bin',OUT+'PB_%s_Spytower01.GR2'%n,'PB_%s_Lookout01'%n]+[str(x) for x in D[n]])
        dds.save(atlas.sheet(n),OUT+'PB_%s_Lookout01.dds'%n); dds.save(im.convert('RGB'),OUT+'PB_%s_Lookout01_L.dds'%n)
