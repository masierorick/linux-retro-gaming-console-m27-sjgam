import glob,re,os
from PIL import Image,ImageDraw,ImageFont,ImageFilter,ImageChops
import numpy as np
from fontTools.ttLib import TTFont
if not glob.glob('*.ttf'):
    for f in glob.glob('x/*/package/files/*-latin-[0-9]*-normal.woff'):
        n=re.search(r'files/(.*)-latin-(\d+)',f); t=TTFont(f); t.flavor=None; t.save(f'{n[1]}-{n[2]}.ttf')
F=lambda n,s: ImageFont.truetype(n+'.ttf',s)
W,H=1024,82
def mask(t,f,sp=0):
    """testo -> maschera L ritagliata, con spaziatura"""
    w=sum(int(f.getlength(c))+sp for c in t)+40; m=Image.new('L',(w,f.size*2),0); d=ImageDraw.Draw(m); x=20
    for c in t: d.text((x,f.size//3),c,font=f,fill=255); x+=f.getlength(c)+sp
    return m.crop(m.getbbox())
def grad(size,stops):
    w,h=size; a=np.zeros((h,w,3)); ys=np.linspace(0,1,h)
    for k in range(3): a[:,:,k]=np.interp(ys,[s[0] for s in stops],[s[1][k] for s in stops])[:,None]
    return Image.fromarray(a.astype('uint8')).convert('RGBA')
def hx(s): return tuple(int(s[i:i+2],16) for i in(0,2,4))
def put(im,m,xy,fill):
    c=fill if isinstance(fill,Image.Image) else Image.new('RGBA',m.size,fill)
    l=Image.new('RGBA',im.size); l.paste(c,xy,m); im.alpha_composite(l)
def grow(m,r):
    p=Image.new('L',(m.width+2*r,m.height+2*r)); p.paste(m,(r,r)); return p.filter(ImageFilter.MaxFilter(2*r+1))
def glow(im,m,xy,col,r,k=1.5):
    p=Image.new('L',(m.width+6*r,m.height+6*r)); p.paste(m,(3*r,3*r)); p=p.filter(ImageFilter.GaussianBlur(r)).point(lambda v:min(255,int(v*k))); put(im,p,(xy[0]-3*r,xy[1]-3*r),col+(255,))
PAD=["..XXXX......XXXX..",".XXXXXXXXXXXXXXXX.","XXX.XXXXXXXXXXXXXX","XX...XXXXXXXXXX.XX","XXX.XXX..X..X.X.XX","XXXXXXXXXXXXXXX.XX","XXXXX........XXXXX","XXXX..........XXXX",".XX............XX."]
def pad(s):
    m=Image.new('L',(len(PAD[0])*s,len(PAD)*s)); d=ImageDraw.Draw(m)
    for y,r in enumerate(PAD):
        for x,c in enumerate(r):
            if c=='X': d.rectangle((x*s,y*s,x*s+s-1,y*s+s-1),fill=255)
    return m
def new(): return Image.new('RGBA',(W,H))
def cx(*w): return (W-sum(w))//2
def a():  # sala giochi: pixel, oro e ombra a gradini
    im=new(); f=F('press-start-2p-400',26); m=mask('LINUX RETRO GAMING CONSOLE',f,0); p=pad(3); x=cx(p.width+20,m.width); y=28
    for q,xy in((p,(x,y)),(m,(x+p.width+20,y+(p.height-m.height)//2))):
        for k in range(5,0,-1): put(im,q,(xy[0]+k,xy[1]+k),hx('7a1f2b')+(255,))
        put(im,grow(q,2),(xy[0]-2,xy[1]-2),hx('1a0b12')+(255,)); put(im,q,xy,grad(q.size,[(0,hx('fff3a0')),(.48,hx('ffc93c')),(.52,hx('ff9a1f')),(1,hx('f25a1d'))]))
    return im
def b():  # neon
    im=new(); m1=mask('LINUX',F('monoton-400',50),2); m2=mask('RETRO GAMING CONSOLE',F('orbitron-700',30),4); x=cx(m1.width,26,m2.width); y1=(H-m1.height)//2+2
    y2=(H-m2.height)//2+2
    glow(im,m1,(x,y1),hx('ff2d95'),8,1.7); glow(im,m1,(x,y1),hx('ff2d95'),3,1.2); put(im,m1,(x,y1),hx('ffd9ec')+(255,))
    x2=x+m1.width+26; glow(im,m2,(x2,y2),hx('19d3ff'),8,1.5); glow(im,m2,(x2,y2),hx('19d3ff'),3,1.2); put(im,m2,(x2,y2),hx('e2fbff')+(255,)); return im
def c():  # cromo anni 80
    im=new(); m=mask('LINUX RETRO GAMING CONSOLE',F('audiowide-400',39),1); x=cx(m.width); y=(H-m.height)//2-2
    put(im,grow(m,3),(x-3,y-3),hx('1b1040')+(255,))
    put(im,grow(m,1),(x-1,y-1),hx('ff7ad9')+(255,))
    put(im,m,(x,y),grad(m.size,[(0,hx('3a7bff')),(.46,hx('dff4ff')),(.5,hx('5a1e78')),(.56,hx('c93a9a')),(1,hx('ffd36b'))]))
    d=ImageDraw.Draw(im)
    for i,(t,col) in enumerate(((3,'ff4fa3'),(2,'ff9d4f'),(1,'ffd36b'))): yy=y+m.height+9+i*5; d.rectangle((x+i*40,yy,x+m.width-i*40,yy+t-1),fill=hx(col)+(255,))
    return im
def e():  # terminale
    im=new(); f=F('vt323-400',52); m1=mask('$',f); m=mask('linux retro gaming console',f,1); x=cx(m1.width,20,m.width,30); y=(H-m.height)//2+2
    g=hx('53ff8a'); by=y+m.height-10
    put(im,m1,(x,y-2),hx('ffc93c')+(255,)); x2=x+m1.width+20; glow(im,m,(x2,y),g,6,.9); put(im,m,(x2,y),g+(255,))
    d=ImageDraw.Draw(im); d.rectangle((x2+m.width+12,y,x2+m.width+30,by),fill=g+(255,)); return im
def cart():  # etichetta da cartuccia
    im=new(); f1=F('bungee-400',36); f2=F('russo-one-400',31); m1=mask('LINUX',f1,1); m2=mask('RETRO GAMING CONSOLE',f2,3); p=pad(2); w1=m1.width+40; w2=m2.width+p.width+62; x=cx(w1,w2); y=14; h=54
    S=4; l=Image.new('RGBA',(W*S,H*S)); d=ImageDraw.Draw(l); R=lambda a,b,c_,e_,r,col:d.rounded_rectangle((a*S,b*S,c_*S,e_*S),r*S,fill=col)
    R(x-3,y+2,x+w1+w2+3,y+h+7,14,(0,0,0,110)); R(x-3,y-3,x+w1+w2+3,y+h+3,14,hx('f4efe2')+(255,)); R(x,y,x+w1+w2,y+h,11,hx('20243a')+(255,)); R(x,y,x+w1,y+h,11,hx('e0343f')+(255,)); d.rectangle(((x+w1-14)*S,y*S,(x+w1)*S,(y+h)*S),fill=hx('e0343f')+(255,))
    for i,cc in enumerate(('ffc93c','43c59e','3a86ff')): d.polygon([((x+w1+i*7+k+q)*S,(y+(h if q==-0 and z else 0))*S) for k,q,z in((10,0,0),(17,0,0),(3,0,1),(-4,0,1))],fill=hx(cc)+(255,))
    im.alpha_composite(l.resize((W,H),Image.LANCZOS)); cy=y+h//2
    put(im,m1,(x+16,cy-m1.height//2),hx('ffffff')+(255,)); put(im,m2,(x+w1+38,cy-m2.height//2),hx('f4efe2')+(255,)); put(im,p,(x+w1+w2-p.width-14,cy-p.height//2),hx('ffc93c')+(255,)); return im
def g():  # moderno
    im=new(); p=pad(3); m1=mask('LINUX',F('orbitron-900',30),9); m2=mask('RETRO GAMING CONSOLE',F('orbitron-500' if os.path.exists('orbitron-500.ttf') else 'orbitron-400',15),4); w=max(m1.width,m2.width); x=cx(p.width,22,w); y=16
    put(im,p,(x,y+(50-p.height)//2),grad(p.size,[(0,hx('ffd66b')),(1,hx('ff8a3c'))])); put(im,m1,(x+p.width+22,y),hx('ffffff')+(255,)); put(im,m2,(x+p.width+22,y+36),hx('ffc857')+(255,)); return im
L=[('1  Sala giochi',a),('2  Neon',b),('3  Anni 80',c),('4  Terminale',e),('5  Cartuccia',cart),('6  Moderno',g)]
if __name__=='__main__':
    bg=Image.open('home.png').convert('RGBA'); out=Image.new('RGB',(2*1024+30,3*(330)+40),(12,13,18)); lab=F('russo-one-400',24); d=ImageDraw.Draw(out)
    for i,(n,fn) in enumerate(L):
        s=bg.copy(); im=fn(); im.save(f'l{i+1}.png'); s.alpha_composite(im,(0,2)); s=s.crop((0,0,1024,280)); X,Y=i%2*1034+10,i//2*330+40; out.paste(s.convert('RGB'),(X,Y)); d.text((X+4,Y-32),n,font=lab,fill=(255,201,60))
    out.save('proposte_logo.png')
