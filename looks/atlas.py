# Texture sheets for the lookout towers: 1024 x 1024 per nation. Stone, straw, ivory, shields are drawn here; wood, tiles, doors, metal come from the game's own sheets.
import numpy as np
from PIL import Image, ImageFilter, ImageEnhance
B='game/PB_R_'; S=1024                                     # setup.py puts the unpacked files of the player's game there
def src(n): return Image.open(B+n+'01.dds').convert('RGBA')
def crop(n,x,y,w,h,W,H,sharp=60):
    im=src(n).crop((x,y,x+w,y+h)); a=im.getchannel('A'); im=im.convert('RGB').resize((W,H),Image.LANCZOS).filter(ImageFilter.UnsharpMask(1.6,sharp,2)); im.putalpha(a.resize((W,H),Image.LANCZOS)); return im
def rng(s): return np.random.default_rng(s)
def noise(w,h,cx,cy,seed,oct=4):
    r=rng(seed); o=np.zeros((h,w)); a=1; t=0
    for k in range(oct):
        n=Image.fromarray((r.random((max(2,min(h,cy<<k)),max(2,min(w,cx<<k))))*255).astype(np.uint8)).resize((w,h),Image.BICUBIC); o+=a*np.asarray(n)/255.; t+=a; a*=.55
    return o/t
def img(rgb,a=None):
    rgb=np.clip(rgb,0,255).astype(np.uint8); return Image.fromarray(np.dstack([rgb,np.full(rgb.shape[:2],255,np.uint8) if a is None else np.clip(a,0,255).astype(np.uint8)]),'RGBA')
def light(h,k=3.):
    gy,gx=np.gradient(h); return np.clip(1+k*(gx*.7+gy),.45,1.6)
