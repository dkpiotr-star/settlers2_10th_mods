# The lookout towers of the four nations: geometry, second texture layer, preview, icon. Door at -x, z up, one unit = the game's.
import numpy as np, os, subprocess, sys, struct
from PIL import Image
from atlas import sheet, BASIC, S
A3=lambda *a: np.array(a,float)
class M:
    def __init__(s): s.g=[]; s.r=np.random.default_rng(7); s.bone=0
    def grid(s,P,reg,uv=None,smooth=True,flip=False,two=False,turn=False,dens=1.):
        """P[m][n] points, texture runs along n (u) and m (v)"""
        P=np.asarray(P,float); m,n=P.shape[:2]; x,y,w,h=BASIC[reg]; uv=uv or (0,0,1,1); a,b=np.meshgrid(np.linspace(0,1,n),np.linspace(0,1,m)); 
        if turn: a,b=b,a
        U=np.dstack([(x+1.5+(uv[0]+(uv[2]-uv[0])*a)*(w-3))/S,(y+1.5+(uv[1]+(uv[3]-uv[1])*b)*(h-3))/S]); s.g.append((P,U,smooth,flip,s.bone,dens)); 
        if two: s.g.append((P,U,smooth,not flip,s.bone,dens*.5))
    def quad(s,a,b,c,d,reg,uv=None,**k): s.grid([[a,b],[d,c]],reg,uv,**k)       # a upper left, b upper right, c lower right, d lower left, seen from outside
    def cut(s,reg,w,h,sw,sh):                                                    # a random piece of a texture: w x h units, the whole texture is sw x sh units
        w=min(1,w/sw); h=min(1,h/sh); a=s.r.random()*(1-w); b=s.r.random()*(1-h); return (a,b,a+w,b+h)
    def box(s,a,b,w,h,reg,end='end',up=None,uv=None,taper=1.,skip='',scale=2.6,turnside=False):
        """beam from a to b, w wide, h high"""
        a,b=A3(*a),A3(*b); d=b-a; L=np.linalg.norm(d); d/=L; up=A3(*(up or ((0,0,1) if abs(d[2])<.9 else (1,0,0)))); x=np.cross(d,up); x/=np.linalg.norm(x); u=np.cross(x,d)
        q=lambda p,k:[p-x*w/2*k-u*h/2*k,p+x*w/2*k-u*h/2*k,p+x*w/2*k+u*h/2*k,p-x*w/2*k+u*h/2*k]; p,r=q(a,1.),q(b,taper)
        for i in range(4):
            j=(i+1)%4; t=[w,h,w,h][i]; f=uv or s.cut(reg,L,t,scale,.55 if reg.startswith('beam') else scale)
            s.quad(p[i],r[i],r[j],p[j],reg,f,flip=True)
        if 'b' not in skip: s.quad(r[1],r[0],r[3],r[2],end,flip=True)
        if 'a' not in skip: s.quad(p[0],p[1],p[2],p[3],end,flip=True)
    def block(s,lo,hi,reg,uv=None,scale=(2.4,2.4),top=None,skip=''):
        x0,y0,z0=lo; x1,y1,z1=hi; c=lambda w,h: uv or s.cut(reg,w,h,*scale)
        if '-x' not in skip: s.quad((x0,y1,z1),(x0,y0,z1),(x0,y0,z0),(x0,y1,z0),reg,c(y1-y0,z1-z0))
        if '+x' not in skip: s.quad((x1,y0,z1),(x1,y1,z1),(x1,y1,z0),(x1,y0,z0),reg,c(y1-y0,z1-z0))
        if '-y' not in skip: s.quad((x0,y0,z1),(x1,y0,z1),(x1,y0,z0),(x0,y0,z0),reg,c(x1-x0,z1-z0))
        if '+y' not in skip: s.quad((x1,y1,z1),(x0,y1,z1),(x0,y1,z0),(x1,y1,z0),reg,c(x1-x0,z1-z0))
        if '+z' not in skip: s.quad((x0,y1,z1),(x1,y1,z1),(x1,y0,z1),(x0,y0,z1),top or reg,c(x1-x0,y1-y0))
        if '-z' not in skip: s.quad((x0,y0,z0),(x1,y0,z0),(x1,y1,z0),(x0,y1,z0),top or reg,c(x1-x0,y1-y0))
    def rings(s,c,prof,reg,n=16,uv=(0,0,1,1),a0=0.,a1=2*np.pi,axis=None,smooth=True,flip=False,two=False):
        """prof: (radius, height) from top to bottom"""
        t=np.linspace(a0,a1,n+1); c=A3(*c); ax=A3(*(axis or (0,0,1))); ax/=np.linalg.norm(ax); e=A3(1,0,0) if abs(ax[0])<.9 else A3(0,1,0); x=e-ax*(e@ax); x/=np.linalg.norm(x); y=np.cross(ax,x)
        s.grid([[c+x*r*np.cos(q)+y*r*np.sin(q)+ax*z for q in t] for r,z in prof],reg,uv,smooth,flip,two)
    def pole(s,a,b,r,reg='beam',n=7,r2=None,scale=2.6):
        a,b=A3(*a),A3(*b); L=np.linalg.norm(b-a); r2=r if r2 is None else r2; ax=tuple((b-a)/L); f=s.cut(reg,L,.5,scale,.6); x,y,w,h=0,0,0,0
        t=np.linspace(0,2*np.pi,n+1); d=(b-a)/L; e=A3(1,0,0) if abs(d[0])<.9 else A3(0,1,0); X=e-d*(e@d); X/=np.linalg.norm(X); Y=np.cross(d,X)
        s.grid([[p+X*q*np.cos(k)+Y*q*np.sin(k) for k in t] for p,q in ((b,r2),(a,r))],reg,f,turn=True); s.grid([[b]*(n+1),[b+X*r2*np.cos(k)+Y*r2*np.sin(k) for k in t]],'end',(.2,.2,.8,.8),smooth=False)
    def tube(s,pts,rad,reg,n=8,uv=(0,0,1,1)):
        pts=np.array(pts,float); o=[]; X=None
        for i,p in enumerate(pts):
            d=pts[min(i+1,len(pts)-1)]-pts[max(i-1,0)]; d/=np.linalg.norm(d)
            if X is None: e=A3(0,0,1) if abs(d[2])<.9 else A3(1,0,0); X=e
            X=X-d*(X@d); X/=np.linalg.norm(X); Y=np.cross(d,X); o.append([p+(X*np.cos(k)+Y*np.sin(k))*rad[i] for k in np.linspace(0,2*np.pi,n+1)])
        s.grid(o[::-1],reg,uv)
    def rock(s,c,r,reg='stone'):
        c=A3(*c); k=s.r.uniform(.8,1.2,(6,8)); k[:,-1]=k[:,0]; f=s.cut(reg,r*2.4,r*1.6,2.4,2.4); o=[]
        for i,z in enumerate(np.linspace(1,-.35,6)):
            q=(max(0,1-abs(z)**2.6))**.5; o.append([c+A3(np.cos(t)*r*q*k[i,j],np.sin(t)*r*q*k[i,j],z*r*.8*(1 if i else k[0,0])) for j,t in enumerate(np.linspace(0,2*np.pi,8))])
        s.grid(o,reg,f)
    def roof(s,z0,z1,h0,h1,reg='roof',curve=0.,lift=0.,n=1,m=1,th=.09,uv=(0,0,1,1),under='beam3',edge='edge',ridge='edge',rr=.055):
        """square roof: half widths h0 below, h1 above; curve and lifted corners for the Chinese one"""
        def pt(side,a,t):                                                       # a -1..1 along the edge, t 0 top .. 1 bottom
            h=h1+(h0-h1)*(t if not curve else t**(1/(1+curve*.0))); z=z1+(z0-z1)*(1-(1-t)**(1+curve)) + lift*(abs(a)**3)*t**2; k=1+(.10 if lift else 0)*abs(a)**4*t; p=[(-h*k,-a*h*k),(a*h*k,-h*k),(h*k,a*h*k),(-a*h*k,h*k)][side]; return A3(p[0],p[1],z)
        for q in range(4):
            G=[[pt(q,a,t) for a in np.linspace(-1,1,n+1)] for t in np.linspace(0,1,m+1)]
            top=G; x,y,w,h=BASIC[reg]; k0=h1/h0; P=np.array(G); a,b=np.meshgrid(np.linspace(-1,1,n+1),np.linspace(0,1,m+1)); kk=(k0+(1-k0)*b); U=np.dstack([(x+2+((a*kk+1)/2*(uv[2]-uv[0])+uv[0])*(w-4))/S,(y+2+(b*(uv[3]-uv[1])+uv[1])*(h-4))/S]); s.g.append((P,U,True,False,s.bone,1.))
            E=[pt(q,a,1.) for a in np.linspace(-1,1,n+1)]; D=[p-A3(0,0,th) for p in E]; s.grid([E,D],edge if reg!='roof' or edge!='edge' else 'beam2',(0,.1,1,.45)); I=[A3(p[0]*.35,p[1]*.35,z0+(z1-z0)*(.42 if not curve else .12)) for p in D]; s.grid([D,I],under,(0,0,1,1),smooth=False,dens=.5)
            if ridge: s.tube([pt(q,-1,t)+A3(0,0,rr*.4) for t in np.linspace(0,1,max(2,m+1))],[rr]*max(2,m+1),ridge,6,(0,.35,1,.95))
    def shield(s,c,n,r,reg='extra'):
        c,n=A3(*c),A3(*n); n/=np.linalg.norm(n); x=np.cross(A3(0,0,1),n); x/=np.linalg.norm(x); u=np.cross(n,x); o=[]
        for q,z in ((0,.09),(.24,.06),(.75,.03),(1.,0.)): o.append((q,z))
        X,Y,W,H=BASIC[reg]; t=np.linspace(0,2*np.pi,11); P=np.array([[c+(x*np.cos(k)+u*np.sin(k))*r*q+n*z for k in t] for q,z in o]); U=np.array([[((X+W/2+np.cos(k)*q*W*.485)/S,(Y+H/2-np.sin(k)*q*H*.485)/S) for k in t] for q,z in o]); s.g.append((P,U,True,False,s.bone,1.))
    def door(s,px,py,pz,w,h,t=.09,z=0.):
        """the leaf hangs on the bone Door: points are relative to nothing, the file stores them in the resting place"""
        s.bone=1; x=px-t/2; k=6; s.quad((x,py+w,z+h),(x,py,z+h),(x,py,z),(x,py+w,z),'door',(1,0,0,1)); s.quad((x+t,py,z+h),(x+t,py+w,z+h),(x+t,py+w,z),(x+t,py,z),'door'); s.quad((x,py+w,z+h),(x+t,py+w,z+h),(x+t,py+w,z),(x,py+w,z),'beam3',(0,0,1,.2)); s.quad((x+t,py,z+h),(x,py,z+h),(x,py,z),(x+t,py,z),'beam3',(0,0,1,.2)); s.quad((x,py+w,z+h),(x,py,z+h),(x+t,py,z+h),(x+t,py+w,z+h),'beam3',(0,0,1,.2))
        s.tube([(x-.03,py+w*.86,z+h*.5),(x-.09,py+w*.86,z+h*.5)],[.045,.03],'gold',6); s.bone=0
    def finish(s,size=512):
        V=[];T=[];B=[]; ch=[]
        for P,U,sm,fl,b,de in s.g:
            m,n=P.shape[:2]; lu=np.linalg.norm(np.diff(P,axis=1),axis=2).sum(1).max(); lv=np.linalg.norm(np.diff(P,axis=0),axis=2).sum(0).max(); ch.append((lu*de**.5,lv*de**.5,m,n))
        lo,hi=2.,120.
        def pack(k):
            R=[(int(np.clip(round(a*k),2 if n==2 else n,size//2)),int(np.clip(round(c*k),2 if m==2 else m,size//2))) for a,c,m,n in ch]; o=sorted(range(len(R)),key=lambda i:(-R[i][1],-R[i][0])); x=y=1; row=0; pos=[0]*len(R)
            for i in o:
                w,h=R[i]
                if x+w+1>size: x=1; y+=row+1; row=0
                row=max(row,h)
                if y+h+1>size: return None
                pos[i]=(x,y,w,h); x+=w+1
            return pos
        for _ in range(16):
            k=(lo*hi)**.5
            if pack(k): lo=k
            else: hi=k
        pos=pack(lo); assert pos,'second layer too small'
        for (P,U,sm,fl,b,de),(x,y,w,h) in zip(s.g,pos):
            m,n=P.shape[:2]; a,c=np.meshgrid(np.linspace(0,1,n),np.linspace(0,1,m)); L=np.dstack([(x+.5+a*(w-1))/size,(y+.5+c*(h-1))/size]); sg=-1 if fl else 1
            def tri(i,j,k,N=None):
                pass
            cells=[(i,j) for i in range(m-1) for j in range(n-1)]
            if sm:
                N=np.zeros_like(P)
                for i,j in cells:
                    p,q,r,t=P[i,j],P[i,j+1],P[i+1,j+1],P[i+1,j]; f=np.cross(r-p,q-p)*.5+np.cross(t-p,r-p)*.5
                    for e in ((i,j),(i,j+1),(i+1,j+1),(i+1,j)): N[e]+=f
                if n>4 and np.allclose(P[:,0],P[:,-1],atol=1e-6): N[:,0]=N[:,-1]=N[:,0]+N[:,-1]
                for i in (0,m-1):
                    if np.allclose(P[i],P[i,0],atol=1e-6): N[i]=N[i].sum(0)
                N=N/(np.linalg.norm(N,axis=2)[...,None]+1e-12)*sg; base=len(V)
                for i in range(m):
                    for j in range(n): V.append((P[i,j],N[i,j],U[i,j],L[i,j])); B.append(b)
                F=[[base+i*n+j,base+i*n+j+1,base+(i+1)*n+j+1,base+(i+1)*n+j] for i,j in cells]
            else:
                F=[]
                for i,j in cells:
                    c4=((i,j),(i,j+1),(i+1,j+1),(i+1,j)); p,q,r,t=[P[e] for e in c4]; f=np.cross(r-p,q-p)+np.cross(t-p,r-p); f=f/(np.linalg.norm(f)+1e-12)*sg; F.append([len(V)+o for o in range(4)])
                    for e in c4: V.append((P[e],f,U[e],L[e])); B.append(b)
            for a4 in F:
                for q in ((0,2,1),(0,3,2)):
                    q=[a4[e] for e in q]; q=q if sg>0 else q[::-1]; p=[V[e][0] for e in q]
                    if np.linalg.norm(np.cross(p[1]-p[0],p[2]-p[0]))>1e-7: T.append(q)
        s.V=np.array([np.concatenate(v) for v in V],'<f4'); s.T=np.array(T,'<i4'); s.B=np.array(B); return s
    def tangents(s):
        P=s.V[:,:3]; U=s.V[:,6:8]; I=s.T; e1=P[I[:,1]]-P[I[:,0]]; e2=P[I[:,2]]-P[I[:,0]]; a=U[I[:,1]]-U[I[:,0]]; b=U[I[:,2]]-U[I[:,0]]; d=a[:,0]*b[:,1]-b[:,0]*a[:,1]; d=np.where(np.abs(d)<1e-12,1e-12,d); t=(e1*b[:,1:2]-e2*a[:,1:2])*np.sign(d)[:,None]; T=np.zeros_like(P)
        for k in range(3): np.add.at(T,I[:,k],t)
        N=s.V[:,3:6]; T=T-N*np.sum(T*N,1)[:,None]; l=np.linalg.norm(T,axis=1); bad=l<1e-9; T[bad]=np.cross(N[bad],[0,.31,.95]); return (-T/np.linalg.norm(T,axis=1)[:,None]).astype('<f4')
def corners(h): return [(-h,-h),(h,-h),(h,h),(-h,h)]
def arrow(m,z,h,side,w=.2,hh=.55,out=.02):                                       # a dark slit with a stone frame
    ax={'-y':(0,-1),'+y':(0,1),'+x':(1,0),'-x':(-1,0)}[side]; n=A3(ax[0],ax[1],0); r=A3(-ax[1],ax[0],0); c=n*(h+out)+A3(0,0,z); q=lambda a,b,o=0: c+r*a+A3(0,0,b)+n*o
    m.quad(q(-w/2,hh/2),q(w/2,hh/2),q(w/2,-hh/2),q(-w/2,-hh/2),'black')
    for a,b,W,H in ((0,hh/2+.06,w+.24,.12),(0,-hh/2-.05,w+.28,.10),(-w/2-.05,0,.10,hh),(w/2+.05,0,.10,hh)): p=q(a,b); m.box(p-r*W/2,p+r*W/2,.12,H,'block',end='block')
def wall(m,h,z0,z1,reg,door=None,taper=0.,scale=2.5,sides='-x+x-y+y'):          # four walls, the front one with a doorway (y0, y1, top)
    t=h-taper
    def q(a0,a1,b0,b1,side):
        k=lambda b: h+(t-h)*(b-z0)/(z1-z0); f=lambda a,b: {'-x':A3(-k(b),-a*k(b)/h,b),'+x':A3(k(b),a*k(b)/h,b),'-y':A3(a*k(b)/h,-k(b),b),'+y':A3(-a*k(b)/h,k(b),b)}[side]; o=(a0+h)/scale,(z1-b1)/scale*1.,(a1+h)/scale,(z1-b0)/scale; m.quad(f(a0,b1),f(a1,b1),f(a1,b0),f(a0,b0),reg,tuple(min(1,e) for e in o))
    for side in ('-x','+x','-y','+y'):
        if side not in sides: continue
        if side=='-x' and door:
            y0,y1,top=door; q(-h,-y1,z0,z1,side); q(-y0,h,z0,z1,side); q(-y1,-y0,top,z1,side); d=.24; x=-h; m.quad((x,y0,top),(x+d,y0,top),(x+d,y0,z0),(x,y0,z0),'block',(0,0,.2,1),flip=True); m.quad((x+d,y1,top),(x,y1,top),(x,y1,z0),(x+d,y1,z0),'block',(0,0,.2,1),flip=True); m.quad((x,y1,top),(x,y0,top),(x+d,y0,top),(x+d,y1,top),'block',(0,0,1,.1),flip=True); m.quad((x+d+.0,y1,top),(x+d,y0,top),(x+d,y0,z0),(x+d,y1,z0),'black')
        else: q(-h,h,z0,z1,side)
def quoins(m,h,z0,z1,n,reg='block',big=.36,small=.24,out=.05):
    dz=(z1-z0)/n
    for i in range(n):
        for k,(x,y) in enumerate(corners(h)):
            a,b=(big,small) if (i+k)%2 else (small,big); sx,sy=np.sign(x),np.sign(y); X=sorted((x+sx*out,x-sx*(a-out))); Y=sorted((y+sy*out,y-sy*(b-out))); m.block((X[0],Y[0],z0+i*dz+.012),(X[1],Y[1],z0+(i+1)*dz-.012),reg,scale=(1.5,2.4),skip='-z' if i else '')
def ladder(m,a,b,w,side,n,reg='beam3'):
    a,b,s=A3(*a),A3(*b),A3(*side)
    for k in (-1,1): m.pole(a+s*k*w/2,b+s*k*w/2,.035,reg,5)
    for i in range(1,n): p=a+(b-a)*i/n; m.pole(p-s*w*.6,p+s*w*.6,.024,'beam',5)
def barrel(m,c,r=.2,h=.46): m.rings(c,[(0,h),(r*.82,h),(r*.86,h),(r*1.04,h*.72),(r*1.06,h*.5),(r*1.04,h*.28),(r*.84,0)],'plank',12); [m.rings(c,[(r*1.075,h*q+.025),(r*1.085,h*q-.025)],'metal',12) for q in (.76,.24)]
def crate(m,c,a=.34): m.block(c,(c[0]+a,c[1]+a,c[2]+a*.85),'floor',scale=(1.2,1.2)); 
def spear(m,a,b): m.pole(a,b,.018,'beam',5); a,b=A3(*a),A3(*b); d=(b-a)/np.linalg.norm(b-a); m.tube([b,b+d*.07,b+d*.24],[.02,.048,.002],'metal',5)
def scrub(m,h,seed,n=16,r=(.08,.17)):
    g=np.random.default_rng(seed)
    for i in range(n):
        s=g.integers(0,4); a=g.uniform(-h,h)
        if s==0 and abs(a)<.95: continue
        o=h+g.uniform(.0,.12); p=[(-o,a),(o,a),(a,-o),(a,o)][s]; m.rock((p[0],p[1],.02),g.uniform(*r))
def ivy(m,x0,x1,z0,z1,side,h,out=.05):
    f=lambda a,b,o: {'+x':A3(h+o,a,b),'-y':A3(a,-h-o,b),'+y':A3(-a,h+o,b)}[side]; m.quad(f(x0,z1,out),f(x1,z1,out),f(x1,z0,out+.05),f(x0,z0,out+.05),'ivy')
def roman(m):
    h=1.13; m.block((-1.33,-1.33,-.25),(1.33,1.33,.16),'block',skip='-z'); m.block((-1.24,-1.24,.16),(1.24,1.24,.26),'block',skip='-z'); m.block((-1.62,-.62,-.25),(-1.30,.62,.10),'block',skip='-z+x')
    top=2.02; wall(m,h,.02,2.75,'stone',(-.70,.70,top)); quoins(m,h,.26,2.72,8); m.door(-.99,-.68,0,1.36,1.95,z=.03)
    for y in (-.80,.80): m.block((-1.24,y-.1,.1),(-1.08,y+.1,top),'block',skip='-z+x')
    m.block((-1.30,-.98,top),(-1.08,.98,top+.26),'block',skip='+x'); m.block((-1.34,-.16,top-.05),(-1.1,.16,top+.33),'block',skip='+x')
    for s in ('-y','+y','+x'): arrow(m,1.62,h,s)
    m.block((-1.30,-1.30,2.72),(1.30,1.30,2.86),'block'); m.block((-1.22,-1.22,2.86),(1.22,1.22,2.98),'block',skip='-z')
    lo,hi,z0,z1=1.02,.90,2.96,5.55
    for (a,b),(c,d) in zip(corners(lo),corners(hi)): m.box((a,b,z0),(c,d,7.35),.19,.19,'beam'); m.block((a-.15,b-.15,2.96),(a+.15,b+.15,3.12),'metal',uv=(0,0,1,.5))
    P=lambda k,z:(lambda q:[(a*q,b*q) for a,b in corners(1)])(lo+(hi-lo)*(z-z0)/(7.35-z0))[k]
    for k in range(4):
        j=(k+1)%4
        for z in (4.18,5.28): a,b=P(k,z),P(j,z); m.box((a[0]*1.1,a[1]*1.1,z),(b[0]*1.1,b[1]*1.1,z),.11,.15,'beam2')
        for zz,zt in ((3.12,4.12),(4.26,5.22)):
            a,b,c,d=P(k,zz),P(j,zt),P(j,zz),P(k,zt); m.box((a[0]*1.03,a[1]*1.03,zz),(b[0]*1.03,b[1]*1.03,zt),.08,.11,'beam2'); m.box((c[0]*.97,c[1]*.97,zz),(d[0]*.97,d[1]*.97,zt),.08,.11,'beam3')
    ladder(m,(.35,.1,2.98),(-.25,.1,5.6),.36,(0,1,0),10)
    m.block((-1.34,-1.34,5.50),(1.34,1.34,5.62),'floor',scale=(2.7,2.7))
    for t in np.linspace(-1.05,1.05,5): m.box((-1.46,t,5.42),(1.46,t,5.42),.12,.15,'beam3')
    for k,(x,y) in enumerate(corners(1)):
        a=P(k,4.75); m.box((a[0],a[1],4.72),(x*1.28,y*.9,5.42),.09,.09,'beam3'); m.box((a[0],a[1],4.72),(x*.9,y*1.28,5.42),.09,.09,'beam3')
    w=1.28
    for k in range(4):
        (a,b),(c,d)=corners(w)[k],corners(w)[(k+1)%4]; m.box((a,b,6.36),(c,d,6.36),.13,.09,'beam'); m.box((a,b,5.68),(c,d,5.68),.09,.11,'beam3')
        for t in np.linspace(.045,.955,9): x,y=a+(c-a)*t,b+(d-b)*t; m.box((x,y,5.62),(x,y,6.32+.0),.05 if a==c else .235,.235 if a==c else .05,'plank',uv=m.cut('plank',.25,.7,1.7,1.3)) if False else m.block((x-(.03 if a==c else .115),y-(.115 if a==c else .03),5.62),(x+(.03 if a==c else .115),y+(.115 if a==c else .03),6.32),'plank',scale=(1.9,1.1),skip='-z+z')
    for x,y in corners(w): m.box((x,y,5.55),(x,y,6.52),.15,.15,'beam')
    for k in range(4):
        (a,b),(c,d)=corners(.90)[k],corners(.90)[(k+1)%4]; m.box((a*1.12,b*1.12,7.30),(c*1.12,d*1.12,7.30),.12,.14,'beam2')
    m.roof(7.28,8.52,1.52,.06,uv=(0,.07,1,.97)); m.rings((0,0,8.46),[(0,.46),(.05,.42),(.09,.32),(.04,.24),(.05,.2),(.13,.1),(.1,0)],'gold',10)
    m.quad((-1.40,.36,6.30),(-1.40,-.36,6.30),(-1.44,-.33,5.05),(-1.44,.33,5.05),'cloth',two=True); m.pole((-1.41,-.46,6.31),(-1.41,.46,6.31),.028,'gold',6)
    m.quad((-1.45,.29,6.2),(-1.45,-.29,6.2),(-1.48,-.29,5.42),(-1.48,.29,5.42),'emblem')
    m.shield((1.36,.0,6.0),(1,0,0),.3); m.shield((0,-1.36,6.0),(0,-1,0),.3); m.shield((0,1.36,6.0),(0,1,0),.3)
    spear(m,(1.1,-.9,5.62),(1.24,-1.02,7.1)); spear(m,(1.0,-1.0,5.62),(1.06,-1.2,7.0)); m.rings((-.0,0,6.86),[(.03,.3),(.03,.16),(.13,.13),(.12,-.08),(0,-.1)],'lamp',8); m.pole((0,0,7.0),(0,0,7.9),.012,'metal',4)
    ivy(m,-1.2,.35,.05,2.3,'+x',h); ivy(m,.1,1.2,.1,1.9,'-y',h); barrel(m,(.55,-1.42,0)); barrel(m,(.98,-1.46,0),.17,.4); crate(m,(-1.0,1.28,0)); scrub(m,1.34,5,20)
def african(m):
    n=24; off=np.pi/n; R=lambda z:1.24-.10*z; sect=np.linspace(0,2*np.pi,n+1)+off; dz=2.45
    for lo,hi in ((0.,dz),(dz,3.05)):
        for i in range(n):
            a,b=sect[i],sect[i+1]; mid=(a+b)/2
            if lo==0 and abs(((mid-np.pi+np.pi)%(2*np.pi))-np.pi)<np.radians(37.6): continue
            f=lambda t,z:A3(np.cos(t)*R(z),np.sin(t)*R(z),z); u0,u1=(i%12)/12,(i%12+1)/12; m.g and None; G=[[f(a,hi),f(b,hi)],[f(a,lo),f(b,lo)]]; x,y,w,h=BASIC['stone']; U=np.array([[((x+2+u*(w-4))/S,(y+2+(3.05-z)/3.05*(h-4))/S) for u in (u0,u1)] for z in (hi,lo)]); m.g.append((np.array(G),U,True,False,0,1.)); 
    m.g=[(P,U,sm,fl,b,d) if P.shape!=(2,2,3) else (P,U,'round',fl,b,d) for P,U,sm,fl,b,d in m.g]
    m.rings((0,0,0),[(1.42,.18),(1.46,-.2)],'stone',20,(0,.8,1,1)); m.rings((0,0,.18),[(1.1,.02),(1.42,0)],'stone',20,(0,.6,1,.75))
    for y in (-.80,.80): m.box((-1.0,y,0),(-1.0,y,2.5),.30,.42,'beam3'); m.pole((-1.23,y,0),(-1.2,y,2.72),.10,'beam',8,.085)
    m.box((-1.05,-1.12,2.56),(-1.05,1.12,2.56),.5,.2,'beam'); m.pole((-1.3,-1.2,2.66),(-1.3,1.2,2.66),.07,'beam2',7); m.quad((-.72,.7,2.45),(-.72,-.7,2.45),(-.72,-.7,0),(-.72,.7,0),'black'); m.door(-.95,-.686,0,1.37,2.36,z=.02)
    m.quad((-1.24,.6,2.62),(-1.24,-.6,2.62),(-1.34,-.52,2.12),(-1.34,.52,2.12),'cloth',(0,.2,1,1),two=True)
    m.rings((0,0,2.98),[(.8,.16),(1.0,.14),(1.05,.02),(.96,-.02)],'beam',24)
    pl=5.95
    for i in range(10):
        a=2*np.pi*i/10+.3; b=a+.55; m.pole((np.cos(a)*.86,np.sin(a)*.86,2.95),(np.cos(b)*.62,np.sin(b)*.62,pl),.085,['beam','beam2','beam3'][i%3],7,.07)
    for z,r in ((3.35,.86),(4.1,.79),(4.85,.73),(5.5,.68)): m.rings((0,0,z),[(r+.05,.07),(r+.075,0),(r+.05,-.07)],'rope',14,(0,0,1,.7))
    m.rings((0,0,3.),[(.50,2.9),(.66,0)],'dark',12)
    m.rings((0,0,pl),[(0,.10),(1.18,.10)],'floor',16); m.rings((0,0,pl),[(1.18,.10),(1.18,-.06)],'beam2',16,(0,0,1,.3)); m.rings((0,0,pl),[(1.18,-.06),(.3,-.10)],'floor',16)
    for i in range(12): a=2*np.pi*i/12; m.pole((np.cos(a)*.3,np.sin(a)*.3,pl-.12),(np.cos(a)*1.32,np.sin(a)*1.32,pl-.12),.05,'beam3',5)
    for i in range(8): a=2*np.pi*i/8+.2; m.pole((np.cos(a)*.72,np.sin(a)*.72,5.1),(np.cos(a)*1.1,np.sin(a)*1.1,pl-.1),.05,'beam3',5)
    for i in range(12): a=2*np.pi*i/12; m.pole((np.cos(a)*1.12,np.sin(a)*1.12,pl+.05),(np.cos(a)*1.17,np.sin(a)*1.17,pl+.86),.035,'beam',5)
    for z in (pl+.45,pl+.80): m.rings((0,0,z),[(1.16,.045),(1.21,0),(1.16,-.045)],'rope',14,(0,0,1,.8))
    m.rings((0,0,pl+.1),[(1.13,.30),(1.11,0)],'cloth',16,(0,.28,1,.55),two=True)
    for i in range(4): a=np.pi/4+i*np.pi/2; m.pole((np.cos(a)*.98,np.sin(a)*.98,pl),(np.cos(a)*.95,np.sin(a)*.95,7.55),.06,'beam',7)
    m.rings((0,0,7.3),[(.02,1.42),(.16,1.22),(.62,.80),(1.08,.34),(1.50,-.08)],'roof',20,(0,0,1,1)); m.rings((0,0,7.3),[(1.50,-.08),(1.44,-.17),(.2,.9)],'edge',20,(0,.2,1,1)); m.rings((0,0,8.32),[(.0,.42),(.09,.36),(.06,.22),(.17,.14),(.20,-.02)],'rope',12)
    for i in range(4):
        a=np.pi/4+i*np.pi/2; c,q=np.cos(a),np.sin(a); t=np.linspace(0,1,6); m.tube([(c*(1.2+.52*np.sin(k*2.5)),q*(1.2+.52*np.sin(k*2.5)),pl-.05+1.75*k**1.25) for k in t],[.105*(1-k)**.7+.004 for k in t],'extra3',6); m.rings((c*1.22,q*1.22,pl-.02),[(.12,.09),(.13,-.05)],'rope',8)
    for a,k in ((0,'extra'),(np.pi/2,'extra2'),(-np.pi/2,'extra2')): m.shield((np.cos(a)*1.27,np.sin(a)*1.27,pl+.52),(np.cos(a),np.sin(a),0),.31,k); m.shield((np.cos(a)*1.10,np.sin(a)*1.10,1.75),(np.cos(a),np.sin(a),.1),.33,'extra2' if k=='extra' else 'extra')
    ladder(m,(1.62,.45,0),(1.02,.45,3.08),.36,(0,1,0),10); 
    for p,r in (((.35,-1.62,0),.2),((.78,-1.45,0),.15),((-.55,1.6,0),.18)): m.rings(p,[(r*.55,r*2.1),(r*.5,r*1.9),(r*.95,r*1.35),(r,r*.9),(r*.6,0)],'plain',8); m.rings(p,[(0,r*2.02),(r*.52,r*2.02)],'black',8)
    spear(m,(.9,.5,pl+.1),(1.0,.72,7.35)); scrub(m,1.36,9,11)
def chinese(m):
    h=1.62; m.block((-1.86,-1.86,-.25),(1.86,1.86,.14),'block',skip='-z',scale=(3.6,3.0)); m.block((-1.76,-1.76,.14),(1.76,1.76,.24),'block',skip='-z',scale=(3.6,2.4)); m.block((-2.16,-.62,-.25),(-1.84,.62,.09),'block',skip='-z+x')
    top=2.0; wall(m,h,.02,1.5,'stone',(-.76,.76,1.5),scale=3.4); wall(m,h-.06,1.48,2.55,'plain',(-.76,.76,top),scale=3.4); m.door(-1.56,-.74,0,1.48,1.95,z=.02)
    for y in (-.84,.84): m.block((-1.74,y-.09,.08),(-1.52,y+.09,top+.05),'beam',uv=(.1,0,.3,1),skip='-z+x')
    m.box((-1.64,-1.0,top+.1),(-1.64,1.0,top+.1),.24,.2,'beam'); m.block((-1.71,-1.7,1.44),(-1.5,-.86,1.56),'block'); m.block((-1.71,.86,1.44),(-1.5,1.7,1.56),'block')
    for s in ('y','x'):
        for q in ((-1,1) if s=='y' else (1,)):
            lo,hi=((-1.7,q*1.6-.1,1.44),(1.7,q*1.6+.1,1.56)) if s=='y' else ((1.5,-1.7,1.44),(1.7,1.7,1.56)); m.block(lo,hi,'block',scale=(3.6,2.4))
            for t in (-.8,.0,.8):
                c=(t,q*1.575,2.05) if s=='y' else (1.575,t,2.05); d=(0,q*.02,0) if s=='y' else (.02,0,0); w=.30; r=(q*-1,0) if s=='y' else (0,1); r=(-r[0],r[1]) if s=='y' else r; f=lambda a,b:A3(c[0]+d[0]+r[0]*a,c[1]+d[1]+r[1]*a,c[2]+b); 
                if s=='y' and q<0: f=lambda a,b:A3(c[0]+a,c[1]-.02,c[2]+b)
                if s=='y' and q>0: f=lambda a,b:A3(c[0]-a,c[1]+.02,c[2]+b)
                m.quad(f(-w,.34),f(w,.34),f(w,-.34),f(-w,-.34),'extra4')
    for x,y in corners(1.60): m.pole((x,y,.2),(x,y,2.75),.13,'beam',7); m.rings((x,y,.2),[(.17,.16),(.2,.02)],'block',7,(0,0,1,.12))
    def deck(z,w,hh):
        for k in range(4):
            (a,b),(c,d)=corners(w)[k],corners(w)[(k+1)%4]
            for q in (hh,hh*.5): m.box((a,b,z+q),(c,d,z+q),.06,.07,'beam')
            for t in np.linspace(.14,.86,4): m.box((a+(c-a)*t,b+(d-b)*t,z),(a+(c-a)*t,b+(d-b)*t,z+hh),.05,.05,'beam2')
        for x,y in corners(w): m.pole((x,y,z-.05),(x,y,z+hh+.12),.05,'gold',6)
    def tier(z0,z1,h0,h1,lift): m.roof(z0,z1,h0,h1,curve=.75,lift=lift,n=6,m=3,th=.08,uv=(0,.06,1,.96),edge='edge',rr=.05); [m.tube([(x*h0*1.02,y*h0*1.02,z0+lift*.9),(x*h0*1.11,y*h0*1.11,z0+lift*1.02+.05),(x*h0*1.15,y*h0*1.15,z0+lift+.24)],[.06,.055,.012],'gold',6) for x,y in corners(1.)]
    for k in range(4):
        (a,b),(c,d)=corners(1.55)[k],corners(1.55)[(k+1)%4]; m.box((a,b,2.6),(c,d,2.6),.16,.2,'beam')
    tier(2.62,3.55,2.02,.98,.30)
    m.block((-1.0,-1.0,3.4),(1.0,1.0,3.66),'beam3',uv=(0,0,1,1)); hh=.86; wall(m,hh,3.6,4.75,'plain',scale=2.2); deck(3.66,1.08,.36)
    for s,(a,b) in zip(('-x','+x','-y','+y'),((-1,0),(1,0),(0,-1),(0,1))):
        n=A3(a,b,0); r=A3(-b,a,0); c=n*(hh+.02)+A3(0,0,4.22); m.quad(c-r*.52+A3(0,0,.38),c+r*.52+A3(0,0,.38),c+r*.52-A3(0,0,.42),c-r*.52-A3(0,0,.42),'extra4')
    for x,y in corners(hh): m.pole((x,y,3.6),(x,y,4.9),.09,'beam',6)
    for k in range(4):
        (a,b),(c,d)=corners(hh)[k],corners(hh)[(k+1)%4]; m.box((a,b,4.78),(c,d,4.78),.14,.16,'beam')
    tier(4.78,5.62,1.52,.74,.26)
    m.block((-.98,-.98,5.55),(.98,.98,5.70),'floor',scale=(2,2)); deck(5.70,.96,.52)
    for x,y in corners(.70): m.pole((x,y,5.6),(x,y,7.2),.075,'beam',6)
    for k in range(4):
        (a,b),(c,d)=corners(.70)[k],corners(.70)[(k+1)%4]; m.box((a,b,7.0),(c,d,7.0),.12,.16,'beam'); m.box((a,b,6.80),(c,d,6.80),.05,.06,'gold',end='gold')
        for t in (.12,.88): m.box((a+(c-a)*t,b+(d-b)*t,6.95),(a+(c-a)*(t+(.0 if t<.5 else .0)),b+(d-b)*t,6.72),.05,.12,'beam2')
    tier(7.02,8.22,1.36,.05,.28); m.rings((0,0,8.14),[(0,.72),(.03,.55),(.10,.46),(.04,.36),(.14,.24),(.06,.12),(.18,.02)],'gold',6)
    for x,y in ((-1.98,-1.98),(-1.98,1.98),(1.98,-1.98),(1.98,1.98)): c=(x*.98,y*.98,2.36); m.pole((c[0],c[1],2.5),(c[0],c[1],2.9),.012,'metal',4); m.rings(c,[(0,.20),(.08,.19),(.15,.08),(.15,-.06),(.08,-.17),(0,-.18)],'lamp',6); m.rings(c,[(.085,.235),(.085,.175)],'gold',8); m.rings(c,[(.085,-.15),(.05,-.30)],'gold',8)
    m.rings((0,0,6.62),[(0,.18),(.10,.16),(.17,.05),(.17,-.06),(.10,-.17),(0,-.18)],'lamp',6); m.pole((0,0,6.8),(0,0,7.6),.012,'metal',4)
    for q in (-1.30,1.30): m.quad((-1.74,q+.24,2.45),(-1.74,q-.24,2.45),(-1.78,q-.22,1.35),(-1.78,q+.22,1.35),'cloth',two=True)
    spear(m,(.5,-.6,5.7),(.62,-.78,7.0)); m.shield((1.04,0,5.98),(1,0,0),.26); m.rings((.9,-2.02,0),[(.10,.44),(.12,.40),(.21,.26),(.20,.12),(.11,0)],'plain',12); crate(m,(-1.0,1.92,0),.32); scrub(m,1.88,13,9,(.07,.14))
def viking(m):
    h=1.32; wall(m,h,-.1,2.1,'stone',(-.70,.70,2.1),taper=.08,scale=2.7); m.door(-1.24,-.637,0,1.30,2.2,z=.02)
    m.quad((-1.02,.7,2.4),(-1.02,-.7,2.4),(-1.02,-.7,0),(-1.02,.7,0),'black')
    for y in (-.78,.78): m.box((-1.30,y,0),(-1.30,y,2.42),.22,.26,'beam'); 
    m.box((-1.32,-1.02,2.44),(-1.32,1.02,2.44),.30,.26,'beam2'); quoins(m,1.28,.0,2.05,5,big=.44,small=.3,out=.06)
    for s in ('-y','+y','+x'): arrow(m,1.3,h-.05,s,.2,.5)
    for k in range(4):
        (a,b),(c,d)=corners(1.30)[k],corners(1.30)[(k+1)%4]; m.pole((a*1.12,b*1.12,2.16+.12*(k%2)) if a!=c else (a,b*1.12,2.28),(c*1.12,d*1.12,2.16+.12*(k%2)) if a!=c else (c,d*1.12,2.28),.12,'beam2',7)
    m.block((-1.30,-1.30,2.08),(1.30,1.30,2.2),'floor',scale=(2.6,2.6)); lo,hi=1.12,.94; wall(m,lo,2.2,5.4,'plank',taper=lo-hi,scale=2.4)
    for (a,b),(c,d) in zip(corners(lo),corners(hi)): m.pole((a,b,2.1),(c*.97,d*.97,7.0),.15,'beam',7,.12)
    for z,r,w in ((3.15,1.10,'beam3'),(4.55,1.02,'beam3')):
        for k in range(4): (a,b),(c,d)=corners(r)[k],corners(r)[(k+1)%4]; m.box((a*1.1,b*1.1,z),(c*1.1,d*1.1,z),.12,.17,w)
    for k in range(4):
        (a,b),(c,d)=corners(1.105)[k],corners(1.105)[(k+1)%4]; m.box((a*.98,b*.98,3.25),(c*.93,d*.93,4.46),.07,.12,'beam3'); m.box((c*.98,d*.98,3.25),(a*.93,b*.93,4.46),.07,.12,'beam2')
    for s,(a,b) in (('x',(1,0)),('y',(0,-1)),('z',(0,1)),('w',(-1,0))):
        n=A3(a,b,0); r=A3(-b,a,0)
        for t,k in ((-.5,'extra'),(.5,'extra2')): m.shield(tuple(n*1.17+r*t+A3(0,0,2.72)),(a,b,0),.31,k)
    def skirt(z0,z1,h0,h1): m.roof(z0,z1,h0,h1,th=.13,uv=(0,0,1,.7),edge='roof',ridge='beam3',rr=.06)
    skirt(4.95,5.55,1.52,.95)
    m.block((-1.25,-1.25,5.48),(1.25,1.25,5.62),'floor',scale=(2.6,2.6)); w=1.2
    for k in range(4):
        (a,b),(c,d)=corners(w)[k],corners(w)[(k+1)%4]; m.pole((a*1.08,b*1.08,6.30) if a==c else (a*1.12,b,6.38),(c*1.08,d*1.08,6.30) if a==c else (c*1.12,d,6.38),.07,'beam',7)
        for t in np.linspace(.08,.92,6): x,y=a+(c-a)*t,b+(d-b)*t; q=(.03,.125) if a==c else (.125,.03); m.block((x-q[0],y-q[1],5.6),(x+q[0],y+q[1],6.24+.05*np.sin(t*20)),'plank',scale=(1.9,1.2),skip='-z')
    for k in range(4):
        (a,b),(c,d)=corners(.95)[k],corners(.95)[(k+1)%4]; m.box((a,b,7.0),(c,d,7.0),.14,.17,'beam2')
    skirt(6.92,7.5,1.62,1.02); skirt(7.36,7.98,1.22,.66); skirt(7.84,8.72,.86,.05)
    for z,r,s in ((6.92,1.60,.72),(4.95,1.5,.62)):
        for x,y in corners(1.):
            t=np.linspace(0,1,7); p=[(x*(r-.12+s*(.50*k-.10*np.sin(k*5))),y*(r-.12+s*(.50*k-.10*np.sin(k*5))),z+s*(.05+.66*k**1.4)) for k in t]; m.tube(p,[s*q for q in (.15,.15,.14,.13,.125,.15,.10)],'beam',7); e=A3(*p[-1]); d=A3(x,y,0)/2**.5; m.tube([e-d*.1*s+A3(0,0,.03),e+d*.16*s+A3(0,0,.03),e+d*.42*s-A3(0,0,.05)],[.14*s,.17*s,.05*s],'beam2',7); m.tube([e-d*.05*s+A3(0,0,.08*s),e-d*.2*s+A3(0,0,.26*s)],[.045*s,.004],'gold',5)
    m.box((0,0,8.55),(0,0,9.05),.09,.09,'beam'); m.quad((.02,0,9.14),(.46,0,9.05),(.40,0,8.86),(.02,0,8.80),'gold',two=True); m.rings((0,0,9.05),[(0,.2),(.07,.13),(0,.06)],'gold',8)
    m.quad((-1.36,.34,6.2),(-1.36,-.34,6.2),(-1.40,-.31,5.12),(-1.40,.31,5.12),'cloth',two=True); m.rings((0,0,6.75),[(0,.16),(.12,.12),(.13,-.08),(0,-.1)],'lamp',8); m.pole((0,0,6.8),(0,0,7.6),.012,'metal',4)
    spear(m,(.8,.8,5.6),(1.0,1.05,7.0)); spear(m,(.9,.6,5.6),(1.12,.72,6.95)); ladder(m,(1.75,-.55,0),(1.16,-.55,2.35),.36,(0,1,0),8); ivy(m,-.2,1.15,.0,1.7,'-y',h)
    for i in range(7): z=.09+.17*(i//3 if i<6 else 2); y=(-.32+.19*(i%3)+(.09 if i//3 else 0)); m.pole((-.9+(i%3)*.0,1.50+.18*(i%3) if i<3 else 1.59+.18*(i%3) if i<5 else 1.68,.09 if i<3 else .25 if i<5 else .41),(.05,1.50+.18*(i%3) if i<3 else 1.59+.18*(i%3) if i<5 else 1.68,.09 if i<3 else .25 if i<5 else .41),.09,'dark',8) if i<6 else None
    barrel(m,(.9,1.55,0),.2,.46); scrub(m,1.36,17,12,(.09,.2))
NAT={'R':roman,'N':african,'C':chinese,'V':viking}
def make(n):
    m=M(); NAT[n](m)
    # round stone base of the African tower: normals of a cylinder, not of its flat pieces
    m.g=[(P,U,True if sm=='round' else sm,f,b,d) for P,U,sm,f,b,d in m.g]; m.finish(512); V=m.V
    a=sheet(n); a.save('sheet_%s.png'%n); np.asarray(a).tofile('%s.tex'%n); open('%s.mesh'%n,'wb').write(struct.pack('<ii',len(V),len(m.T))+V.tobytes()+m.T.tobytes()); print(n,len(V),'points',len(m.T),'triangles, height %.2f'%V[:,2].max(),'half width %.2f'%np.abs(V[:,:2]).max()); return m
def bake(n,rays):
    subprocess.run([os.environ['S2_TOOLS']+'/rt.exe','bake',n+'.mesh',n+'.tex',n+'.aof','512',str(rays),'3.0'],check=True); a=np.fromfile(n+'.aof','<f4').reshape(512,512); m=a<0; a=np.where(m,0,a); g=np.clip(1.32*a**1.25,0,1); w=(~m).astype(float)
    for _ in range(3):                                                           # spread the edge over the gaps
        s=sum(np.roll(g*w,(i,j),(0,1)) for i in(-1,0,1) for j in(-1,0,1)); c=sum(np.roll(w,(i,j),(0,1)) for i in(-1,0,1) for j in(-1,0,1)); q=(w==0)&(c>0); g[q]=(s/np.maximum(c,1))[q]; w[q]=1
    g=np.where(w>0,g,.6); im=Image.fromarray((g*255).astype(np.uint8)); im.save('light_%s.png'%n); np.asarray(im).tofile(n+'.ao'); return im
def view(n,w,h,yaw,pit,cz,hh,aa,out,cx=0,cy=0):
    subprocess.run([os.environ['S2_TOOLS']+'/rt.exe','view',n+'.mesh',n+'.tex',n+'.ao','%s.rgba'%out,str(w),str(h),str(yaw),str(pit),str(cx),str(cy),str(cz),str(hh),str(aa)],check=True); im=Image.fromarray(np.fromfile('%s.rgba'%out,np.uint8).reshape(h,w,4),'RGBA'); return im
if __name__=='__main__':
    n=sys.argv[1]; make(n); bake(n,int(sys.argv[2]) if len(sys.argv)>2 else 24); W=Image.new('RGBA',(1200,1000),(96,118,70,255))
    for i,y in enumerate((225,45)): im=view(n,600,1000,y,32,4.1,5.4,2,'v'+n); W.paste(im,(i*600,0),im)
    W.convert('RGB').save('view_%s.png'%n)
