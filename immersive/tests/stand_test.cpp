#include "pose_blend.h"
#include "walk_math.h"
#include <cstdio>
#include <memory>
#include <random>
using namespace ostim;
struct Vector3{float x,y,z;}; using Ped=int;
namespace math{ inline void qconj(const float*a,float*o){o[0]=-a[0];o[1]=-a[1];o[2]=-a[2];o[3]=a[3];} inline void qmul(const float*a,const float*b,float*o){float r[4];blend::mul(a,b,r);memcpy(o,r,16);} inline void qrot(const float*q,const float*v,float*o){float t[3];walk::rot(q,v,t);memcpy(o,t,12);} }
struct MappedBoneEntry{int boneIdx;int oanimSlotA,oanimSlotB;float blendT;float qBindObj[4];};
struct ActorPoseSlot{ bool active=true; uintptr_t skelObj=1; int pelvisBoneIdx=0,boneCount=0; MappedBoneEntry bones[80]; float qBasis[4],qBasisInv[4],entityScale=1,sceneScale=1,actorScale=1,alignScale=1,hipToPelvChar[3],rootBindRot[4]={0,0,0,1},rootBindT[3],pelvisBindT[3],entityRootChar[3],tiltQ[4]={0,0,0,1},sceneLocalYawRad=0; bool hasTilt=false; };
static float W[80][4],Pw[3];
static bool guardedWorldRot(uintptr_t,int b,float*o){memcpy(o,W[b],16);return true;} static bool guardedWorldPos(uintptr_t,int,float*o){memcpy(o,Pw,12);return true;}
#include "stand.inc"
static std::mt19937 g(5); static float R(float a){return a*((g()%20001)/10000.f-1);} static void Q(float*q,float a){float v[3]={R(1),R(1),R(1)};walk::unit(v);walk::about(v,R(a),q);}
static const float up[3]={0,0,1};
// what applyPoseToActor writes and the game makes of it
static void render(const ActorPoseSlot&a,SampledPose p,const float*E,float h){ if(a.hasTilt){float t[4];math::qmul(a.tiltQ,p.rootRotDelta,t);memcpy(p.rootRotDelta,t,16);for(int i=0;i<SLOT_COUNT;++i)if(p.hasSlot[i]){math::qmul(a.tiltQ,p.qDelta[i],t);memcpy(p.qDelta[i],t,16);}}
 float t[3],rc[3],ro[3],v[3],q[4]; computeTargetPelvChar(a,p.rootPos,p.rootRotDelta,t); float S=a.entityScale; for(int k=0;k<3;++k)rc[k]=(t[k]-a.entityRootChar[k])/S; math::qrot(a.qBasis,rc,ro); math::qrot(a.rootBindRot,a.pelvisBindT,v); for(int k=0;k<3;++k)v[k]=(v[k]+ro[k]+a.rootBindT[k])*S; walk::about(up,h,q); math::qrot(q,v,Pw); for(int k=0;k<3;++k)Pw[k]+=E[k];
 for(int b=0;b<a.boneCount;++b){auto&e=a.bones[b]; float d[4],x[4],y[4]; if(e.oanimSlotA==e.oanimSlotB)memcpy(d,p.qDelta[e.oanimSlotA],16);else qmath::slerp(p.qDelta[e.oanimSlotA],p.qDelta[e.oanimSlotB],e.blendT,d); math::qmul(a.qBasis,d,x);math::qmul(x,a.qBasisInv,y);math::qmul(y,e.qBindObj,x);math::qmul(q,x,W[b]);} }