def finish(h,col,seed,rough=.22,k=3.):
    H,W=h.shape; n=noise(W,H,W//14,H//14,seed+5,4); f=noise(W,H,W//3,H//3,seed+6,2); hh=h+n*.35+f*.06; return col*(light(hh,k)*(1-rough+2*rough*n)*(.9+.2*f))[...,None]
def cobble(W,H,n,seed,pal,gap=(46,42,36)):
    r=rng(seed); yy,xx=np.mgrid[0:H,0:W]; A=(W*H/n)**.5; p=[]
    while len(p)<n:
        c=r.random((60,2))*(W,H); d=[min([np.hypot(min(abs(q[0]-a[0]),W-abs(q[0]-a[0])),(q[1]-a[1])*1.25) for a in p] or [9e9]) for q in c]; p.append(c[int(np.argmax(np.array(d)*r.uniform(.55,1,60)))])
    p=np.array(p); wx=(noise(W,H,W//40,H//40,seed+1,3)-.5)*A*.5; wy=(noise(W,H,W//40,H//40,seed+2,3)-.5)*A*.5
    f1=np.full((H,W),1e9); f2=f1.copy(); id=np.zeros((H,W),int)
    for i,(x,y) in enumerate(p):
        dx=np.abs(xx+wx-x); dx=np.minimum(dx,np.abs(W-dx)); d=np.hypot(dx,(yy+wy-y)*1.2); m=d<f1; f2=np.where(m,f1,np.minimum(f2,d)); id[m]=i; f1=np.minimum(f1,d)
    e=(f2-f1)/A; s=np.clip((e-.05)/.42,0,1); h=np.sqrt(1-(1-s)**2)*7; c=np.array(pal,float)[r.integers(0,len(pal),n)]*r.uniform(.8,1.16,(n,1)); col=c[id]; out=finish(h,col,seed,.24,.55); g=np.clip((e-.035)/.05,0,1)[...,None]
    return img(out*g*(.62+.38*np.clip(e/.3,0,1))[...,None]+np.array(gap)*(1-g)*(.7+.6*noise(W,H,W//8,H//8,seed+9,2))[...,None])
def ashlar(W,H,rows,per,seed,pal,gap=(58,53,46)):
    r=rng(seed); yy,xx=np.mgrid[0:H,0:W]; h=np.zeros((H,W)); col=np.zeros((H,W,3)); ed=np.zeros((H,W)); rh=H/rows; w1=(noise(W,H,W//24,H//24,seed+3,3)-.5)*5
    for j in range(rows):
        cut=[0.]
        while cut[-1]<W-W/per*.6: cut.append(cut[-1]+W/per*r.uniform(.75,1.3))
        cut=cut[:-1] if W-cut[-1]<W/per*.45 else cut; cut.append(W)
        for a,b in zip(cut,cut[1:]):
            d=np.minimum(np.minimum(xx-a,b-xx),np.minimum(yy-j*rh,(j+1)*rh-yy))+w1; m=(xx>=a)&(xx<b)&(yy>=j*rh)&(yy<(j+1)*rh); ed[m]=d[m]; col[m]=np.array(pal[r.integers(0,len(pal))])*r.uniform(.84,1.14)
    s=np.clip((ed-2)/9,0,1); h=np.sqrt(1-(1-s)**2)*5; g=np.clip((ed-1.5)/2.5,0,1)[...,None]; return img(finish(h,col,seed,.22,.5)*g*(.72+.28*s)[...,None]+np.array(gap)*(1-g))
def straw(W,H,layers,seed,a,b,dark=.42):
    r=rng(seed); st=noise(W,H,W//3,max(2,layers*3),seed,3); st2=noise(W,H,W//9,max(2,layers),seed+1,2); yy,xx=np.mgrid[0:H,0:W]; j=(noise(W,H,W//5,2,seed+2,2)-.5)*H/layers*.5; y=((yy+j)/(H/layers))%1; sh=dark+(1-dark)*np.clip(y*2.6,0,1); sh*=1-.35*np.clip((y-.9)/.1,0,1)
    t=np.clip((st-.5)*2.6+.5,0,1)[...,None]; c=np.array(a)*(1-t)+np.array(b)*t; return img(c*(sh*(.75+.5*st2)*(.8+.4*np.clip((st-.5)*4+.5,0,1)))[...,None])
def tint(im,c,sat=.0,gain=1.):
    a=np.asarray(im).astype(float); l=a[...,:3]@np.array([.3,.59,.11]); o=a[...,:3]*sat+(1-sat)*(l[...,None]/128)*np.array(c); return img(o*gain,a[...,3])
def grade(im,m): a=np.asarray(im).astype(float); return img(a[...,:3]*np.array(m),a[...,3])
def shield(W,seed,c1,c2,k):
    yy,xx=np.mgrid[0:W,0:W]; x=(xx-W/2+.5)/(W/2); y=(yy-W/2+.5)/(W/2); r=np.hypot(x,y); a=np.arctan2(y,x); n=noise(W,W,6,W//4,seed,3); q=((a/(2*np.pi)*k+r*.35)%1)<.5; col=np.where(q[...,None],c1,c2)*(.75+.5*n)[...,None]*(1-.10*((xx//(W//7))%2))[...,None]
    rim=(r>.86); col[rim]=np.array([104,96,88])*(.7+.6*n[rim])[:,None]; boss=r<.24; col[boss]=(np.array([176,170,160])*(1.15-(x+y)[boss]*1.1)[:,None]); e=(np.abs(r-.24)<.025)|(np.abs(r-.86)<.02); col[e]*=.45; return img(col,(r<.985)*255)
def flat(W,H,c,seed,r=.25,cx=8,cy=8): return img(np.array(c)*(1-r+2*r*noise(W,H,cx,cy,seed,4))[...,None])
def leaves(W,H): return crop('HunterHut',0,0,4,4,W,H)
BASIC={'stone':(0,0,416,416),'block':(416,0,224,416),'plank':(640,0,256,256),'door':(896,0,128,192),'end':(896,192,64,64),'metal':(960,192,64,64),'beam':(0,416,384,64),'beam2':(0,480,384,64),'beam3':(0,544,384,64),'rope':(640,256,128,48),'gold':(768,256,64,48),'black':(832,256,48,48),'cloth':(880,256,144,144),'roof':(0,608,416,416),'edge':(384,416,256,64),'emblem':(416,608,192,208),'ivy':(608,608,208,208),'floor':(640,304,240,240),'extra':(816,608,208,208),'extra2':(416,816,208,208),'extra3':(624,816,200,208),'extra4':(824,816,200,208),'grass':(384,480,256,128),'plain':(880,400,144,144),'lamp':(640,544,192,64),'dark':(832,544,192,64)}
def sheet(nat):
    P={}
    g=[(150,144,130),(134,130,120),(160,150,130),(122,120,114),(146,134,112)]; warm=[(176,146,104),(158,128,90),(188,160,118),(142,116,86),(170,136,96)]; cool=[(136,142,148),(118,126,134),(150,154,156),(128,130,132)]; moss=[(122,124,108),(108,112,98),(136,132,114),(98,106,92),(142,138,126)]
    pal={'R':g,'N':warm,'C':cool,'V':moss}[nat]; bl={'R':[(206,196,170),(194,184,158),(214,204,180)],'N':[(190,152,104),(176,140,96)],'C':[(156,160,164),(144,150,156),(168,170,170)],'V':[(142,138,124),(128,128,116),(150,144,130)]}[nat]
    P['stone']=cobble(416,416,{'R':62,'N':84,'C':70,'V':48}[nat],{'R':3,'N':11,'C':21,'V':31}[nat],pal,(60,48,34) if nat=='N' else (44,44,36) if nat=='V' else (50,46,40))
    P['block']=ashlar(224,416,7,1.7,{'R':5,'N':6,'C':7,'V':8}[nat],bl)
    wood={'R':(1.0,.93,.82),'N':(.86,.74,.60),'C':(1.05,.42,.32),'V':(.84,.70,.56)}[nat]
    P['plank']=grade(crop('Sawmill',2,158,172,172,256,256) if nat in 'R' else crop('Watchtower',8,372,132,132,256,256),{'R':(.86,.82,.84),'N':(.80,.70,.60),'C':(1.0,.50,.40),'V':(.74,.64,.54)}[nat])
    P['door']=crop('Sawmill',185,154,98,172,128,192) if nat!='C' else crop('Castle',8,332,130,136,128,192)
    P['end']=crop('Watchtower',384,194,66,58,64,64); P['metal']=crop('Watchtower',458,192,50,56,64,64); P['gold']=crop('Watchtower',416,146,28,40,64,48); P['rope']=crop('Catapult',258,322,124,36,128,48)
    for i,(k,y) in enumerate((('beam',4),('beam2',132),('beam3',260))): P[k]=grade(crop('Catapult',44 if i==0 else 2,[70,136,262][i],170 if i==0 else 250,44,384,64),wood)
    P['black']=img(np.zeros((48,48,3))+9); P['plain']=flat(144,144,{'R':(216,206,184),'N':(196,150,98),'C':(224,214,192),'V':(150,128,98)}[nat],77)
    P['floor']=grade(crop('ForesterHut',4,4,248,248,240,240),(.92,.84,.74)); P['ivy']=crop('Catapult',386,352,124,92,208,208); P['emblem']=crop('Watchtower',262,126,114,128,192,208)
    if nat=='R': P['roof']=grade(crop('Sawmill',314,318,190,190,416,416),(1.06,.84,.68))
    if nat=='C': P['roof']=tint(crop('Sawmill',314,318,190,190,416,416),(176,44,30),.2,1.0)
    if nat=='N': P['roof']=straw(416,416,5,41,(120,86,44),(214,176,104))
    if nat=='V': P['roof']=straw(416,416,6,42,(150,96,30),(246,194,84),.36)
    P['edge']=P['roof'].crop((0,300,416,416)).resize((256,64),Image.LANCZOS) if nat in 'NV' else grade(crop('Sawmill',312,290,196,24,256,64),(1,1,1)) if nat=='R' else tint(crop('Sawmill',312,290,196,24,256,64),(196,146,52),.15,1.0)
    cl={'R':((168,30,26),(222,178,70)),'N':((196,96,34),(240,214,150)),'C':((186,28,24),(236,188,66)),'V':((40,74,120),(214,206,186))}[nat]; n=noise(144,144,10,4,55,3); yy,xx=np.mgrid[0:144,0:144]; c=np.array(cl[0])*(.7+.6*n)[...,None]; b=((xx<12)|(xx>131)|(yy>128)); c=np.where(b[...,None],np.array(cl[1])*(.7+.6*n)[...,None],c)
    if nat in 'NV': z=((xx//18+yy//18)%2==0)&(yy>40)&(yy<76)&~b; c=np.where(z[...,None],np.array(cl[1])*(.7+.6*n)[...,None],c)
    if nat=='C': q=np.hypot(xx-72,yy-66); z=((q<34)&(q>24))|((np.abs(xx-72)<4)&(q<24))|((np.abs(yy-66)<4)&(q<24)); c=np.where(z[...,None],np.array(cl[1])*(.7+.6*n)[...,None],c)
    P['cloth']=img(c)
    sh={'R':((160,32,28),(206,160,70),2),'N':((236,222,190),(150,62,28),6),'C':((180,30,24),(226,170,50),4),'V':((168,36,30),(226,214,186),4)}[nat]; P['extra']=shield(208,61,*sh)
    P['extra2']=shield(208,62,*(((42,82,130),(222,206,160),2) if nat=='V' else ((56,42,30),(212,150,60),8)))
    iv=noise(200,208,4,30,63,3); yy,xx=np.mgrid[0:208,0:200]; P['extra3']=img((np.array([236,226,200])*(.84+.28*iv)[...,None])*(1-.45*np.clip((yy-150)/58,0,1))[...,None])
    lat=np.minimum(xx%25,yy%26)<5; w=(np.array([232,218,180])*(.9+.2*iv)[...,None]); P['extra4']=img(np.where((lat|(xx<9)|(xx>191)|(yy<9)|(yy>199))[...,None],np.array([120,34,24])*(.7+.6*iv)[...,None],w))
    P['grass']=flat(256,128,(86,104,44),71,.4,60,30); yy,xx=np.mgrid[0:64,0:192]; P['lamp']=img(np.array([255,196,96])*(1.05-.25*np.abs(np.sin(xx/192*np.pi*8)))[...,None]) if nat!='C' else img(np.array([236,54,32])*(1.15-.6*(np.abs(np.sin(xx/192*np.pi*6))<.25))[...,None]); P['dark']=flat(192,64,(62,46,32),73,.3,40,4)
    A=Image.new('RGBA',(S,S),(90,80,66,255))
    for k,(x,y,w,h) in BASIC.items(): assert P[k].size==(w,h),(k,P[k].size,(w,h)); A.paste(P[k],(x,y))
    return A
if __name__=='__main__':
    W=Image.new('RGB',(2048,2048))
    for i,n in enumerate('RNCV'):
        a=sheet(n); a.save('sheet_%s.png'%n); W.paste(a.convert('RGB'),(i%2*1024,i//2*1024))
    W.resize((1600,1600),Image.LANCZOS).save('sheets.png')
