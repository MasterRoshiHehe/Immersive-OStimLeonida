// Real clips, real sampler, real blend: how smooth, and do knees and elbows stay on their hinge. Old = OStim's own fade.
#include "pose_blend.h"
#include <cstdio>
#include <random>
#include <filesystem>
using namespace ostim;
#include "rest.inc"
struct J { float p[25][3]; };
static void rot(const float q[4], const float v[3], float o[3]) { float a[4]={v[0],v[1],v[2],0},c[4]={-q[0],-q[1],-q[2],q[3]},t[4],r[4]; blend::mul(q,a,t); blend::mul(t,c,r); o[0]=r[0];o[1]=r[1];o[2]=r[2]; }
static J fk(const SampledPose& s) { J j; for(int k=0;k<3;++k) j.p[0][k]=s.rootPos[k]; for(int i=1;i<22;++i){ int p=kSkyParent[i]; const float* q=s.hasSlot[p]?s.qDelta[p]:s.rootRotDelta; float r[3]; rot(q,kSkyRestOff[i],r); for(int k=0;k<3;++k) j.p[i][k]=j.p[p][k]+r[k]; } return j; }
// how far the joint is bent, below 0 = the wrong way; hinge = the upper bone's own axis (x), sign: knee bends back, elbow forward
static float bend(const SampledPose& s, int up, int lo, float sg) { float l[4]; blend::invMul(s.qDelta[up],s.qDelta[lo],l); return sg*2*std::atan2(l[0],l[3]<0?-l[3]:l[3])*(l[3]<0?-1:1)*57.3f; }
struct Clip { std::shared_ptr<OAnimClip> c; };
struct Player { // one actor as in setActorAnim / sampleActorPoseInto
  const OAnimClip* clip=nullptr,*prev=nullptr; float t0=0,prevT=0,start=0,dur=0; const blend::Source* from=nullptr; bool old=false;
  float at(float now) const { return now-t0; }
  void pose(float now, SampledPose& p) const { clip->sample(at(now),p); float e=now-start; if(e>=dur) return; e=std::max(e,0.f); 
    if(old){ if(!prev) return; SampledPose q; prev->sample(prevT,q); float a=e/dur; for(int k=0;k<3;++k) p.rootPos[k]=q.rootPos[k]+a*(p.rootPos[k]-q.rootPos[k]); qmath::slerp(q.rootRotDelta,p.rootRotDelta,a,p.rootRotDelta); for(int s=0;s<56;++s) if(p.hasSlot[s]&&q.hasSlot[s]) qmath::slerp(q.qDelta[s],p.qDelta[s],a,p.qDelta[s]); }
    else if(from) blend::mix(*from,e,blend::Frame{},1.0f,blend::ease(e/dur),p); }
  void play(const OAnimClip* c, float now) { if(!clip){clip=c;t0=now;return;} 
    if(old){ prev=clip; prevT=at(now); clip=c; t0=now; start=now; dur=0.25f; return; }
    SampledPose a,b,to; pose(now,a); pose(now-1/60.f,b); c->sample(0,to); J x=fk(a),y=fk(to); auto* s=blend::freshSource(); blend::keep(a,b,1/60.f,to,*s); s->frame=blend::Frame{}; s->worldScale=1; for(int k=0;k<3;++k) s->pelv[k]=a.rootPos[k]; s->spine0=false;
    float d=0; for(int i=0;i<22;++i){float v=0;for(int k=0;k<3;++k)v+=std::pow(x.p[i][k]-y.p[i][k],2);d=std::max(d,std::sqrt(v));} from=s; clip=c;t0=now;start=now;dur=blend::seconds(d); }
};
int main(int, char** av){
 std::vector<std::shared_ptr<OAnimClip>> cl; std::vector<float> hgt; int cnt[3]={};
 for(auto&f:std::filesystem::directory_iterator(av[1])){ auto c=OAnimClip::loadFromFile(f.path().string()); if(!c||!c->valid()) continue; SampledPose p; c->sample(0,p); cl.push_back(c); hgt.push_back(p.rootPos[2]); cnt[p.rootPos[2]>0.75f?0:p.rootPos[2]>0.35f?1:2]++; }
 printf("%zu clips: %d upright, %d sitting or kneeling, %d low\n",cl.size(),cnt[0],cnt[1],cnt[2]);
 int bad=0; for(int mode=0;mode<2;++mode){ std::mt19937 g(7); const float dt=1/60.f; int runBad=0; float worstStep=0, worstAcc=0, sumStep=0, inClip=0; float wrong=0; int wrongN=0,n=0; double accAvg=0; int fin=0; std::vector<float> steps;
  for(int run=0;run<4000;++run){ Player P; P.old=mode==0; auto pick=[&]{return cl[g()%cl.size()].get();}; auto*A=pick(),*B=pick(),*C=pick(); if(A==B||B==C)continue; float t=0; P.play(A,0); float sw=1+(g()%100)/100.f, sw2=(run&1)?sw+(run%8==1?0.0f:0.1f+(g()%60)/100.f):1e9f; J last; bool have=false; J l2; float runStep=0, base=0; float endFlex[4]={1e9f,1e9f,1e9f,1e9f};
   auto flex=[&](const SampledPose&p,float o[4]){o[0]=bend(p,14,15,-1);o[1]=bend(p,18,19,-1);o[2]=bend(p,7,8,1);o[3]=bend(p,11,12,1);};
   float runWrong=0; bool d1=false,d2=false; for(;t<sw+2.6f;t+=dt){ if(!d1&&t>=sw){P.play(B,t);d1=true;} if(!d2&&t>=sw2){P.play(C,t);d2=true;} SampledPose p; P.pose(t,p); J j=fk(p); for(auto&r:j.p)(void)r; float f[4]; flex(p,f);
     for(int i=0;i<22;++i)for(int k=0;k<3;++k) if(!std::isfinite(j.p[i][k])){bad++;}
     // the clips alone, for comparison
     for(auto*c:{A,B,C}){ }
     SampledPose q; P.clip->sample(P.at(t),q); float e[4]; flex(q,e); for(int i=0;i<4;++i) endFlex[i]=std::min(endFlex[i],e[i]); 
     if(t>=sw-dt&&d1) for(int i=0;i<4;++i){ float w=endFlex[i]-f[i]; if(w>wrong)wrong=w; if(w>runWrong)runWrong=w; }
     if(t>=sw-dt&&d1){ bool any=false; for(int i=0;i<4;++i) if(endFlex[i]-f[i]>12) any=true; wrongN+=any; n++; }
     if(have){ float m=0; for(int i=0;i<22;++i){float v=0;for(int k=0;k<3;++k)v+=std::pow(j.p[i][k]-last.p[i][k],2);m=std::max(m,std::sqrt(v));} if(d1) runStep=std::max(runStep,m); else base=std::max(base,m);
       if(d1&&t<sw+2.5f){ float ac=0; for(int i=0;i<22;++i){float v=0;for(int k=0;k<3;++k)v+=std::pow(j.p[i][k]-2*last.p[i][k]+l2.p[i][k],2);ac=std::max(ac,std::sqrt(v));} worstAcc=std::max(worstAcc,ac); accAvg+=ac; fin++; } }
     l2=have?last:j; last=j; have=true; }
   runBad+=runWrong>12; steps.push_back(runStep); sumStep+=runStep; inClip=std::max(inClip,base); worstStep=std::max(worstStep,runStep); }
  std::sort(steps.begin(),steps.end()); size_t N=steps.size();
  printf("switches with a knee or elbow over 12 deg past both poses: %d of %zu\n",runBad,N);
  printf("%s: biggest joint step per frame, median %.1f cm, 95%% %.1f cm, worst %.1f cm (inside clips alone at most %.1f cm); jerk worst %.1f cm, mean %.2f cm; knees/elbows past both poses: worst %.0f deg, over 12 deg in %.1f%% of frames\n", mode?"new":"old",steps[N/2]*100,steps[N*95/100]*100,worstStep*100,inClip*100,worstAcc*100,100*accAvg/fin,wrong,100.0*wrongN/n);
 }  { std::mt19937 g(3); float w=0,wq=0; for(int i=0;i<300;++i){ auto R=[&]{return (int(g()%2000)-1000)/1000.f;}; SampledPose a,b,to; cl[g()%cl.size()]->sample(0.5f,a); b=a; cl[g()%cl.size()]->sample(0,to); blend::Source s{}; blend::Frame o,n; for(auto*f:{&o,&n}){f->yaw=3*R();f->stageYaw=3*R();for(int k=0;k<3;++k){f->off[k]=R();f->stage[k]=R();}f->piv[0]=R();f->piv[1]=R();}
    for(int k=0;k<3;++k)s.pelv[k]=a.rootPos[k]; s.frame=o; J x=fk(a); SampledPose p=to; blend::keep(a,b,1/60.f,to,s); blend::mix(s,0,n,1,0,p); J y=fk(p); // root orientation is about the pelvis: compare in the scene
    auto put=[&](const blend::Frame&f,const J&j,int i,float*q){ float pe[3]; f.toScene(j.p[0],pe); float d[3]={j.p[i][0]-j.p[0][0],j.p[i][1]-j.p[0][1],j.p[i][2]-j.p[0][2]}; blend::Frame::turn(f.yaw+f.stageYaw,d[0],d[1]); for(int k=0;k<3;++k)q[k]=pe[k]+d[k]; };
    for(int i=0;i<22;++i){float u[3],v[3];put(o,x,i,u);put(n,y,i,v);for(int k=0;k<3;++k)w=std::max(w,std::fabs(u[k]-v[k]));} } printf("moved elsewhere at the switch: off by at most %.3f cm\n",w*100); if(w>0.002f)bad++; }
 printf("not a number: %d\n",bad); return bad; }
