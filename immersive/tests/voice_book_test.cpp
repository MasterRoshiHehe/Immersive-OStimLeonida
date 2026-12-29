#include "voice_book.h"
#include <fstream>
#include <iostream>
#include <map>
#include <set>
using namespace voice_book; static int bad=0,all=0;
#define OK(c) do{++all; if(!(c)){++bad;printf("FAIL %d %s\n",__LINE__,#c);} }while(0)
int main(){
 std::ifstream f("/tmp/OStimGTA.voices.txt"); Book b=parse(f);
 for(auto&p:b.problems) puts(p.c_str());
 OK(b.problems.empty()); OK(b.voices.size()==1); Voice&v=b.voices[0]; OK(v.person==0xD058819F&&v.voice==0x2FE5AF54);
 printf("%zu lines\n",v.lines.size()); OK(b.gapMin==10&&b.gapMax==20&&b.chance[CLIMAX]==90);
 // Jason rule
 Company man{1,false,true,false}, jas{1,true,true,false}, wom{1,false,false,true}, solo{}, three{2,true,true,true};
 int jl=0; for(auto&l:v.lines) if(namesJason(l.text)){++jl; OK(l.with&JASON); OK(fits(l.with,jas)); OK(!fits(l.with,man)&&!fits(l.with,wom)&&!fits(l.with,solo)&&!fits(l.with,three));}
 printf("%d Jason lines\n",jl); Line x; std::string w; OK(parseLine("slow | anyone | none | 1:1 | Hey Jay!",x,w)&&(x.with&JASON)); OK(!namesJason("Blue jays, jayden"));
 OK(!parseLine("sloww | anyone | none | 1:1 | a",x,w)); OK(!parseLine("slow | anyone | grin | 1:1 | a",x,w)); OK(!parseLine("slow | anyone | none | zz | a",x,w)); OK(!parseLine("slow | anyone",x,w));
 // lines for every moment and company
 for(int m=0;m<MOMENTS;++m) for(auto*c:{&solo,&man,&wom,&jas}){int n=0;for(auto&l:v.lines) if((l.moments&(1u<<m))&&fits(l.with,*c))++n; printf("%s:%d ",kMoments[m],n); OK(n>0);} puts("");
 // no repeats until all said
 {Voice q=v; int n=0; for(auto&l:q.lines) if((l.moments&(1u<<SLOW))&&fits(l.with,man))++n; std::set<int> s; uint32_t r=7; for(int i=0;i<n;++i){r=r*1103515245+12345;int k=pick(q,SLOW,man,r>>8);OK(k>=0);++q.lines[k].said;s.insert(k);} OK((int)s.size()==n);
  for(auto&l:q.lines) l.failed=2; OK(pick(q,SLOW,man,1)==-1);}
 // timing: a simulated 10 minute scene, many times
 std::map<int,int> cnt; float minGap=1e9; uint32_t r=99; auto rn=[&]{r^=r<<13;r^=r>>17;r^=r<<5;return r;};
 for(int run=0;run<200;++run){ Timing t; float talkEnd=-1,last=-100; int a=1; for(float s=0;s<600;s+=0.016f){ Now n; n.sec=s; n.scene=(void*)(intptr_t)(1+(int)(s/90)); n.speeds=4; n.speed=((int)(s/30))%4; float p=fmodf(s,200); n.excitement=p/2>100?100:p/2; n.climaxing=p>190; n.mouthBusy=s>300&&s<340;
   if(talkEnd>=0){ if(s>=talkEnd){t.ended(b,s,rn());talkEnd=-1;last=s;} continue;}
   int m=t.tick(b,n,rn(),rn()); if(m>=0){ OK(m<MOMENTS); OK(!n.mouthBusy); if(m!=CLIMAX){ if(last>0) minGap=std::min(minGap,s-last);} if(m==CLIMAX) OK(n.climaxing); ++cnt[m]; talkEnd=s+1.5f; } } }
 for(auto&c:cnt) printf("%s %.1f  ",kMoments[c.first],c.second/200.0); printf("\nshortest quiet %.1f\n",minGap); OK(minGap>=3.0f);
 OK(cnt.size()==MOMENTS);
 // quiet between ordinary lines
 {Timing t; std::vector<float> at; Now n; n.speeds=1; float te=-1; for(float s=0;s<5000;s+=0.016f){n.sec=s; if(te>=0){if(s>=te){t.ended(b,s,rn());te=-1;}continue;} int m=t.tick(b,n,rn(),rn()); if(m>=0){if(m!=START&&at.size())OK(s-at.back()>=9.99f); at.push_back(s+1);te=s+1;}} printf("%zu lines in 5000 s\n",at.size()); OK(at.size()>100);}
 Mouth mo=guessMouth("Fuck me, that was... ugh..."); printf("mouth %zu frames\n",mo.amp.size()); OK(mo.amp.size()>40&&mo.amp.size()<200&&mo.amp.size()==mo.round.size()); OK(guessMouth("").amp.size()==10); OK(guessMouth(std::string(5000,'a')+std::string(2000,'e')).amp.size()<520);
 printf("%d of %d\n",all-bad,all); return bad; }
