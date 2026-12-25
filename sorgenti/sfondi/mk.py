import numpy as np
from PIL import Image,ImageDraw,ImageFilter
W,H=1024,600; rng=np.random.default_rng(7)
def grad(stops,h=H):
    y=np.linspace(0,1,h); return np.stack([np.interp(y,[s[0] for s in stops],[s[1][k] for s in stops]) for k in range(3)],1)[:,None,:].repeat(W,1)
def stars(a,n,y1,mx=1.):
    for _ in range(n):
        x,y=rng.integers(2,W-2),rng.integers(0,y1); b=rng.random()**2*mx
        a[y,x]=np.maximum(a[y,x],255*b*np.array([.9,.92,1])); 
        if b>.6*mx: a[y,x-1]+=60*b;a[y,x+1]+=60*b;a[max(y-1,0),x]+=60*b;a[y+1,x]+=60*b
def save(a,n): Image.fromarray(np.clip(a,0,255).astype('uint8')).save(n,quality=92)
yy,xx=np.mgrid[0:H,0:W].astype(float)
# 1. anni 80
hz=392
a=np.zeros((H,W,3)); a[:hz]=grad([(0,(14,8,40)),(.45,(52,16,92)),(.8,(150,30,120)),(1,(240,90,110))],hz); stars(a,260,250)
cx,cy,R=512,300,250; d=np.hypot(xx-cx,yy-cy)
glow=np.exp(-((d-R).clip(0)/70)**1.2)*.55; a[:hz]+=(glow[...,None]*np.array([255,90,150]))[:hz]
t=((yy-(cy-R))/(2*R)).clip(0,1); sun=np.stack([255*np.ones_like(t),225-150*t,90+70*t],2)
gap=np.zeros((H,W),bool)
for i in range(9):
    y=cy-20+i*24; gap|=(yy>=y)&(yy<y+2+i*1.6)
m=(np.clip(R-d,0,1)*(~gap))[...,None]; m[hz:]=0; a=a*(1-m)+sun*m
# montagne
for col,edge,amp,seed,base in(((38,14,74),(255,80,190),70,3,330),((20,8,48),(80,220,255),48,9,366)):
    r=np.random.default_rng(seed); px=np.arange(0,W+80,40); py=base+r.uniform(-amp,amp*.35,len(px))+ -25*np.abs(px-512)/512
    line=np.interp(np.arange(W),px,py); mm=(yy>=line)&(yy<hz); a[mm]=np.array(col)+((yy-line)/90).clip(0,1)[mm][:,None]*np.array([26,8,40])
    e=np.exp(-np.abs(yy-line)/1.6)*(yy<hz); a+=e[...,None]*np.array(edge)*.75
