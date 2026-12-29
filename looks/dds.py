import numpy as np, struct
from PIL import Image
def dxt1(a):
    """RGBA uint8 -> DXT1 blocks, alpha below 128 becomes a hole"""
    h,w=a.shape[:2]; b=a.reshape(h//4,4,w//4,4,4).transpose(0,2,1,3,4).reshape(-1,16,4).astype(np.float32); c=b[:,:,:3]; hole=b[:,:,3]<128; W=(~hole)[...,None].astype(np.float32); s=np.maximum(W.sum(1),1); m=(c*W).sum(1)/s; d=(c-m[:,None])*W
    cov=np.einsum('nki,nkj->nij',d,d); v=np.ones((len(c),3),np.float32)
    for _ in range(8): v=np.einsum('nij,nj->ni',cov,v)+1e-6; v/=np.linalg.norm(v,axis=1)[:,None]
    t=np.einsum('nki,ni->nk',d,v); t0=np.where(hole,-1e9,t).max(1); t1=np.where(hole,1e9,t).min(1); bad=t0<t1; t0[bad]=t1[bad]=0; k=(t0-t1)/16; hi=m+v*(t0-k)[:,None]; lo=m+v*(t1+k)[:,None]
    q=lambda x:(np.clip(np.rint(x[:,0]*31/255),0,31).astype(np.uint32)<<11)|(np.clip(np.rint(x[:,1]*63/255),0,63).astype(np.uint32)<<5)|np.clip(np.rint(x[:,2]*31/255),0,31).astype(np.uint32)
    e0,e1=q(hi),q(lo); H=hole.any(1); sw=np.where(H,e0>e1,e0<e1); e0,e1=np.where(sw,e1,e0),np.where(sw,e0,e1); u=lambda e:np.stack([(e>>11)*255/31,((e>>5)&63)*255/63,(e&31)*255/31],1); A,B=u(e0),u(e1); T=(H|(e0==e1))[:,None]
    P=np.stack([A,B,np.where(T,(A+B)/2,(2*A+B)/3),np.where(T,1e6,(A+2*B)/3)],1); i=((c[:,:,None]-P[:,None])**2).sum(3).argmin(2).astype(np.uint32); i[hole]=3; bits=(i<<(2*np.arange(16,dtype=np.uint32))).sum(1).astype(np.uint32)
    return np.stack([(e0|(e1<<16)).astype('<u4'),bits.astype('<u4')],1).tobytes()
def dxt5(px):                                            # one 4x4 block, RGBA uint8
    p=px.reshape(16,4).astype(float); a=p[:,3]; a0,a1=int(a.max()),int(a.min())
    if a0==a1: ab=bytes([a0,a1])+bytes(6)
    else:
        t=np.array([a0,a1]+[((7-i)*a0+i*a1)//7 for i in range(1,7)],float); i=np.abs(a[:,None]-t).argmin(1); v=sum(int(k)<<(3*j) for j,k in enumerate(i)); ab=bytes([a0,a1])+v.to_bytes(6,'little')
    s=a>8; c=p[s][:,:3] if s.any() else np.zeros((1,3)); m=c.mean(0); d=np.linalg.svd(c-m,full_matrices=False)[2][0] if len(c)>1 else np.ones(3); t=(c-m)@d; q=lambda e:tuple(int(round(np.clip(x,0,255)*k/255)) for x,k in zip(e,(31,63,31)))
    best=None
    for f in (1,.92,.84):
        e=[q(m+d*t.max()*f),q(m+d*t.min()*f)]; w=[r<<11|g<<5|b for r,g,b in e]
        if w[0]<w[1]: e.reverse(); w.reverse()
        u=[np.array([r*255/31,g*255/63,b*255/31]) for r,g,b in e]; T=np.array([u[0],u[1],(2*u[0]+u[1])/3,(u[0]+2*u[1])/3]); D=((p[:,None,:3]-T)**2).sum(2); i=D.argmin(1); err=(D.min(1)*(a/255)).sum()
        if best is None or err<best[0]: best=(err,struct.pack('<HHI',w[0],w[1],sum(int(k)<<(2*j) for j,k in enumerate(i))))
    return ab+best[1]
def save(im,path):
    im=im.convert('RGBA'); w,h=im.size; out=b''; n=0
    while True:
        a=np.asarray(im).copy()
        if n: a[...,3]=np.where(a[...,3]>=90,255,0)
        pw,ph=max(4,im.size[0]),max(4,im.size[1])
        if (pw,ph)!=im.size: a=np.pad(a,((0,ph-im.size[1]),(0,pw-im.size[0]),(0,0)),'edge')
        out+=dxt1(a); n+=1
        if im.size==(1,1): break
        im=im.resize((max(1,im.size[0]//2),max(1,im.size[1]//2)),Image.BOX)
    open(path,'wb').write(b'DDS '+struct.pack('<7I',124,0xA1007,h,w,max(1,w//4)*max(1,h//4)*8,0,n)+b'\0'*44+struct.pack('<2I4s5I',32,4,b'DXT1',0,0,0,0,0)+struct.pack('<5I',0x401008,0,0,0,0)+out)
