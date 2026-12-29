#include <cstdio>
#include "walk_math.h"
using namespace ostim; using namespace ostim::walk;
int bad,n; 
#define C(x) do{ ++n; if(!(x)){bad++; if(bad<20) printf("FAIL %d %s\n",__LINE__,#x);} }while(0)
static float rnd(){ static unsigned s=7; s=s*1664525u+1013904223u; return (s>>8)/16777216.0f*2-1; }
static float ang(const float a[4],const float b[4]){ return 2*std::acos(std::min(1.0f,std::fabs(blend::dot(a,b)))); }
int main(){
 const float id[4]={0,0,0,1};
 // arm: the wrist lands where it is told, lengths stay, elbow keeps its side
 for(int k=0;k<20000;++k){ float s[3]={rnd(),rnd(),rnd()+1}, e[3],w[3],to[3]; float a[3]={rnd(),rnd(),-1.2f+rnd()*.5f},b[3]={rnd(),rnd(),-1.2f+rnd()*.5f}; unit(a);unit(b);
  for(int i=0;i<3;++i){e[i]=s[i]+a[i]*.29f; w[i]=e[i]+b[i]*.25f; }
  float d[3]={rnd(),rnd(),rnd()}; if(!unit(d))continue; float L=.12f+.40f*std::fabs(rnd()); for(int i=0;i<3;++i) to[i]=s[i]+d[i]*L;
  float back[3]={0,-1,0},q1[4],q2[4]; arm(s,e,w,to,back,q1,q2);
  float se[3]={e[0]-s[0],e[1]-s[1],e[2]-s[2]},ew[3]={w[0]-e[0],w[1]-e[1],w[2]-e[2]},x[3],y[3],t[3]; rot(q1,se,x); rot(q1,ew,t); rot(q2,t,y);
  float err=0; for(int i=0;i<3;++i){float v=s[i]+x[i]+y[i]-to[i]; err+=v*v;} C(std::sqrt(err)<0.004f); }
 // straight arm, target straight below: no NaN, elbow goes back
 { float s[3]={0,0,1.4f},e[3]={0,0,1.11f},w[3]={0,0,.86f},to[3]={0,0,.92f},back[3]={0,-1,0},q1[4],q2[4]; arm(s,e,w,to,back,q1,q2); float se[3]={0,0,-.29f},x[3]; rot(q1,se,x); C(x[1]<-0.05f); C(std::isfinite(q2[0])); }
 // meeting point: reachable by both, vanishes when far apart, continuous
 { float last=2; for(float d=.2f;d<1.6f;d+=.001f){ float a[3]={0,0,1.4f},b[3]={d,0,1.37f},sw[3]={0,.05f,0},o[3],e; bool ok=meet(a,b,.54f,sw,o,e); if(!ok)e=0; C(e<=last+1e-4f); if(last<2) C(last-e<0.03f); last=e; if(ok){ float v[3]={o[0]-a[0],o[1]-a[1],o[2]-a[2]}; C(len3(v)<.54f*1.02f); C(o[2]<1.37f);} if(d<.7f) C(e>.95f);} C(last<=0.001f); }
 // head: looks at what is ahead, stops at the limits, chest turned
 for(int k=0;k<5000;++k){ float ax[3]={rnd(),rnd(),rnd()}; unit(ax); float ch[4]; about(ax,rnd()*2,ch); float yaw=rnd()*1.1f,p=rnd()*.5f; float loc[3]={-std::sin(yaw)*std::cos(p),std::cos(yaw)*std::cos(p),std::sin(p)},dir[3]; rot(ch,loc,dir);
  float nk[4],hd[4]; std::memcpy(nk,ch,16); std::memcpy(hd,ch,16); turnHead(dir,1,ch,nk,hd); float f[3]={0,1,0},o[3]; rot(hd,f,o); C(dot3(o,dir)>.9995f); }
 { float nk[4]={0,0,0,1},hd[4]={0,0,0,1},dir[3]={.05f,-1,0}; turnHead(dir,1,id,nk,hd); C(ang(hd,id)<.05f); { float was=0,most=0; for(int i=-180;i<=180;++i){ float a=i*.0174533f,d[3]={-std::sin(a),std::cos(a),0},nn[4]={0,0,0,1},h[4]={0,0,0,1}; turnHead(d,1,id,nn,h); float y=2*std::atan2(h[2],h[3]); if(i>-180) most=std::max(most,std::fabs(y-was)); was=y; } C(most<.06f); } { float s[3]={-1,.2f,0},nn[4]={0,0,0,1},h[4]={0,0,0,1}; unit(s); turnHead(s,1,id,nn,h); C(ang(h,id)>1.0f&&ang(h,id)<1.16f); } float h0[4]={0,0,0,1}; turnHead(dir,0,id,nk,h0); C(ang(h0,id)<1e-3f); }
 // a place in the world as the entity sees it, and back
 for(int k=0;k<5000;++k){ float e[3]={rnd()*2000,rnd()*2000,30},p[3]={e[0]+rnd(),e[1]+rnd(),e[2]+rnd()},h=rnd()*3,up[3]={0,0,1},q[4],op[3],oq[4]; float ax[3]={rnd(),rnd(),rnd()}; unit(ax); about(ax,rnd()*3,q); float s=.95f; intoEntity(e,h,s,p,q,op,oq);
  float r[4],b[3],bq[4]; about(up,h,r); for(float&v:op)v*=s; rot(r,op,b); for(int i=0;i<3;++i) C(std::fabs(b[i]+e[i]-p[i])<.002f); blend::mul(r,oq,bq); C(ang(bq,q)<.01f); }
 // a box's edge
 C(std::fabs(reachOf(1,.5f,0,1,0)-1)<1e-4f); C(std::fabs(reachOf(1,.5f,0,0,1)-.5f)<1e-4f); C(std::fabs(reachOf(1,.5f,1.5707963f,0,1)-1)<1e-3f);
 // from standing to lying the short way
 for(int i=0;i<=10;++i){ float a[4]={0,0,0,1},ax[3]={1,0,0},b[4],o[4]; about(ax,1.5f,b); for(float&v:b)v=-v; mixQ(a,b,i/10.f,o); C(std::fabs(ang(o,a)-.15f*i)<.01f);}
 printf("walk: %d checks, %d failed\n",n,bad); return bad; }
