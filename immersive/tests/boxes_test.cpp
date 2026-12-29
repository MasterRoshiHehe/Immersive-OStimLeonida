#include "plugin.cpp"
static int bad,n; static void ck(bool b,const std::string&t){++n;if(!b)++bad;std::printf("%s %s\n",b?"ok  ":"FAIL",t.c_str());std::fflush(stdout);}
static OmlState S; static OmlPad P; static int hints,look,taken=-1; static OmlApi A{};
extern "C" __declspec(dllexport) const OmlApi* oml_test_get(int32_t){return &A;}
static bool ctx,theirs; static uint64_t hero=0xD058819F; static int notes,locks,unlocks,depth,badnote; static uint64_t obj[8],inner[0x98/8+2],cls[8],cls2[8],binding[0x4D0/8]; static uint8_t* img; static uint8_t* F;
static vise_status_t VISE_CALL nat(void*,uint64_t h,vise_native_ctx_v1*c) noexcept{auto*r=c->returns;r[0]=r[1]=0;c->return_count=1;switch(h){
 case 0x5BCEDE49ECAADB25ull:r[0]=ctx||theirs;break;case 0xA2BD4F18E965537Bull:ctx=c->args[0]==0x5F6C1D83;break;case 0xEB6E2CA502645108ull:ctx=false;break;
 case 0x26A8372BB81C7A4Full:r[0]=3;break;case 0x6BB683FC651CCE47ull:r[0]=c->args[0]==3?hero:0;break;case 0x45651669594B90BAull:r[0]=c->args[0]+1;break;case 0x85F32F00ECA27047ull:r[0]=0xABC00000000ull+c->args[0];break;
 case 0xCFF4391AEED220A9ull:r[0]=c->args[0];r[1]=9;break;case 0x9351E011CE38F58Eull:r[0]=c->args[0]==0x072B3FF4?77:55;r[1]=1;break;} return VISE_OK;}
