# Icons of the four towers into copies of the game's icon sheets; only the blocks under the tower are written anew
import numpy as np, os, struct, sys
from PIL import Image, ImageFilter
import tower
from dds import dxt5
G='game/'; O='new/'
def icon(n,box):                                         # tower drawn into the box of the old one: centre x, top, bottom
    cx,top,bot=box; big=tower.view(n,480,960,225,32,4.3,5.6,2,'i'+n); big=big.crop(big.getchannel('A').getbbox()); H=bot-top; k=H/big.height; W=round(big.width*k)
    a=np.asarray(big).astype(float); al=a[...,3:]/255; pm=Image.fromarray(np.uint8(np.clip(a[...,:3]*al*1.12+4*al,0,255))); s=np.asarray(pm.resize((W,H),Image.LANCZOS)).astype(float); m=np.asarray(big.getchannel('A').resize((W,H),Image.LANCZOS)).astype(float)/255
    rgb=np.clip(s/np.maximum(m[...,None],.02),0,255); r=Image.fromarray(np.uint8(rgb)).filter(ImageFilter.UnsharpMask(.7,70,2)); return Image.merge('RGBA',(*r.split(),Image.fromarray(np.uint8(np.clip(m*255,0,255)))))
sheets=[('uiBuildings0','R'),('uiBuildings1','N'),('uiBuildings2','C'),('uiBuildings3','V')]
sheets=[s for s in sheets if os.path.exists(G+s[0]+'.dds')]            # the base game has no Vikings
show=Image.new('RGB',(1320,560),(52,40,28)); X0,X1,Y0,Y1=404,484,0,84
for i,(f,n) in enumerate(sheets):
    b=bytearray(open(G+f+'.dds','rb').read()); im=Image.open(G+f+'.dds').convert('RGBA'); old=im.crop((X0,Y0,X1,Y1)); ic=icon(n,(0,3,73)); new=Image.new('RGBA',old.size); keep=np.asarray(old).copy(); keep[73:]=0
    x=(440-X0)-ic.width//2; new.paste(ic,(x,3)); a=np.asarray(new)
    below=np.asarray(old)[76:].copy(); a=a.copy(); a[76:]=below                 # the picture of the row below may begin here
    for y in range(Y0,Y1,4):
        for xx in range(X0,X1,4):
            o=128+((y//4)*128+xx//4)*16; b[o:o+16]=dxt5(a[y-Y0:y-Y0+4,xx-X0:xx-X0+4])
    open(O+f+'.dds','wb').write(b); chk=Image.open(O+f+'.dds').convert('RGBA'); print(f,ic.size,'outside changed',int((np.asarray(chk).astype(int)-np.asarray(im))[:,:X0].any())+int((np.asarray(chk).astype(int)-np.asarray(im))[:,X1:].any()))
    for j,q in enumerate((old,chk.crop((X0,Y0,X1,Y1)))): q=q.resize((264,277),Image.LANCZOS); show.paste(q,(i*330,j*280),q)
show.save('preview_icons.png')
