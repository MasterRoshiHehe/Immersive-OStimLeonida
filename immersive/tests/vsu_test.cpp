// the clothing rule of Lewd mode on OStim's own stage maths: same body as in buildVsuSignals
#include "vsu_undress.h"
#include <cstdio>
using namespace ostim::vsu; static int bad;
static void ck(const char*t,int got,int want){if(got!=want)++bad;std::printf("%s %s: %d\n",got==want?"ok  ":"FAIL",t,got);}
static int st(bool idle,bool kiss,bool oral,bool sex,bool torso,bool lower,bool full,float ex,int cur=0){VsuSceneSignals s{};s.autoUndress=true;s.undressAtStart=true;s.isIdlePose=idle;s.isKissing=kiss;s.isOral=oral;s.isSexualAction=sex;s.isForeplay=!idle&&!sex&&!oral;s.wantsTorsoStrip=torso;s.wantsLowerStrip=lower;s.wantsFullStrip=full;s.excitement=ex;s.currentStage=cur;
 {VsuSceneSignals& sig=s;
#include "/tmp/w/rule.inc"
 } return (int)computeDesiredStage(VsuMode::Staged,s);}
int main(){ck("standing, start",st(1,0,0,0,0,0,0,0),0);ck("standing, very excited",st(1,0,0,0,0,0,0,90),0);ck("kiss",st(0,1,0,0,0,0,0,40),0);ck("unlabelled pose",st(0,0,0,0,0,0,0,40),0);ck("needs the chest",st(0,0,0,0,1,0,0,0),2);ck("needs below",st(0,0,0,0,0,1,0,0),3);ck("oral",st(0,0,1,0,0,0,0,0),3);ck("sex",st(0,0,0,1,0,0,0,0),3);ck("stays as it was after",st(1,0,0,0,0,0,0,0,2),2);std::printf(bad?"%d FAILED\n":"ALL OK\n",bad);return bad;}
