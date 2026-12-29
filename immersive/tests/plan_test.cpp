// Real two-person scenes, real sampler: the planned move against the bare blend. How deep do limbs go into bodies on the way, how far do resting feet and hands slide, how smooth is it, do knees and elbows keep to their hinge.
#include "move_plan.h"
#include <cstdio>
#include <random>
#include <filesystem>
#include <map>
#include <chrono>
using namespace ostim;
#include "rest.inc"
using C=std::shared_ptr<OAnimClip>;
static plan::Body body(const SampledPose& s){ plan::Body b; for(int k=0;k<3;++k)b.p[0][k]=s.rootPos[k]; for(int i=0;i<22;++i) memcpy(b.q[i],s.hasSlot[i]?s.qDelta[i]:s.rootRotDelta,16);
 for(int i=1;i<22;++i){int p=kSkyParent[i];float r[3]; walk::rot(b.q[p],kSkyRestOff[i],r);  for(int k=0;k<3;++k)b.p[i][k]=b.p[p][k]+r[k];} return b; }
static float bendOf(const SampledPose& s,int up,int lo,float sg){float l[4];blend::invMul(s.qDelta[up],s.qDelta[lo],l);return sg*2*std::atan2(l[0],l[3]<0?-l[3]:l[3])*(l[3]<0?-1:1)*57.3f;}
struct Pl{ const OAnimClip*a,*b; float t0; blend::Source src; plan::Plan* p; float D;
 void pose(float t,SampledPose&o,bool pl,bool corr=true)const{ b->sample(t,o); float x=t/D; if(x>=1)return; 
   if(!pl)blend::mix(src,t,blend::Frame{},1,blend::ease(x),o); else{ blend::mixEach(src,t,blend::Frame{},1,[x](int s){return plan::slotAlpha(s,x);},o); if(corr)plan::apply(*p,x,o);} } };
