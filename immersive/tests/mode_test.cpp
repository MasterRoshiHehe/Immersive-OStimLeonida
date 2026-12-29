#include "mode.h"
#include <cstdio>
int bad; 
#define C(x) do{ if(!(x)){bad++; printf("FAIL %s\n",#x);} }while(0)
int main(){ Mode m; Mode::In i; i.now=1000; const int S=OML_HINT_SCENE,L=OML_HINT_CAMERA_LIST,D=OML_HINT_DIRECTOR;
 auto o=m.tick(i); C(!o.show[0]&&!m.on());
 i.hints=S; o=m.tick(i); C(o.show[0]&&o.show[1]&&!o.show[2]);
 i.hints=S|L; o=m.tick(i); C(!o.show[0]&&o.show[2]&&!o.director_on);
 i.hit[2]=true; o=m.tick(i); C(o.set_camera&&o.camera==OML_CAM_DIRECTOR);
 i.hints=S|L|D; o=m.tick(i); C(o.set_camera&&o.camera==OML_CAM_GAME&&o.director_on); i.hit[2]=false;
 i.hints=S; i.want=OML_OPEN_MAIN; o=m.tick(i); C(o.open==OML_OPEN_MAIN); i.want=OML_OPEN_ANIMATIONS; o=m.tick(i); C(o.open==OML_OPEN_ANIMATIONS); i.want=OML_OPEN_NONE;
 i.menu_up=true; i.hit[0]=true; o=m.tick(i); C(o.open==OML_OPEN_NONE&&!o.show[0]); i.menu_up=false; i.now+=100; o=m.tick(i); C(o.open==OML_OPEN_NONE); i.now+=300; o=m.tick(i); C(o.open==OML_OPEN_MAIN); i.hit[0]=false;
 i.hints=0; o=m.tick(i); C(m.on()&&o.show[0]&&o.show[1]);
 // holding Circle
 i.leave_held=true; o=m.tick(i); i.now+=300; o=m.tick(i); C(m.on()); i.leave_held=false; m.tick(i); C(m.on());
 i.leave_held=true; m.tick(i); i.now+=650; o=m.tick(i); C(!m.on()&&!o.end_scene&&!o.show[1]); i.now+=3000; m.tick(i); C(!m.on()); i.leave_held=false; m.tick(i);
 i.hints=S; m.tick(i); C(m.on()); i.menu_up=true; i.leave_held=true; m.tick(i); i.menu_up=false; for(int k=0;k<20;++k){i.now+=100; o=m.tick(i); C(!o.end_scene);} C(m.on());
 i.leave_held=false; m.tick(i); i.hints=S|L; i.leave_held=true; for(int k=0;k<20;++k){i.now+=100; o=m.tick(i); C(!o.end_scene);} i.hints=S; i.now+=900; o=m.tick(i); C(!o.end_scene&&m.on());
 i.leave_held=false; m.tick(i); i.leave_held=true; m.tick(i); i.now+=650; o=m.tick(i); C(o.end_scene&&!m.on()); o=m.tick(i); C(!o.end_scene&&!m.on()&&!o.show[0]); i.leave_held=false; i.hints=0; m.tick(i); C(!m.on());
 i.no_prompts=true; i.want=OML_OPEN_MAIN; o=m.tick(i); C(o.open==OML_OPEN_MAIN&&!o.show[0]);
 // L2: furniture
 { Mode n; Mode::In j; j.now=9000; const int B=OML_LOOK_HELD|OML_LOOK_BED,P=OML_LOOK_PAIR; j.hints=S; auto r=n.tick(j); C(r.show[0]&&!r.show[3]);
 j.look=OML_LOOK_HELD; r=n.tick(j); C(!r.show[0]&&!r.show[3]&&!r.show[4]&&r.show[1]); j.hit[0]=true; r=n.tick(j); C(!r.go&&r.open==OML_OPEN_NONE);
 j.look=B; j.hit[0]=false; r=n.tick(j); C(r.show[3]&&!r.show[4]); j.hit[4]=true; j.look=B|P; r=n.tick(j); C(r.go&&r.hands); r=n.tick(j); C(!r.go); j.now+=600; j.hit[4]=false; j.hit[3]=j.hit[0]=true; r=n.tick(j); C(r.go&&!r.hands&&r.open==OML_OPEN_NONE);
 j.now+=600; j.look=B|P|OML_LOOK_WALKING; r=n.tick(j); C(!r.go&&r.open==OML_OPEN_NONE&&!r.show[0]&&!r.show[3]&&!r.show[4]&&r.show[1]);
 j.look=OML_LOOK_WALKING; j.hit[0]=j.hit[3]=false; j.leave_held=true; n.tick(j); j.now+=650; r=n.tick(j); C(r.end_scene);
 Mode off; Mode::In k; k.now=9000; k.look=B; k.hit[3]=true; r=off.tick(k); C(!r.go&&!r.show[3]);
 k.hit[3]=false; k.want=OML_OPEN_MAIN; off.tick(k); k.want=OML_OPEN_NONE; k.now+=20; k.hit[3]=true; r=off.tick(k); C(r.go&&!r.hands&&r.show[3]); }
 printf("mode: %d failed\n",bad); return bad; }
