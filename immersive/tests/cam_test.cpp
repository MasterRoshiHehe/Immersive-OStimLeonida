#include <cstdio>
#include "menu_cam_math.h"
using namespace ostim; using namespace menu_cam;
int bad; 
int main(){ // project every head and foot: all must be right of the panel and on the screen
 for (float asp : {16/9.f, 21/9.f, 16/10.f}) for (int people=0; people<=2; ++people) for (int lying=0; lying<2; ++lying) for (float turn=0; turn<6.2f; turn+=0.7f) for (float tilt : {0.f,0.5f,1.3f}) {
  cine_math::ShotContext c; c.actorCount=people;
  for(int i=0;i<people;++i){ auto&a=c.actors[i]; a.valid=true; a.hipPos={10.f+i*0.4f,20.f,lying?1.f:0.95f}; a.eyePos=lying?Vec3{10.f+i*0.4f,20.65f,1.05f}:Vec3{10.f+i*0.4f,20.f,1.6f}; }
  Subject s=around(c,{10,20,0.9f}); View v=place(s,turn,tilt,1,asp);
  std::vector<Vec3> p; if(!people){p={{10,20,1.75f},{10,20,0.05f}};} for(int i=0;i<people;++i){auto&a=c.actors[i]; Vec3 u=a.eyePos-a.hipPos; p.push_back(a.eyePos+u*0.18f); p.push_back(a.hipPos-u*1.3f);} p.push_back(s.middle);
  Vec3 f=cine_math::pitchYawToDir(v.pitch,v.yaw), r{std::cos(v.yaw),std::sin(v.yaw),0}, u=cine_math::cross(r,f); float t=std::tan(16*cine_math::kDeg2Rad);
  for(size_t i=0;i<p.size();++i){ Vec3 d=p[i]-v.pos; float z=cine_math::dot(d,f), x=cine_math::dot(d,r)/z/t/asp, y=cine_math::dot(d,u)/z/t; float left=-1+2*covered(asp);
   if(z<0.3f||x<left-0.01f||x>1.01f||std::fabs(y)>1.01f){bad++; printf("FAIL asp %.2f people %d lying %d turn %.1f tilt %.1f pt %zu: x %.2f (panel ends %.2f) y %.2f\n",asp,people,lying,turn,tilt,i,x,left,y);} 
   if(i==p.size()-1 && std::fabs(x-(left+1)/2)>0.02f){bad++; printf("FAIL not in the middle %.2f\n",x);} } }
 // front: heading 0 looks along +y, so the camera is on the +y side, looking back
 View v=place({{0,0,1},0.94f},0,0,1,16/9.f); if(!(v.pos.y>3 && std::fabs(std::fabs(v.yaw)-cine_math::kPi)<0.01f)){bad++;printf("FAIL front\n");} printf("distance %.2f m\ncamera: %d failed\n",v.pos.y,bad); return bad; }
