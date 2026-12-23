# From the PSP launcher (test/art.py): invented game art for the previews.
# invented game art, 480x272, flat scenes with a soft sky
from PIL import Image, ImageDraw, ImageFilter
import numpy as np, random, math, io
S=4; W,H=480*S,272*S
def h(c): return tuple(int(c[i:i+2],16) for i in (1,3,5))
def sky(*cs):
    a=np.zeros((H,W,3),float); n=len(cs)-1
    for y in range(H):
        t=y/(H-1)*n; i=min(int(t),n-1); f=t-i; a[y]=np.array(h(cs[i]))*(1-f)+np.array(h(cs[i+1]))*f
    return Image.fromarray(a.astype('uint8'))
def glow(im,x,y,r,c,k=1):
    m=Image.new('L',(W//4,H//4)); d=ImageDraw.Draw(m); d.ellipse([(x-r)*S//4,(y-r)*S//4,(x+r)*S//4,(y+r)*S//4],fill=int(255*k)); m=m.filter(ImageFilter.GaussianBlur(r*S/8)).resize((W,H)); im.paste(Image.new('RGB',(W,H),h(c)),(0,0),m)
def P(d,pts,c): d.polygon([(x*S,y*S) for x,y in pts],fill=h(c))
def E(d,x,y,r,c): d.ellipse([(x-r)*S,(y-r)*S,(x+r)*S,(y+r)*S],fill=h(c))
def R(d,x,y,w,q,c,r=0): d.rounded_rectangle([x*S,y*S,(x+w)*S,(y+q)*S],r*S,fill=h(c))
def ridge(d,base,amp,seed,c,step=4):
    r=random.Random(seed); a,b,e=[r.uniform(0,6.3) for _ in 'abc']
    P(d,[(0,272)]+[(x,base-amp*(.55*math.sin(x/70+a)+.3*math.sin(x/31+b)+.15*math.sin(x/13+e))) for x in range(0,481,step)]+[(480,272)],c)
def done(im):
    a=np.asarray(im.resize((480,272),Image.LANCZOS)).astype(int); g=np.random.default_rng(3).normal(0,2.2,(272,480,1)); return Image.fromarray((a+g).clip(0,255).astype('uint8'))
def fox():
    i=sky('#141833','#2A2F5C','#6B4B73'); glow(i,240,130,95,'#E9A56B',.55); d=ImageDraw.Draw(i)
    r=random.Random(2)
    for _ in range(60): E(d,r.randrange(480),r.randrange(120),r.choice([.6,.8,1.1]),'#C9CBE8')
    ridge(d,190,16,4,'#23264A'); ridge(d,222,10,9,'#171A36')
    P(d,[(236,40),(244,40),(244,86),(236,86)],'#0E1024'); P(d,[(214,86),(266,86),(258,98),(222,98)],'#0E1024'); R(d,220,98,40,58,'#F6C27E',5); R(d,230,106,20,42,'#FFE9BF',8); P(d,[(218,156),(262,156),(256,166),(224,166)],'#0E1024')
    P(d,[(276,238),(290,200),(300,176),(296,152),(310,164),(322,164),(334,150),(332,176),(344,206),(350,238)],'#D9743A'); P(d,[(306,184),(316,196),(328,184),(330,214),(304,214)],'#F6E3CB'); P(d,[(346,238),(372,206),(388,222),(368,240)],'#D9743A'); P(d,[(372,206),(388,222),(392,204)],'#F6E3CB')
    ridge(d,250,6,5,'#0E1024'); return i
def dust():
    i=sky('#F2B66D','#F4CF95','#E79A5B'); glow(i,330,96,60,'#FFF1CF',.9); d=ImageDraw.Draw(i); E(d,330,96,30,'#FFF6E0')
    P(d,[(0,170),(60,120),(120,120),(150,160),(210,160),(240,136),(300,136),(330,170),(480,176),(480,272),(0,272)],'#C97444'); ridge(d,190,12,3,'#A85532'); ridge(d,226,14,8,'#7A3B28')
    P(d,[(200,272),(262,196),(272,196),(330,272)],'#E5A86C'); 
    R(d,238,214,62,18,'#1C4E63',5); P(d,[(250,214),(260,200),(284,200),(292,214)],'#12394A'); P(d,[(254,213),(262,203),(270,203),(270,213)],'#BFE3E0'); E(d,252,233,7,'#161616'); E(d,287,233,7,'#161616')
    for k in range(9): E(d,232-k*13,232-k*1.6-(k%2)*5,6+k*1.7,'#E9BE8E')
    return i
def tram():
    i=sky('#07151C','#0F2D3A','#1C4A55'); d=ImageDraw.Draw(i); r=random.Random(7)
    x=0
    while x<480:
        w=r.randrange(26,54); t=r.randrange(60,150); R(d,x,t,w,220,'#0B1F29')
        for yy in range(t+10,200,14):
            for xx in range(x+6,x+w-8,11):
                if r.random()<.38: R(d,xx,yy,5,7,r.choice(['#F2D36B','#E9B44C','#8FC1C4']))
        x+=w+3
    glow(i,250,190,80,'#F2D36B',.35); d=ImageDraw.Draw(i)
    R(d,130,140,230,76,'#E8E2D0',12); R(d,130,184,230,20,'#C8443A'); 
    for k in range(6): R(d,142+k*36,152,28,26,'#FFE79A',3)
    P(d,[(230,140),(245,118),(260,140),(255,140),(245,125),(235,140)],'#7C8B8E'); R(d,0,116,480,1.4,'#53676C'); R(d,0,216,480,60,'#08161D'); R(d,0,222,480,2,'#53676C'); E(d,170,216,8,'#0A0A0A'); E(d,320,216,8,'#0A0A0A'); return i
def tide():
    i=sky('#D6EEF0','#9CD3D8','#5FB0BC'); d=ImageDraw.Draw(i); E(d,300,84,32,'#FFF7E2')
    for k,(b,c) in enumerate([(160,'#3E95A5'),(186,'#2A7D90'),(214,'#1A6277'),(244,'#0F4459')]): 
        pts=[(0,272)]
        for x in range(0,484,4):
            u=((x+k*37)%96)/96; pts.append((x,b-18*(u**2)*(1 if u<.8 else (1-u)*5)))
        P(d,pts+[(480,272)],c)
        if k==1: P(d,[(206,184),(290,184),(276,204),(220,204)],'#7A3B28'); P(d,[(246,110),(250,110),(250,184),(246,184)],'#4B2A1E'); P(d,[(252,112),(292,176),(252,176)],'#FFFDF5'); P(d,[(243,122),(214,176),(243,176)],'#F3D3A6')
    return i
def echo():
    i=sky('#E8D9B5','#B9CBA2','#7FA08A'); d=ImageDraw.Draw(i); glow(i,150,70,50,'#FFF6DC',.8); d=ImageDraw.Draw(i)
    P(d,[(0,210),(90,92),(150,170),(238,64),(340,180),(410,112),(480,190),(480,272),(0,272)],'#6E9180'); P(d,[(238,64),(212,96),(230,104),(242,92),(256,106),(266,96)],'#F4F1E4'); P(d,[(90,92),(72,116),(88,120),(104,112)],'#F4F1E4')
    ridge(d,196,18,12,'#4C705C'); ridge(d,226,14,5,'#33523F'); r=random.Random(4)
    for _ in range(26):
        x=r.randrange(480); y=r.randrange(222,262); s=r.uniform(9,18); P(d,[(x-s*.5,y),(x,y-s*1.9),(x+s*.5,y)],'#1F382B')
    return i
A={'Fox & Lantern':fox,'Dust Rally':dust,'Night Tram':tram,'Tide Breaker':tide,'Echo Valley':echo}
def png(n):
    np.random.seed(1); b=io.BytesIO(); done(A[n]()).save(b,'PNG'); return b.getvalue()
if __name__=='__main__':
    s=Image.new('RGB',(3*488,2*280))
    for k,n in enumerate(A): s.paste(Image.open(io.BytesIO(png(n))),(k%3*488,k//3*280))
    s.save('art.png')
