# white signs for the game's wheel in OStim mode (128 px): poses as plain signs, arrows, people
from PIL import Image, ImageDraw
import math
O='/tmp/lewd/scripts/immersive_ostim/'; S=1024; names=[]
def T(v): return v*S/100
class D:
    def __init__(s): s.i=Image.new('L',(S,S),0); s.d=ImageDraw.Draw(s.i)
    def c(s,x,y,r,f=255): s.d.ellipse([T(x-r),T(y-r),T(x+r),T(y+r)],fill=f)
    def l(s,p,w,f=255):
        s.d.line([(T(x),T(y)) for x,y in p],fill=f,width=int(T(w)),joint='curve')
        for x,y in p: s.c(x,y,w/2,f)
    def p(s,p,f=255): s.d.polygon([(T(x),T(y)) for x,y in p],fill=f)
    def a(s,x,y,r,a0,a1,w): s.d.arc([T(x-r-w/2),T(y-r-w/2),T(x+r+w/2),T(y+r+w/2)],a0,a1,fill=255,width=int(T(w)))
    def save(s,n):
        i=s.i.resize((128,128),Image.LANCZOS); o=Image.new('RGBA',i.size,(255,)*4); o.putalpha(i); o.save(O+n+'.png',optimize=True); names.append(n)
def man(d,x,k=1.0,y=0):  # head and shoulders
    d.c(x,30*k+y,13*k); d.d.rounded_rectangle([T(x-21*k),T(48*k+y),T(x+21*k),T(98*k+y)],T(19*k),fill=255); d.d.rectangle([T(x-22*k),T(84*k+y),T(x+22*k),T(100*k+y)],fill=0)
d=D(); d.l([(32,34),(66,34)],10); d.a(66,54,20,-90,90,10); d.l([(66,74),(34,74)],10); d.p([(8,34),(36,14),(36,54)]); d.save('w_back')
d=D(); d.a(50,52,31,-40,230,10); d.p([(60,14),(60,50),(92,36)]); d.save('w_turn')
d=D(); d.l([(18,34),(66,34)],10); d.p([(92,34),(66,14),(66,54)]); d.l([(82,70),(34,70)],10); d.p([(8,70),(34,50),(34,90)]); d.save('w_swap')
d=D(); d.c(50,14,10); d.l([(50,33),(50,58)],17); d.l([(37,32),(33,60)],7); d.l([(63,32),(67,60)],7); d.l([(45,58),(44,93)],8.5); d.l([(55,58),(56,93)],8.5); d.save('w_stand')
d=D(); d.c(36,16,10); d.l([(35,36),(37,62)],15); d.l([(38,40),(60,52)],7); d.l([(38,64),(66,64),(67,92)],10); d.l([(16,30),(18,75),(52,79)],4); d.l([(20,78),(20,95)],4); d.l([(50,80),(50,95)],4); d.save('w_sit')
d=D(); d.c(52,13,10); d.l([(50,33),(48,58)],16); d.l([(54,36),(66,56)],7); d.l([(48,60),(54,88),(20,90)],10); d.l([(12,97),(88,97)],3); d.save('w_kneel')
d=D(); d.c(16,58,10); d.l([(36,63),(58,63)],15); d.l([(58,64),(92,66)],10); d.l([(38,58),(60,53)],6); d.l([(6,80),(94,80)],5); d.l([(10,80),(10,92)],5); d.l([(90,80),(90,92)],5); d.save('w_lie')
d=D(); d.c(24,30,10); d.l([(39,40),(60,50)],15); d.l([(38,44),(32,70)],7); d.l([(62,52),(60,74),(64,94)],10); d.l([(12,73),(42,73)],5); d.l([(18,73),(18,95)],4); d.save('w_lean')
d=D(); d.p([(6,50),(26,34),(40,28),(50,34),(60,28),(74,34),(94,50),(76,68),(58,76),(42,76),(24,68)]); d.l([(12,50),(38,48),(50,52),(62,48),(88,50)],4,0); d.save('w_kiss')
def heart(d,x,y,r): d.c(x-r*.5,y-r*.3,r*.55); d.c(x+r*.5,y-r*.3,r*.55); d.p([(x-r*1.0,y-r*.08),(x+r*1.0,y-r*.08),(x,y+r)]); d.p([(x-r*.6,y-r*.3),(x+r*.6,y-r*.3),(x,y+r*.5)])
d=D(); heart(d,50,50,40); d.save('w_heart')
d=D(); man(d,29,.78,20); man(d,71,.78,20); heart(d,50,17,13); d.save('w_hug')
d=D(); [d.l([(x,y),(x,52)],8.6) for x,y in ((33,24),(43.5,15),(54,17),(64.5,26))]; d.d.rounded_rectangle([T(28.7),T(44),T(68.8),T(88)],T(12),fill=255); d.l([(64,72),(82,50)],9); d.save('w_hand')
d=D(); [ (d.c(16,y,6), d.l([(34,y),(88,y)],9)) for y in (24,50,76)]; d.save('w_list')
d=D(); d.a(50,22,9,150,400,5); d.l([(50,31),(50,40)],5); d.l([(50,40),(10,70),(90,70),(50,40)],6); d.save('w_clothes')
d=D(); man(d,50,1.0,2); d.save('w_one')
d=D(); man(d,29,.86,8); man(d,71,.86,8); d.save('w_two')
d=D(); man(d,20,.66,14); man(d,80,.66,14); d.d.rounded_rectangle([T(26),T(40),T(74),T(100)],T(18),fill=0); man(d,50,.86,8); d.save('w_three')
sh=Image.new('RGB',(9*132,2*132),(60,60,60))
for k,n in enumerate(names):
    q=Image.open(O+n+'.png'); sh.paste(q,(k%9*132,k//9*132),q)
sh.save('/tmp/io/wsheet.png'); print(len(names))