static void do_lock(void*){++locks;++depth;*(uint32_t*)(img+0xAAD44E4)=4242;} static void do_unlock(void*){++unlocks;--depth;}
static void do_note(void*p){++notes;if(depth!=1||(uint8_t*)p<F||(uint8_t*)p>=F+0x90)++badnote;}
static uint8_t* page(uint32_t r){VirtualAlloc(img+(r&~0xFFFu),0x2000,MEM_COMMIT,PAGE_EXECUTE_READWRITE);return img+r;}
static void jump(uint8_t*p,void*f){p[0]=0x48;p[1]=0xB8;memcpy(p+2,&f,8);p[10]=0xFF;p[11]=0xE0;}
template<class T>static T g(uint32_t a){T v;memcpy(&v,F+a,sizeof v);return v;}
static vise_status_t VISE_CALL ti(void*,vise_target_image_info_v1*o) noexcept{o->base_address=(uint64_t)img;o->image_size=0xAAD6000;return VISE_OK;}
static void go(int ms){for(int i=0;i<ms/16+1;++i){static ULONGLONG t=100000;t+=16;run_people(t,false||look);}}
int main(){
 img=(uint8_t*)VirtualAlloc(nullptr,0xAAD6000,MEM_RESERVE,PAGE_EXECUTE_READWRITE); F=(uint8_t*)inner+8;
 {uint8_t c[]={0x56,0x48,0x83,0xEC,0x30,0x85,0xC9,0x0F,0x84,0,0,0,0,0x48,0xB8,0,0,0,0,0,0,0,0,0x48,0x83,0xC4,0x30,0x5E,0xC3};void*o=obj;memcpy(c+15,&o,8);memcpy(page(0x1540FD0),c,sizeof c);}
 {uint8_t c[]={0x56,0x57,0x53,0x48,0x83,0xEC,0x30,0x48,0x89,0xCE,0x48,0xB8,0,0,0,0,0,0,0,0,0xFF,0xD0,0x48,0x83,0xC4,0x30,0x5B,0x5F,0x5E,0xC3};void*f=(void*)do_note;memcpy(c+12,&f,8);memcpy(page(0x1517F10),c,sizeof c);}
 {uint8_t*p=page(0x4B40);jump(p,(void*)do_lock);uint8_t b[]={0x8B,0xB8,0x54,0x14,0,0};memcpy(p+0x21,b,6);p=page(0x4D9DAB0);jump(p,(void*)do_unlock);memset(p+14,0xFF,4);}
 page(0xAAD44E0);{uint8_t*r=page(0x9E24948);*(uint32_t*)r=4;auto*st=(uint8_t*)calloc(4,0x190);memset(st,0x80,0x640);for(int i=0;i<4;++i)memset(st+i*0x190,0x80,16);*(uint8_t**)(r+8)=st;
  uint32_t h=0xC7258F1E;h=(h^(h>>16))*0x85EBCA6Bu;h=(h^(h>>13))*0xC2B2AE35u;h^=h>>16;uint32_t a=(h>>7)&3;memset(st+a*0x190,0x01,16);if((h&0x7F)==1)st[a*0x190]=2;auto*q=st+((a+1)&3)*0x190;q[5]=h&0x7F;*(uint32_t*)(q+0x10+5*0x18)=0xC7258F1E;*(void**)(q+0x18+5*0x18)=binding;}
 *(uint32_t*)((uint8_t*)binding+0x4C0)=0x80000012;*(uint32_t*)((uint8_t*)binding+0x4C8)=0x1234;*(uint32_t*)((uint8_t*)cls+0x18)=0x1234;obj[0]=(uint64_t)cls|0x4000000000000000ull;obj[1+3]=(uint64_t)inner;inner[0]=(uint64_t)cls2;
 F[0]=1;F[4]=3;F[0x14]=1;F[0x58]=2;*(uint64_t*)(F+0x40)=111;*(uint64_t*)(F+0x80)=222;F[0x38]=1;*(uint64_t*)(F+0x90)=0x5555;
 static uint64_t vec[256];static uint8_t block[0x1500];uint64_t**old;__asm__("movq %%gs:0x58,%0":"=r"(old));for(int i=0;i<8;++i)vec[i]=(uint64_t)old[i];vec[36]=(uint64_t)block;*(uint32_t*)(block+0x1454)=4242;*(uint64_t*)(block+0x1470)=0x100000;*(uint64_t*)(block+0x1478)=0x100000;
 uint64_t*nv=vec;__asm__("movq %0,%%gs:0x58"::"r"(nv));
 static vise_host_api_v1 H{};H.invoke_native=nat;H.target_image=ti;H.log=[](void*,vise_log_level_t,vise_str_view_t m) noexcept{std::printf("     VISE %.*s\n",(int)m.len,m.data);};g_host=&H;g_boxes.link(&H,[](const std::string&s){log_line(VISE_LOG_INFO,s.c_str());});
 A.size=sizeof A;A.GetState=[](OmlState*o)->int32_t{auto z=o->size;*o=S;o->size=z;return 1;};A.GetPad=[](OmlPad*o)->int32_t{*o=P;o->size=sizeof P;return 1;};A.Hints=[]()->int32_t{return hints;};A.SetPerson=[](int32_t w){taken=w;S.person=w;};g_api=&A;
 g_ui.available=1;static int loads;g_ui.picture_load=[](void*,const char*p,const char*,uint64_t*k) noexcept->vise_status_t{std::printf("     load %s\n",p);*k=0xB0+ ++loads;return VISE_OK;};
 P.connected=1;S.active=1;S.actorCount=2;S.actor[0].isPlayer=1;S.actor[0].isFemale=1;S.actor[1].isFemale=1;
 go(1000);ck(!ctx&&!locks,"no scene: nothing touched");
 hints=OML_HINT_SCENE;go(600);ck(ctx,"scene: the real switch is blocked");ck(!locks,"boxes untouched until held");
 uint8_t before[0x90];memcpy(before,F,0x90);
 hints|=OML_HINT_PEOPLE;P.held=OML_PAD_RIGHT;go(50);
 ck(g<uint8_t>(0x8C)==1&&g<uint32_t>(0)==2&&F[4]==0&&F[0x38]==0,"shown, both, no heart, no clock");ck(F[0x14]==1&&F[0x54]==0,"Lucia lit");ck(g<uint64_t>(0x40)==0xABC00000000ull+0xD05881A0&&(int)g<uint32_t>(0x48)==-1502608297,"her own portrait");ck(g<uint64_t>(0x80)==0xB1,"the other: plain picture");ck(*(uint64_t*)(F+0x90)==0x5555,"nothing past the end");
 int k=notes;go(200);ck(notes==k,"unchanged: no more notices");F[0x8C]=0;go(16);ck(F[0x8C]==1,"the game hides it: shown again");
 P.held|=OML_PAD_R1;go(64);P.held&=~OML_PAD_R1;go(32);ck(F[0x14]==0&&F[0x54]==1,"R1: the other is lit, once per press");
 hints&=~OML_HINT_PEOPLE;P.held=0;go(16);ck(taken==1&&F[0x8C]==0,"let go: taken, boxes gone");ck(g<uint64_t>(0x40)!=111,"still ours while it fades");go(500);ck(!memcmp(before,F,0x90),"all put back");
 S.actor[1].ped[0]=77;S.actor[1].ped[1]=1;S.actor[1].isFemale=0;hints|=OML_HINT_PEOPLE;go(32);ck(F[0x54]==1&&g<uint64_t>(0x80)==0xABC00000000ull+0x072B3FF5,"Jason in the scene: his portrait, opens on him");
 look=1;go(32);ck(F[0x8C]==0&&S.person==1,"menu or wheel: closed, nobody changed");look=0;go(500);ck(F[0x8C]==0&&!memcmp(before,F,0x90),"and stays closed in that hold");hints&=~OML_HINT_PEOPLE;go(32);
 S.actorCount=3;S.actor[2].isFemale=1;S.actor[1]={};S.actor[1].isFemale=1;S.person=0;hints|=OML_HINT_PEOPLE;go(32);P.held=OML_PAD_R1;go(16);P.held=0;go(16);ck(F[0x54]==1&&g<uint64_t>(0x40)==0xB2,"three: lit is the second, the other box shows the third");
 hints=0;go(16);ck(!ctx&&F[0x8C]==0,"scene over: closed, the game's switch works again");go(500);ck(!memcmp(before,F,0x90),"put back");
 theirs=true;hints=OML_HINT_SCENE;go(600);hints=0;theirs=false;ctx=true;go(32);ck(ctx,"the game's own block isn't lifted by us");ctx=false;
 hints=OML_HINT_SCENE|OML_HINT_PEOPLE;hero=0x072B3FF4;S.actorCount=2;go(32);ck(F[0x54]==1&&g<uint64_t>(0x80)==0xABC00000000ull+0x072B3FF5&&F[0x14]==0,"played as Jason: his box is the left one");g_people={};g_boxes.stop();block_switch(false);ck(!memcmp(before,F,0x90)&&!ctx,"unloaded while open: all put back at once");
 obj[4]=0;hints|=OML_HINT_PEOPLE;go(32);hints=OML_HINT_SCENE;go(16);ck(depth==0,"no box data: no harm");obj[4]=(uint64_t)inner;F[0]=9;hints|=OML_HINT_PEOPLE;go(32);ck(F[0x8C]==0&&F[0]==9,"strange data: never written");
 ck(locks==unlocks&&!badnote,"lock and unlock in pairs, notices under it");
 __asm__("movq %0,%%gs:0x58"::"r"(old));std::printf("boxes: %d of %d failed\n",bad,n);fflush(stdout);TerminateProcess(GetCurrentProcess(),bad);}
