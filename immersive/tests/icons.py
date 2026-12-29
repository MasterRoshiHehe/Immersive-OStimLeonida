# white icons for the clothes, the two signs in the bars, the pad's buttons and the slanted ends of the names
from PIL import Image, ImageDraw
import math
O='/tmp/lewd/scripts/lewd_mode/'; S=1024; W=(255,255,255,255); N=(255,255,255,0)
def new(): 
    i=Image.new('L',(S,S),0); return i,ImageDraw.Draw(i)
def save(i,n,size=128):
    i=i.resize((size,size),Image.LANCZOS); o=Image.new('RGBA',i.size,W); o.putalpha(i); o.save(O+n+'.png',optimize=True)
def P(d,pts,f=255): d.polygon([(x*S/100,y*S/100) for x,y in pts],fill=f)
def E(d,x0,y0,x1,y1,f=255): d.ellipse([v*S/100 for v in (x0,y0,x1,y1)],fill=f)
def R(d,x0,y0,x1,y1,r=0,f=255): d.rounded_rectangle([v*S/100 for v in (x0,y0,x1,y1)],r*S/100,fill=f)
def L(d,pts,w,f=0): d.line([(x*S/100,y*S/100) for x,y in pts],fill=f,width=int(w*S/100),joint='curve')
i,d=new(); d.pieslice([v*S/100 for v in (20,22,80,88)],180,360,fill=255); P(d,[(20,53),(80,53),(80,60),(20,60)]); R(d,50,55,97,64,4); L(d,[(14,54),(80,54)],2.5); save(i,'cloth0')          # cap
i,d=new(); P(d,[(34,14),(66,14),(80,22),(94,74),(80,79),(74,56),(74,88),(26,88),(26,56),(20,79),(6,74),(20,22)]); L(d,[(50,30),(50,90)],2.6); P(d,[(38,12),(62,12),(50,32)],0); L(d,[(36,14),(43,38),(50,31),(57,38),(64,14)],2.6); save(i,'cloth1')  # jacket
i,d=new(); R(d,32,40,70,80,8); [R(d,x,y,x+8.4,56,4.2) for x,y in ((32,18),(41.8,12),(51.6,14),(61.4,22))]; P(d,[(66,58),(80,42),(87,48),(70,74)]); E(d,78,39,89,50); R(d,34,84,68,93,2); save(i,'cloth2') # glove
i,d=new(); R(d,4,38,96,62,4); R(d,34,30,66,70,5); R(d,41,37,59,63,2,0); R(d,50,46,70,54,3); [E(d,x,48,x+4,52,0) for x in (76,84)]; save(i,'cloth3') # belt
i,d=new(); P(d,[(34,16),(66,16),(94,32),(84,50),(73,44),(73,86),(27,86),(27,44),(16,50),(6,32)]); E(d,37,6,63,27,0); save(i,'cloth4') # shirt
i,d=new(); P(d,[(26,10),(74,10),(82,92),(58,92),(50,40),(42,92),(18,92)]); L(d,[(25,21),(75,21)],2.6); save(i,'cloth5') # trousers
i,d=new(); P(d,[(14,30),(38,30),(56,48),(80,54),(92,62),(92,70),(8,70),(8,48)]); R(d,7,73,93,81,4); [L(d,[(41+k*8,45+k*5.4),(49+k*8,36+k*6)],2.6) for k in range(3)]; save(i,'cloth6') # shoe
i,d=new(); P(d,[(34,10),(66,10),(66,56),(62,66),(40,88),(24,90),(14,80),(16,70),(34,54)]); L(d,[(30,22),(70,22)],2.6); save(i,'cloth7') # sock
i,d=new(); L(d,[(24,14),(26,44)],5,255); L(d,[(76,14),(74,44)],5,255); P(d,[(24,38),(48,56),(48,70),(8,70),(6,54)]); P(d,[(76,38),(52,56),(52,70),(92,70),(94,54)]); E(d,8,40,49,76); E(d,51,40,92,76); R(d,6,68,94,77,2); save(i,'cloth8') # top
i,d=new(); P(d,[(8,30),(92,30),(90,48),(62,62),(57,76),(43,76),(38,62),(10,48)]); L(d,[(6,38),(94,38)],2.4); save(i,'cloth9') # briefs
def ring(d,x,y,r,w): d.ellipse([(v)*S/100 for v in (x-r,y-r,x+r,y+r)],outline=255,width=int(w*S/100))
i,d=new(); ring(d,50,34,27,11); L(d,[(50,58),(50,96)],11,255); L(d,[(32,78),(68,78)],11,255); save(i,'woman',64)
i,d=new(); ring(d,38,62,28,11); L(d,[(57,43),(88,12)],11,255); L(d,[(60,11),(89,11),(89,40)],11,255); save(i,'man',64)
def pad(n,f):
    i,d=new(); E(d,3,3,97,97); f(d); save(i,n,96)
pad('cross',lambda d:(L(d,[(31,31),(69,69)],9),L(d,[(69,31),(31,69)],9)))
pad('circle',lambda d:d.ellipse([v*S/100 for v in (27,27,73,73)],outline=0,width=int(.09*S)))
pad('square',lambda d:d.rectangle([v*S/100 for v in (30,30,70,70)],outline=0,width=int(.09*S)))
for n,p in (('slant_l',[(100,0),(100,100),(0,100)]),('slant_r',[(0,0),(100,0),(0,100)])):
    i,d=new(); P(d,p); i=i.resize((28,136),Image.LANCZOS); o=Image.new('RGBA',i.size,W); o.putalpha(i); o.save(O+n+'.png')
sheet=Image.new('RGB',(10*130,2*130),(70,70,70))
for k,n in enumerate(['cloth%d'%k for k in range(10)]+['woman','man','cross','circle','square','slant_l','slant_r']):
    q=Image.open(O+n+'.png'); sheet.paste(q,(k%10*130,k//10*130),q)
sheet.save('/tmp/out/icons.png')
