#include <windows.h>
#include <cstdio>
#include <vector>
#include <algorithm>
#include "facial_engine.h"
using namespace ostim; using namespace face_driver;
static int bad=0,all=0;
#define OK(c) do{++all; if(!(c)){++bad;printf("FAIL %d %s\n",__LINE__,#c);} }while(0)
struct Frame{ std::vector<CrFrameDofEntry> e; std::vector<float> v; uint64_t desc[8]{}, fr[4]{}, proxy[8]{}; 
 Frame(int skip=-1){ FacePose p; FacePose::DofVal s[41]; p.fillScalars(s); std::vector<std::pair<uint64_t,int>> k; auto add=[&](uint32_t t,uint32_t id,int f){CrFrameDofEntry x{}; x.trackType=t;x.idHash=id;x.format=f;x.dwordOffset=(decltype(x.dwordOffset))v.size(); v.push_back(0); if(f==3)v.push_back(0); e.push_back(x);};
  add(kTrackFacialTranslation,kDofJawVec2,3); for(int i=0;i<41;++i) if(i!=skip) add(kTrackFacialTranslation,s[i].id,4); for(int i=0;i<2;++i) add(kTrackGenericControl,kFaceEnableControls[i],4);
  std::sort(e.begin(),e.end(),[](auto&a,auto&b){return ((uint64_t)a.trackType<<32|a.idHash)<((uint64_t)b.trackType<<32|b.idHash);});
  desc[0]=(uint64_t)e.data(); *(uint32_t*)((char*)desc+0x30)=(uint32_t)e.size(); fr[0]=(uint64_t)v.data(); fr[1]=(uint64_t)desc; proxy[4]=(uint64_t)fr; }
 float& at(uint32_t id,int k=0){ for(auto&x:e) if(x.idHash==id) return v[x.dwordOffset+k]; static float z; return z; } };
int main(){
 FacePose ours; ours.jaw_y=-0.3f; ours.lip_funnel=0.2f; ours.lip_smile=0.4f; ours.brow_inner=0.3f; const uint32_t FUN=0xEC2033EFu, SMILE=0x922D157Au;
 { Frame f; writeDofsToFrame((uintptr_t)f.proxy,ours,1); OK(fabsf(f.at(kDofJawVec2,1)+0.3f)<1e-6); OK(f.at(FUN)==0.2f&&f.at(SMILE)==0.4f); }
 for(int skip:{-1,14}) { // the game moves the mouth: its values must come through, the look stays ours
  Frame f(skip); SpeechSlot s; uint64_t t=100000; s.startMs=t; float worst=0; int full=0;
  for(int i=0;i<120;++i,t+=16){ float j=-0.25f+0.2f*sinf(i*0.35f), u=0.3f+0.2f*sinf(i*0.5f); f.at(kDofJawVec2,0)=0.05f; f.at(kDofJawVec2,1)=j; f.at(FUN)=u; f.at(SMILE)=0; f.at(0x0F6B4EC1u)=0;
   writeDofsToFrame((uintptr_t)f.proxy,ours,1,false,0,0,&s,t); if(i>14){ worst=std::max(worst,fabsf(f.at(kDofJawVec2,1)-j)); OK(fabsf(f.at(FUN)-u)<1e-3); ++full;} OK(f.at(SMILE)==0.4f&&f.at(0x0F6B4EC1u)==0.3f);
   if(i%3==0){ float b=f.at(kDofJawVec2,1); writeDofsToFrame((uintptr_t)f.proxy,ours,1,false,0,0,&s,t); OK(f.at(kDofJawVec2,1)==b);} }
  OK(worst<1e-3); OK(s.game>90); s.endMs=t; float last=f.at(kDofJawVec2,1),jump=0; for(int i=0;i<30;++i,t+=16){ f.at(kDofJawVec2,1)=-0.1f; writeDofsToFrame((uintptr_t)f.proxy,ours,1,false,0,0,&s,t); jump=std::max(jump,fabsf(f.at(kDofJawVec2,1)-last)); last=f.at(kDofJawVec2,1);} OK(fabsf(last+0.3f)<1e-5); printf("jump %.3f\n",jump); }
 { // the game brings nothing: ours (guessed) all the way, also when the frame keeps our own values
  for(int keepOld:{0,1}) { Frame f; SpeechSlot s; uint64_t t=5000; s.startMs=t; for(int i=0;i<100;++i,t+=16){ FacePose p=ours; p.jaw_y=-0.3f+0.2f*sinf(i*0.4f); if(!keepOld) std::fill(f.v.begin(),f.v.end(),0.0f); writeDofsToFrame((uintptr_t)f.proxy,p,1,false,0,0,&s,t); OK(fabsf(f.at(kDofJawVec2,1)-p.jaw_y)<1e-5);} OK(s.game==0); } }
 { FacePose p; p.lip_smile=0.5f; for(int l=0;l<7;++l){ FacePose q=p; applySpeechLook(q,(uint8_t)l,1); OK(q.lip_smile>=0.5f&&q.lip_smile<=0.5f+1e-6f); OK(q.jaw_y==0); OK(q.eye_lid<=0&&q.eye_lid>=-0.6f);} SpeechSlot s; s.startMs=1000; OK(speechLook(s,1000)==0&&speechLook(s,1300)==1); s.endMs=2000; OK(speechLook(s,2000)==1&&speechLook(s,2701)==0); }
 beginSpeech(1,2); auto r=endSpeech(1); OK(r.all==0&&g_speech[1].endMs>=g_speech[1].startMs); endSpeech(-1); beginSpeech(99,1);
 printf("%d of %d\n",all-bad,all); return bad; }