static float ang(const float*a,const float*b){return 2*std::acos(std::min(1.f,std::fabs(blend::dot(a,b))));}
int main(){ int bad=0; float wr=0,wp=0,wr2=0,wp2=0,wr3=0,wp3=0; for(int r=0;r<4000;++r){ M m; auto&a=m.slots_[0].pose; float bq[4];walk::about(up,3.14159265f,a.qBasis);math::qconj(a.qBasis,a.qBasisInv);(void)bq;
  a.entityScale=1+R(.1);a.sceneScale=.96f;a.actorScale=1+R(.05);a.alignScale=1; for(int k=0;k<3;++k){a.hipToPelvChar[k]=R(.05);a.rootBindT[k]=R(.06);a.pelvisBindT[k]=R(.05);a.entityRootChar[k]=R(.8);} a.rootBindRot[0]=0; if(r&1){a.hasTilt=true;Q(a.tiltQ,.5);} a.sceneLocalYawRad=R(3);
  for(int i=0;i<52;++i){auto&e=a.bones[a.boneCount]; e.boneIdx=a.boneCount++; e.oanimSlotA=e.oanimSlotB=i;e.blendT=0;Q(e.qBindObj,3);} a.pelvisBoneIdx=0;
  SampledPose p; for(int k=0;k<3;++k)p.rootPos[k]=R(.8); for(int i=0;i<52;++i){Q(p.qDelta[i],2.5);p.hasSlot[i]=1;} memcpy(p.rootRotDelta,p.qDelta[SLOT_PELVIS],16);
  float E[3]={R(3000),R(3000),R(60)},h=R(3); render(a,p,E,h); float W0[80][4],P0[3];memcpy(W0,W,sizeof W);memcpy(P0,Pw,12);
  M::StandPose s; if(!m.keepStand(0,{E[0],E[1],E[2]},h,s)){bad++;continue;}
  // same place: the same pose comes back
  SampledPose o; M::standAsClip(a,s,{E[0],E[1],E[2]},h,h,o); for(int i=0;i<52;++i)wr=std::max(wr,ang(o.qDelta[i],p.qDelta[i])); for(int k=0;k<3;++k)wp=std::max(wp,std::fabs(o.rootPos[k]-p.rootPos[k]));
  // the entity put elsewhere: looks the same in the world
  float E2[3]={E[0]+R(1.5),E[1]+R(1.5),E[2]+R(.8)},h2=R(3); ActorPoseSlot b=a; for(float&v:b.entityRootChar)v=R(.8); SampledPose o2; M::standAsClip(b,s,{E2[0],E2[1],E2[2]},h2,h2,o2); auto c=M::stillClip(o2); if(!c->valid())bad++; SampledPose o3;c->sample(.3f,o3); memcpy(o3.rootRotDelta,o2.rootRotDelta,16); render(b,o3,E2,h2); for(int i=0;i<52;++i)wr2=std::max(wr2,ang(W[i],W0[i])); for(int k=0;k<3;++k)wp2=std::max(wp2,std::fabs(Pw[k]-P0[k]));
  // leaving: the scene places the entity by its own rule, the pose must stand at `to`
  float to[3]={E2[0]+R(1.5),E2[1]+R(1.5),E2[2]+R(.8)},ht=R(3); M::StandPose t=s; M::moveStand(t,{to[0],to[1],to[2]},ht,b); SampledPose o4; M::standAsClip(b,t,{E2[0],E2[1],E2[2]},h2,h2-b.sceneLocalYawRad,o4); float c0[3],c1[3];memcpy(c0,b.entityRootChar,12); SampledPose u=o4; if(b.hasTilt){float z[4];math::qmul(b.tiltQ,u.rootRotDelta,z);memcpy(u.rootRotDelta,z,16);} computeTargetPelvChar(b,u.rootPos,u.rootRotDelta,c1); ActorPoseSlot d=b;memcpy(d.entityRootChar,c1,12); float sr=h2-b.sceneLocalYawRad,dx=-(c1[0]-c0[0]),dy=-(c1[1]-c0[1]); float E4[3]={E2[0]+std::cos(sr)*dx-std::sin(sr)*dy,E2[1]+std::sin(sr)*dx+std::cos(sr)*dy,E2[2]+c1[2]-c0[2]}; render(d,o4,E4,h2);
  float q[4],v[3]={P0[0]-E[0],P0[1]-E[1],P0[2]-E[2]},w[3];walk::about(up,ht-h,q);math::qrot(q,v,w); for(int k=0;k<3;++k)wp3=std::max(wp3,std::fabs(to[k]+w[k]-Pw[k])); for(int i=0;i<52;++i){float x[4];math::qmul(q,W0[i],x);wr3=std::max(wr3,ang(x,W[i]));} }
 bool ok=!bad&&wr<.01&&wp<.003&&wr2<.01&&wp2<.004&&wr3<.01&&wp3<.004; printf("stand: %s bad %d | back %.4f rad %.4f m | elsewhere %.4f %.4f | leaving %.4f %.4f\n",ok?"OK":"FAIL",bad,wr,wp,wr2,wp2,wr3,wp3); return !ok; }
