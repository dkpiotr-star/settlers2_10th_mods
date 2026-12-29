# paints the round picture of the bridge button, 88 x 88, four times larger, and writes mods/src/bridge_icon.h. Run from the main folder.
from PIL import Image, ImageDraw, ImageFilter
import math
N=88; K=4; S=N*K
im=Image.new('RGB',(S,S)); d=ImageDraw.Draw(im)
def mix(a,b,t): return tuple(int(a[i]+(b[i]-a[i])*t) for i in range(3))
for y in range(S):
    t=y/S
    c=mix((38,120,205),(160,222,245),t/0.5) if t<0.5 else mix((30,128,168),(10,52,96),(t-0.5)/0.5)
    d.line([(0,y),(S,y)],fill=c)
def el(x,y,w,h,c): d.ellipse([x*K,y*K,(x+w)*K,(y+h)*K],fill=c)
def po(p,c): d.polygon([(x*K,y*K) for x,y in p],fill=c)
el(14,16,20,7,(236,247,252)); el(22,12,18,10,(244,251,254)); el(54,20,18,6,(228,243,250))
po([(0,46),(0,36),(10,32),(22,37),(30,46)],(88,150,58)); po([(88,46),(88,34),(76,31),(64,37),(58,46)],(70,134,52))        # hills
for y,x,w in ((56,30,16),(62,48,18),(68,24,20),(73,46,16),(79,34,18)): d.line([(x*K,y*K),((x+w)*K,y*K)],fill=(110,192,214),width=5)
po([(0,46),(16,46),(24,54),(20,66),(14,88),(0,88)],(196,168,104)); po([(88,46),(74,46),(66,54),(70,66),(76,88),(88,88)],(180,150,90))    # banks
def deck(x): return 52-13*math.sin(math.pi*(x-8)/72)
X=list(range(8,81))
for x in (22,36,52,66): d.rectangle([(x-1.8)*K,deck(x)*K,(x+1.8)*K,(68 if 30<x<60 else 63)*K],fill=(92,52,24)); d.rectangle([(x-1.8)*K,deck(x)*K,(x-0.4)*K,(68 if 30<x<60 else 63)*K],fill=(134,82,40))
def rail(dy,w,c): d.line([(x*K,(deck(x)+dy)*K) for x in X],fill=c,width=w,joint='curve')
rail(-13,10,(120,70,30)); 
for i in range(8,80,3):                                   # boards
    c=((206,142,74),(184,120,58),(216,154,86))[(i//3)%3]; po([(i,deck(i)-6),(i+2.7,deck(i+2.7)-6),(i+2.7,deck(i+2.7)+2),(i,deck(i)+2)],c); d.line([(i*K,(deck(i)-6)*K),(i*K,(deck(i)+2)*K)],fill=(96,54,24),width=2)
po([(x,deck(x)+2) for x in X]+[(x,deck(x)+5) for x in reversed(X)],(112,64,28))
for x in (10,22,36,52,66,78): d.rectangle([(x-1.4)*K,(deck(x)-14)*K,(x+1.4)*K,(deck(x)+3)*K],fill=(142,86,40)); d.rectangle([(x-1.4)*K,(deck(x)-14)*K,(x-0.3)*K,(deck(x)+3)*K],fill=(196,130,68))
rail(-9,9,(96,54,24)); rail(-9.6,6,(222,162,92))
shine=Image.new('L',(S,S),0); ds=ImageDraw.Draw(shine); ds.ellipse([18*K,3*K,70*K,30*K],fill=70); shine=shine.filter(ImageFilter.GaussianBlur(8)); im.paste((255,255,255),(0,0),shine)
def ring(r,c): return r,c
a=Image.new('L',(S,S),0); da=ImageDraw.Draw(a); da.ellipse([K*0.5,K*0.5,S-K*0.5,S-K*0.5],fill=255)
R=Image.new('RGB',(S,S)); dr=ImageDraw.Draw(R)
for i in range(5*K):
    t=i/(5*K-1); c=mix((74,38,18),(236,182,140),t/0.45) if t<0.45 else mix((236,182,140),(88,46,26),(t-0.45)/0.55); dr.ellipse([i+K*0.5,i+K*0.5,S-i-K*0.5,S-i-K*0.5],fill=c)
hole=Image.new('L',(S,S),0); ImageDraw.Draw(hole).ellipse([5.2*K,5.2*K,S-5.2*K,S-5.2*K],fill=255); R.paste(im,(0,0),hole)
R.putalpha(a); R=R.resize((N,N),Image.LANCZOS)
p=list(R.getdata()); open('mods/src/bridge_icon.h','w',newline='\n').write('// the round picture of the bridge button, made by looks/bridge_icon.py (A8R8G8B8)\nstatic const u32 BRIDGE_ICON[88 * 88] = {\n'+''.join(','.join('0x%08X'%(q[3]<<24|q[0]<<16|q[1]<<8|q[2]) for q in p[i:i+11])+',\n' for i in range(0,len(p),11))+'};\n')