# pavimento a griglia
f=yy[hz:]-hz+1; z=60/f; fl=np.zeros((H-hz,W,3)); fl[:]=(12,6,34)
gx=(xx[hz:]-512)*z; wv=np.minimum(np.abs((gx/ (58)) %1),1-np.abs((gx/58)%1))*58/z
gz=np.minimum((z*3.2)%1,1-(z*3.2)%1)/(60*3.2/f**2)
g=np.exp(-(wv/1.3)**2)+np.exp(-(gz/1.1)**2)+.35*np.exp(-(wv/5)**2)+.3*np.exp(-(gz/4)**2)
fl+=np.clip(g,0,1.3)[...,None]*np.array([230,50,190])*(np.clip(f/60,.25,1))[...,None]; a[hz:]=fl
a[hz-2:hz+2]=(255,170,220); save(a,'sfondo1.jpg')
# 2. spazio
def noise(sc,s):
    r=np.random.default_rng(s); o=np.zeros((H,W)); amp=1
    for k in range(5):
        n=max(2,int(sc*2**k)); im=Image.fromarray((r.random((max(2,n*H//W+1),n))*255).astype('uint8')).resize((W,H),Image.BICUBIC); o+=np.array(im,float)/255*amp; amp*=.55
    return (o-o.min())/(o.max()-o.min())
n1,n2,n3=noise(3,1),noise(4,5),noise(5,8)
a=grad([(0,(6,8,26)),(1,(10,6,30))]); a+=((n1-.45).clip(0)**1.4)[...,None]*np.array([190,60,230])*1.6+((n2-.5).clip(0)**1.4)[...,None]*np.array([30,150,230])*1.8+((n3-.6).clip(0)**1.3)[...,None]*np.array([255,120,90])*1.2
stars(a,900,H-2,.9)
px,py,pr=905,470,150; d=np.hypot(xx-px,yy-py); nx,ny=(xx-px)/pr,(yy-py)/pr; nz=np.sqrt((1-nx**2-ny**2).clip(0)); li=(nx*-.65+ny*-.55+nz*.5).clip(0)
band=.5+.5*np.sin(ny*11+n1*5); pc=band[...,None]*np.array([255,150,90])+(1-band[...,None])*np.array([190,70,120]); m=np.clip(pr-d,0,1)[...,None]
ring=lambda k:np.hypot((xx-px)*.93+(yy-py)*.36,((yy-py)*.93-(xx-px)*.36)*4.2)
rd=ring(0); rg=((rd>pr*1.35)&(rd<pr*1.95))*(.45+.4*np.sin(rd/4.5)); front=((yy-py)*.93-(xx-px)*.36)>0
back=(rg*(~front))[...,None]*.6; a=a*(1-back)+back*np.array([240,200,170]); a=a*(1-m)+pc*(li*1.05+.05)[...,None]*m; fr=(rg*front)[...,None]*.7; a=a*(1-fr)+fr*np.array([245,210,180])
save(a,'sfondo2.jpg')
# 3. sala giochi: figurine a quadretti
S={'pad':["..XX....XX..",".XXXXXXXXXX.","XX.XXXXXX.XX","X...XXXX.X.X","XX.XXXXXX.XX","XXXX....XXXX",".XX......XX."],'cuore':[".XX.XX.","XXXXXXX","XXXXXXX",".XXXXX.","..XXX..","...X..."],'stella':["...X...","...X...",".XXXXX.","..XXX..",".XX.XX.",".X...X."],
'moneta':[".XXXX.","XX..XX","X.XX.X","X.XX.X","XX..XX",".XXXX."],'razzo':["..X..",".XXX.",".X.X.",".XXX.","XXXXX","X.X.X"],'croce':["..XX..","..XX..","XXXXXX","XXXXXX","..XX..","..XX.."],'alieno':[".X....X.","..XXXX..",".XXXXXX.","XX.XX.XX","XXXXXXXX","X.X..X.X"]}
im=Image.fromarray(np.clip(grad([(0,(22,18,58)),(1,(8,10,30))]),0,255).astype('uint8')).convert('RGBA'); cols=[(255,90,150),(90,210,255),(255,200,80),(130,255,170),(190,130,255),(255,140,80)]
lay=Image.new('RGBA',(W+200,H+200)); dr=ImageDraw.Draw(lay); names=list(S); k=0
for r,y in enumerate(range(20,H+200,92)):
    for x in range(20+(r%2)*58,W+200,116):
        s=S[names[(k*3+r)%len(names)]]; c=cols[(k*2+r)%len(cols)]; q=5; k+=1
        for j,l in enumerate(s):
            for i,ch in enumerate(l):
                if ch=='X': dr.rectangle((x+i*q,y+j*q,x+i*q+q-2,y+j*q+q-2),fill=c+(105,))
lay=lay.rotate(-12,Image.BICUBIC).crop((100,100,100+W,100+H)); im.alpha_composite(lay); a=np.array(im.convert('RGB'),float)
v=1-.55*np.hypot((xx-512)/700,(yy-300)/420)**2; save(a*v.clip(.3,1)[...,None],'sfondo3.jpg')