static int mv,nm,dn[2]; static float drift[2],ds[2]; static double cat[2][2][2][3]; static plan::Person per[2]; static plan::Scratch z;
int main(int c,char**v){ std::map<std::string,C[2]> m; for(auto&f:std::filesystem::directory_iterator(v[1])){auto n=f.path().filename().string(); int a=n[n.size()-7]-'0'; auto q=OAnimClip::loadFromFile(f.path().string()); if(q&&q->valid())m[n.substr(0,n.size()-8)][a]=q;}
 std::vector<std::array<C,2>> s; for(auto&e:m)if(e.second[0]&&e.second[1])s.push_back({e.second[0],e.second[1]}); printf("%zu scenes\n",s.size());
 int runs=c>2?atoi(v[2]):600, only=c>3?atoi(v[3]):-1; std::mt19937 g(11); int bad=0; double ms=0,msMax=0; struct S{double pen=0,trunk=0,slide=0,hslide=0,acc=0,wr=0;int n=0,held=0,hh=0,wrong=0;float worstPen=0,worstAcc=0,worstStep=0,worstWrong=0,worstWrist=0,edge=0;std::vector<float>acs,pens;} S2[2]; int better=0,worse=0;
 std::vector<std::pair<float,int>> bads;
 for(int r=0;r<runs;++r){ auto&A=s[g()%s.size()],&B=s[g()%s.size()]; float ph=(g()%1000)/1000.f; if(&A==&B)continue; if(only>=0&&r!=only)continue;
  Pl p[2]; float D=0; for(int i=0;i<2;++i){ p[i].a=A[i].get();p[i].b=B[i].get(); float t=ph*A[i]->duration()+.05f; SampledPose n,b,to; A[i]->sample(t,n);A[i]->sample(t-1/60.f,b);B[i]->sample(0,to); auto x=body(n),y=body(to); float d=0; for(int j=0;j<22;++j){float w[3];for(int k=0;k<3;++k)w[k]=x.p[j][k]-y.p[j][k]; d=std::max(d,walk::len3(w));}
    auto&q=p[i].src; q=blend::Source{}; for(int k=0;k<3;++k)q.pelv[k]=n.rootPos[k]; q.worldScale=1; blend::keep(n,b,1/60.f,to,q); D=std::max(D,blend::seconds(d)); }
  float pens[2]={};
  for(int mode=0;mode<2;++mode){ float DD=mode?std::clamp(D*1.4f,.6f,plan::kLongest):D; for(auto&q:p)q.D=DD; auto&R=S2[mode];
   if(mode){ auto T=std::chrono::steady_clock::now(); plan::Person*all[2]={&per[0],&per[1]}; for(int i=0;i<2;++i){p[i].p=plan::fresh();p[i].p->dur=DD;per[i].plan=p[i].p; for(int k=0;k<plan::kKnots;++k){SampledPose o; float t=DD*k/(plan::kKnots-1); if(k==plan::kKnots-1)p[i].b->sample(t,o);else p[i].pose(t,o,true,false); per[i].mix[k]=body(o); SampledPose u;p[i].b->sample(t,u);per[i].to[k]=body(u);} } plan::build(all,2,z); for(auto&q:p)for(bool b:q.p->moves)(b?mv:nm)++; if(only>=0)for(int i=0;i<2;++i)for(int l=0;l<4;++l){auto h=plan::holdOf(all,2,i,l,per[i].mix[0],0,false);printf("p%d l%d %.2f..%.2f hold %d/%d/%d\n",i,l,p[i].p->from[l],p[i].p->to[l],h.who,h.joint,h.scene);} double e=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-T).count(); ms+=e; msMax=std::max(msMax,e); }
   plan::Body f0[2],f1[2]; for(int i=0;i<2;++i){SampledPose o;p[i].pose(0,o,mode);f0[i]=body(o);p[i].b->sample(DD,o);f1[i]=body(o);}
   float d0[2][2][4][14],d1[2][2][4][14]; auto dep=[&](const plan::Body*f,int i,int o,int l,int q){ float tip[3]; auto&L=plan::kLimb[l]; plan::at(f[i],L.end,l<2?plan::kPalm:plan::kSole,tip); return plan::depth(f[i].p[L.mid],f[i].p[L.end],tip,f[o],plan::kSeg[q],l<2);};
   for(int i=0;i<2;++i)for(int o=0;o<2;++o)for(int l=0;l<4;++l)for(int q=0;q<14;++q){d0[i][o][l][q]=dep(f0,i,o,l,q);d1[i][o][l][q]=dep(f1,i,o,l,q);}
   plan::Person now[2]; plan::Person*al[2]={&now[0],&now[1]}; for(int i=0;i<2;++i){now[i].mix[0]=f0[i];} plan::Hold h[2][4]; for(int i=0;i<2;++i)for(int l=0;l<4;++l)h[i][l]=plan::holdOf(al,2,i,l,f0[i],0,false);
   float endb[2][4]; for(auto&e:endb)for(float&w:e)w=1e9; auto fx=[&](const SampledPose&o,float*e){e[0]=bendOf(o,7,8,1);e[1]=bendOf(o,11,12,1);e[2]=bendOf(o,14,15,-1);e[3]=bendOf(o,18,19,-1);}; for(int i=0;i<2;++i){SampledPose o;p[i].pose(0,o,mode);fx(o,endb[i]);}
   plan::Body l1[2],l2[2]; int have=0; double pen=0; int nf=0; float runWrong=0,runAcc=0,runWrist=0; const float dt=1/60.f;
   for(float t=-2*dt;t<DD+.2f;t+=dt){ plan::Body f[2]; for(int i=0;i<2;++i){SampledPose o; if(t<0){float tt=ph*p[i].a->duration()+.05f; p[i].a->sample(tt+t,o);} else p[i].pose(t,o,mode); f[i]=body(o); SampledPose u;p[i].b->sample(std::max(0.f,t),u);float e[4],w[4];fx(u,w);fx(o,e); for(int q=0;q<4;++q){endb[i][q]=std::min(endb[i][q],w[q]);runWrong=std::max(runWrong,std::min(endb[i][q],q<2?-35.f:-17.f)-e[q]);}
      for(int l=0;l<2;++l){float rel[4],a[4];auto&L=plan::kLimb[l];blend::invMul(f[i].q[L.mid],f[i].q[L.end],rel);runWrist=std::max(runWrist,2*std::acos(std::min(1.f,std::fabs(rel[3])))*57.3f);(void)a;}
      for(auto&j:f[i].p)for(float q:j)if(!std::isfinite(q))bad++; }
    if(have){float st=0;for(int i=0;i<2;++i)for(int j=0;j<22;++j){float w[3];for(int k=0;k<3;++k)w[k]=f[i].p[j][k]-l1[i].p[j][k];st=std::max(st,walk::len3(w));}R.worstStep=std::max(R.worstStep,st);}
    if(have>1){float ac=0;for(int i=0;i<2;++i)for(int j=0;j<22;++j){float w[3];for(int k=0;k<3;++k)w[k]=f[i].p[j][k]-2*l1[i].p[j][k]+l2[i].p[j][k];if(only>=0&&mode&&walk::len3(w)>.03)printf("t %.2f x %.3f person %d joint %d acc %.1f\n",t,t/DD,i,j,100*walk::len3(w)); ac=std::max(ac,walk::len3(w));} runAcc=std::max(runAcc,ac);R.acc+=ac;R.n++;}
    if(t>=0&&t<DD){float x=t/DD; ++nf; for(int i=0;i<2;++i)for(int o=0;o<2;++o)for(int l=0;l<4;++l)for(int q=0;q<14;++q){if(plan::skips(i,o,l,q))continue; float e=dep(f,i,o,l,q)-std::max(d0[i][o][l][q],d1[i][o][l][q]); if(e>0){pen+=e;cat[mode][l/2][i==o][q==0||(q>=1&&q<=4)||q==13?0:q<=8?1:2]+=e;} }
      if(have&&t>0)for(int i=0;i<2;++i)for(int l=0;l<4;++l)if(h[i][l].scene){int E=plan::kLimb[l].end; if(f[i].p[E][2]<f0[i].p[E][2]+.03f){float w[3]={f[i].p[E][0]-l1[i].p[E][0],f[i].p[E][1]-l1[i].p[E][1],0};(l<2?R.hslide:R.slide)+=walk::len3(w);} } if(mode)for(int i=0;i<2;++i)for(int l=0;l<4;++l)if(h[i][l].scene&&p[i].p->moves[l]&&x<p[i].p->from[l]+.02f){int E=plan::kLimb[l].end;float w[3];for(int k=0;k<3;++k)w[k]=f[i].p[E][k]-f0[i].p[E][k];float q=walk::len3(w);drift[l/2]=std::max(drift[l/2],q);ds[l/2]+=q;dn[l/2]++;} }
    for(int i=0;i<2;++i){l2[i]=l1[i];l1[i]=f[i];} ++have; }
   for(int i=0;i<2;++i)for(int l=0;l<4;++l)if(h[i][l].scene)(l<2?R.hh:R.held)++;
   pens[mode]=pen/nf; R.pen+=pen/nf; R.pens.push_back(pen/nf); R.acs.push_back(runAcc); R.worstAcc=std::max(R.worstAcc,runAcc); R.wrong+=runWrong>12; R.worstWrong=std::max(R.worstWrong,runWrong); R.worstWrist=std::max(R.worstWrist,runWrist); R.wr+=runWrist; if(mode)bads.push_back({runAcc,r}); }
  better+=pens[1]<pens[0]-.002; worse+=pens[1]>pens[0]+.002; }
 for(int k=0;k<2;++k){auto&R=S2[k];size_t N=R.pens.size();std::sort(R.pens.begin(),R.pens.end());std::sort(R.acs.begin(),R.acs.end());
  printf("%s: limbs inside bodies on the way, mean %.2f cm (median %.2f, 90%% %.2f) | resting feet slide %.1f cm, hands %.1f cm | jerk median %.2f, 95%% %.2f, worst %.2f cm, mean %.3f | step worst %.1f | knees/elbows >12 deg past: %d of %zu, worst %.0f | wrist mean of worst %.0f, worst %.0f\n",k?"plan ":"blend",100*R.pen/N,100*R.pens[N/2],100*R.pens[N*9/10],R.held?100*R.slide/R.held:0,R.hh?100*R.hslide/R.hh:0,100*R.acs[N/2],100*R.acs[N*95/100],100*R.worstAcc,100*R.acc/R.n,100*R.worstStep,R.wrong,N,R.worstWrong,R.wr/N,R.worstWrist);}
 for(int l=0;l<2;++l)for(int o=0;o<2;++o)for(int q=0;q<3;++q)printf("  %s in %s %s: %.2f -> %.2f\n",l?"legs":"arms",o?"own":"other",q==0?"trunk":q==1?"legs":"arms",cat[0][l][o][q]/60/S2[0].pens.size(),cat[1][l][o][q]/60/1.4/S2[1].pens.size());
 printf("resting before their turn: hands move %.1f cm on average (worst %.1f), feet %.1f (worst %.1f)\n",100*ds[0]/dn[0],100*drift[0],100*ds[1]/dn[1],100*drift[1]); printf("limbs planned %d, left to the blend %d\n",mv,nm);
 std::sort(bads.rbegin(),bads.rend()); for(int i=0;i<6&&i<(int)bads.size();++i)printf("run %d jerk %.1f cm; ",bads[i].second,bads[i].first*100);
 printf("\nless inside: %d, more: %d | planning %.2f ms, worst %.2f | not a number: %d\n",better,worse,ms/S2[1].pens.size(),msMax,bad); fflush(stdout); return bad; }
