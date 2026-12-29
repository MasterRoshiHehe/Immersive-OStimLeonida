#include <windows.h>
#include <cstdio>
#include <cmath>
#include "ostim_menu_link.h"
struct Cam { int cams, born, dead, active, render, renders; float p[3], r[3]; };
int bad; 
#define C(x,...) do{ bool k=(x); if(!k)bad++; printf(k?"ok   ":"FAIL "); printf(__VA_ARGS__); printf("\n"); fflush(stdout);}while(0)
int main(){ HMODULE vh=LoadLibraryA("ViceHook.dll"); auto fr=(void(*)())(void*)GetProcAddress(vh,"vh_frame"); auto cam=(Cam*(*)(int))(void*)GetProcAddress(vh,"vh_cam");
 HMODULE os=LoadLibraryA("mods\\OStimGTA.asi"); auto a=((OmlGetFn)(void*)GetProcAddress(os,OML_EXPORT))(1);
 auto run=[&](int n,int up){ while(n--){ if(n%20==0) a->SetHost(up); fr(); Sleep(16);} };
 run(60,2); Cam*c=cam(1); run(40,2); C(c->born==0,"menu shut: no camera of ours"); 
 run(60,1); C(c->born==1&&c->cams==1&&c->active==1&&c->render==1&&c->renders==1,"menu up: one camera, shown once (born %d active %d render %d calls %d)",c->born,c->active,c->render,c->renders);
 float dx=c->p[0]-100,dy=c->p[1]-200,dz=c->p[2]-30; C(std::hypot(dx,dy)>3&&std::hypot(dx,dy)<6&&std::fabs(dz)<0.5f,"it stands %.2f %.2f %.2f from her, looks %.2f %.2f",dx,dy,dz,c->r[0],c->r[2]);
 run(10,2); C(c->render==0&&c->cams==1,"menu shut: eases back"); run(50,2); C(c->cams==0&&c->active==0,"and the camera is gone (%d, active %d)",c->cams,c->active);
 run(30,1); run(5,2); run(60,1); C(c->cams==1&&c->active==1&&c->render==1,"shut and opened quickly: still one (cams %d active %d)",c->cams,c->active);
 for(int i=0;i<150;i++){fr();Sleep(40);} C(c->cams==0&&c->render==0,"the plugin gone: the camera is given back");
 printf("menu camera: %d failed\n",bad); fflush(stdout); TerminateProcess(GetCurrentProcess(),bad); }
