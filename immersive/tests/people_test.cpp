#include "people.h"
#include <cstdio>
static int bad,n; static void ck(bool b,const char*t){++n;if(!b){++bad;std::printf("FAIL %s\n",t);}}
int main(){ using P=People; {P p; P::In i; i.count=2;i.player=0;i.now=0; ck(!p.tick(i).open,"closed"); i.held=true; auto o=p.tick(i); ck(o.open&&o.lit==P::RIGHT&&o.who[1]==0&&o.who[0]==1,"Lucia right and lit");
 i.next=true;o=p.tick(i);i.next=false;ck(o.lit==P::LEFT&&o.who[1]==0&&o.who[0]==1,"R1: other lit, boxes stay"); i.held=false;o=p.tick(i);ck(!o.open&&o.take==1,"let go: taken"); i.now=1;ck(p.tick(i).take==-1,"once");
 i.held=true;o=p.tick(i);ck(o.lit==P::LEFT&&o.who[0]==1&&o.who[1]==0,"opens on the other"); i.next=true;p.tick(i);i.next=false;i.held=false;ck(p.tick(i).take==0,"back");
 i.now=0;i.held=true;p.tick(i);i.cancel=true;o=p.tick(i);ck(!o.open&&o.take<0,"menu cancels");i.cancel=false;ck(!p.tick(i).open,"not again in the same hold");i.held=false;p.tick(i);i.held=true;ck(p.tick(i).open,"next hold");
 i.count=1;ck(!p.tick(i).open,"alone: none"); i.held=false;p.tick(i);i.held=true;ck(!p.tick(i).open,"alone");}
 {P p;P::In i;i.count=3;i.player=0;i.side=P::LEFT;i.held=true;auto o=p.tick(i);ck(o.lit==0&&o.who[0]==0&&o.who[1]==1,"Jason left");i.next=true;o=p.tick(i);ck(o.lit==1&&o.who[1]==1&&o.who[0]==2,"3: next shown");o=p.tick(i);ck(o.lit==0&&o.who[0]==2&&o.who[1]==0,"3: third");o=p.tick(i);ck(o.who[o.lit]==0,"round");i.next=false;i.count=2;o=p.tick(i);ck(!o.open&&o.take<0,"somebody left: closed");}
 std::printf("people: %d of %d failed\n",bad,n);return bad;}
