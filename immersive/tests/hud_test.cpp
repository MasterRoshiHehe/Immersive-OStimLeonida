#include "hud.h"
#include <cstdio>
#include <algorithm>
#include <cstring>
static int bad; static void ck(bool b,const std::string&t){if(!b)++bad;std::printf("%s %s\n",b?"ok  ":"FAIL",t.c_str());}
static OmlState S; static OmlPad P; static std::vector<OmlCommand> C; static std::vector<Event> E; static int loads; static std::vector<std::string> names;
static bool has(const char*n,const std::string&p){for(auto&e:E)if(e.name==n&&e.json.find(p)!=std::string::npos)return true;return false;}
static size_t cnt(const std::string&s,const std::string&p){size_t n=0;for(size_t i=0;(i=s.find(p,i))!=std::string::npos;++i)++n;return n;}
static std::string lastw(){for(size_t i=E.size();i--;)if(E[i].name=="mod_wheel.guest")return E[i].json;return "";}
int main(){
  static OmlApi A{}; A.size=sizeof A;
  A.GetState=[](OmlState*o)->int32_t{auto z=o->size;*o=S;o->size=z;return 1;}; A.GetPad=[](OmlPad*o)->int32_t{*o=P;o->size=sizeof P;return 1;};
  A.Command=[](const OmlCommand*c)->int32_t{C.push_back(*c);return 1;}; A.SlotName=[](int32_t i)->const char*{static const char*n[]={"Headgear","Jacket","Gloves","Belt","Shirt","Trousers","Shoes","Socks","Bra","Briefs"};return n[i];};
  static vise_gameui_api_v1 U{}; U.size=sizeof U; static int busy=2; U.picture_load=[](void*,const char*p,const char*,uint64_t*k) noexcept->vise_status_t{*k=0;if(busy-->0)return VISE_ERR_UNAVAILABLE;names.push_back(p);*k=0xC0+loads++;return VISE_OK;};
  Hud h; h.link(&A); h.pictures(&U); uint64_t now=1000; auto send=[](const Event&e){E.push_back(e);}; auto go=[&](int ms,bool on=true,bool busy=false){for(int i=0;i<ms/16+1;++i)h.tick(now+=16,on,busy,send);};
  S.ready=1; std::strcpy(S.partner,"Mia"); S.partnersNear=1;
  go(200,false); ck(!has("mod_wheel.guest","START")&&loads==0,"mode off: no guest, no pictures");
  go(200); ck(has("mod_wheel.guest","With Mia")&&has("mod_wheel.guest","Alone")&&!has("mod_wheel.guest","two nearest"),"no scene: ways to start"); ck(!has("immersive_ostim.bars","\"n\""),"no bars");
  h.pick("s2"); ck(C.size()==1&&C[0].type==OML_START_2P_SCENE,"picked: a scene with the nearest"); C.clear();
  S.active=1;S.actorCount=2;std::strcpy(S.actor[0].name,"Lucia");std::strcpy(S.actor[1].name,"Mia");S.actor[0].isFemale=1;S.actor[0].excitement=50;S.actor[0].worn=0x1B0;S.actor[0].stripped=0x40;S.actor[1].worn=0x30;
  S.navCount=11;for(int i=0;i<11;++i){std::snprintf(S.nav[i].id,160,"%s_scene_%d",std::string(120,'x').c_str(),i);std::snprintf(S.nav[i].label,96,"Option \"%d\"",i);}
  S.clothesCount=1;std::strcpy(S.clothes[0].name,"Underwear");
  E.clear();go(200);auto w=lastw(); ck(cnt(w,"\"name\"")==3&&cnt(w,"CLOTHES\"")==2,"scene: NEXT and clothes for both"); ck(cnt(w,"0x0\"")==0,"every tile has a picture before the wheel is open"); ck(has("immersive_ostim.bars","\"v\":100,\"f\":1"),"bar at half");
  ck(w.find("LUCIA - TAKE OFF")!=w.npos&&w.find("LUCIA - PUT ON")!=w.npos&&w.find("Headgear")==w.npos,"only what is worn or was taken off");
  int l0=loads; h.focus(true,0,0);go(3000);h.focus(true,0,1);go(500);h.focus(true,1,0);go(500); (void)l0; {auto u=names; std::sort(u.begin(),u.end()); ck(std::unique(u.begin(),u.end())==u.end()&&loads==9,"none loaded twice: "+std::to_string(loads));} ck(cnt(lastw(),"0x0\"")==0,"pages and tabs: all have one");
  for(auto [t,s]:{std::pair{"Return","w_back"},{"turn around (Lucia)","w_turn"},{"kneel up (Lucia)","w_kneel"},{"lie on Lucia","w_lie"},{"sit back (Lucia)","w_sit"},{"mount Partner","w_sit"},{"lean back (Lucia)","w_lean"},{"Access Open Animations RE...","w_list"},{"Kiss her neck","w_kiss"},{"stand up","w_stand"},{"Undress","w_clothes"},{"understand","w_heart"},{"","w_heart"}}) ck(!std::strcmp(sign_of(t),s),std::string(t)+" -> "+sign_of(t));
  for(auto&n:names) if(FILE*f=std::fopen(("/tmp/lewd/scripts/"+n).c_str(),"rb"))std::fclose(f);else ck(false,"no file "+n);
  auto id=[&](const std::string&label){auto s=lastw();auto i=s.find("\"label\":\""+label);i=s.rfind("\"id\":\"",i)+6;return s.substr(i,s.find('"',i)-i);};
  C.clear();h.pick(id("Shirt"));ck(C.size()==1&&C[0].type==OML_TOGGLE_CLOTH_SLOT&&C[0].intArg==0&&C[0].intValue==4,"Lucia's shirt");
  C.clear();h.pick("c1.5");ck(C.size()==1&&C[0].intArg==1&&C[0].intValue==5,"the other one's trousers"); C.clear();h.pick("c1.0");ck(C.empty(),"something not worn: nothing");
  C.clear();h.pick("p1.0");ck(C.size()==1&&C[0].type==OML_APPLY_UNDRESS_PRESET&&C[0].intArg==1,"a preset");
  C.clear();h.pick(id("Option \\\"9"));ck(C.size()==1&&C[0].type==OML_NAVIGATE_SCENE&&!std::strcmp(C[0].str,S.nav[9].id),"NEXT goes to the scene with the long id");
  C.clear();auto old=id("Option \\\"3");S.navCount=2;h.pick(old);ck(C.empty(),"a choice that is gone: nothing");
  P.connected=1;P.lt=P.rt=0;go(32);E.clear();P.rt=1;go(64);ck(has("mod_wheel.guest_turn","1")&&E.size()<9,"R2 turns the page");int n=0;for(auto&e:E)n+=e.name=="mod_wheel.guest_turn";ck(n==1,"once per press");P.rt=0;P.rx=.9f;go(32);ck(has("mod_wheel.stick","true"),"stick");
  E.clear();h.focus(false,0,0);go(32);ck(has("mod_wheel.stick","false"),"stick let go with the wheel");
  E.clear();go(200,true,true);ck(lastw()=="{\"tabs\":[]}","the menu is open: L1 is the game's"); E.clear();go(3000,true,true);ck(lastw().empty(),"said once");
  S.navCount=48;S.actorCount=8;for(int i=0;i<48;++i)std::snprintf(S.nav[i].label,96,"%s%d",std::string(80,'L').c_str(),i);for(int i=0;i<8;++i){S.actor[i].worn=0x3FF;std::snprintf(S.actor[i].name,sizeof S.actor[i].name,"Somebody long %d",i);}
  E.clear();h.focus(true,0,0);go(1200);size_t big=0;for(auto&e:E)big=std::max(big,e.json.size());ck(big>9000&&big<16384&&lastw().substr(lastw().size()-2)=="]}","eight people, 48 choices: largest event "+std::to_string(big));
  E.clear();h.stop(send);ck(lastw()=="{\"tabs\":[]}","stopping gives the wheel back");
  S.actorCount=3;S.navCount=0;S.person=1;for(int i=0;i<3;++i)std::snprintf(S.actor[i].name,sizeof S.actor[i].name,"P%d",i);E.clear();h.focus(true,0,0);go(1200);{auto q=lastw();auto a=q.find("P1 -"),b=q.find("P0 -"),c=q.find("P2 -");ck(a<b&&b<c&&c!=q.npos,"the chosen person's clothes come first");}
  std::printf(bad?"%d FAILED\n":"ALL OK\n",bad);return bad;}
