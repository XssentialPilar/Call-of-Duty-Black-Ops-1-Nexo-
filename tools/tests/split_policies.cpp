#ifdef NDEBUG
#error This test requires assertions
#endif
#include "../../engine/overlay/src/gfx_d3d/bo1_stream_window.h"
#include "../../engine/overlay/src/qcommon/bo1_save_schedule.h"
#include <cassert>
#include <cstdio>
#include <cmath>
int main(){
 using S=BO1SaveSchedule;
 S s;
 assert(s.frame(100,true,true,false,true)==S::Idle);
 assert(s.frame(9999,true,true,false,true)==S::Idle);
 assert(s.frame(10000,true,true,false,true)==S::Stats);
 assert(s.frame(12099,true,true,false,true)==S::Idle);
 assert(s.frame(12100,true,true,false,true)==S::Idle);
 S limit;
 assert(limit.frame(100,true,true,false,false)==S::Idle);
 assert(limit.frame(45099,true,true,false,false)==S::Idle);
 assert(limit.frame(45100,true,true,false,false)==S::Preferences);
 assert(s.frame(12101,true,true,false,true)==S::Idle);
 assert(s.frame(12102,true,true,true,true)==S::Preferences);
 assert(s.frame(12103,false,true,true,true)==S::Stats);
 assert(s.frame(12104,true,true,false,true)==S::Idle);
 assert(s.frame(12105,true,false,false,true)==S::Preferences);
 assert(s.frame(12106,false,false,false,true)==S::Stats);
 S t;
 assert(t.frame(0xfffffff0u,true,false,false,false)==S::Idle);
 assert(t.frame(1783,true,false,false,false)==S::Idle);
 assert(t.frame(1784,true,false,false,false)==S::Preferences);
 S u;
 assert(u.frame(120,true,false,false,false)==S::Idle);
 assert(u.frame(150,false,false,false,false)==S::Idle);
 assert(u.frame(2010,true,false,false,false)==S::Idle);
 int prefs=0,stats=0;
 S v; for(int i=0;i<120000;i+=6){auto r=v.frame(i,true,true,false,true);prefs+=r==S::Preferences;stats+=r==S::Stats;}
 assert(prefs==2 && stats==11);
 printf("save: continuous dirty for 120 s, %d prefs %d stats, pause + exit + wrap OK\n",prefs,stats);
 BO1StreamWindow w;
 for(unsigned n=0;n<=4;n++){
  w.begin(n,360000.f,false);
  auto end=w.radiusSquared(360000.f);
  assert(w.distance(0)==0 && w.distance(end/16.f)==end/16.f);
  assert(fabs(w.distance(end)-360000.f)<.125f);
  float last=0;
  for(unsigned d=1;d<=400000;d++){auto val=w.distance(float(d));assert(val>=last && val>=float(d));if(n<=1)assert(val==float(d));last=val;}
  printf("%u views, %.0f units, %u reads, %u bytes\n",n,sqrt(end),w.limit,w.bytes);
  assert(w.full(w.limit,0,1) && !w.full(0,0,20000000));
  if(n)assert(w.full(1,w.bytes-100,101));
  w.begin(n,360000.f,true);
  if(n)assert(!w.full(0,0,100000000) && w.full(1,0,1));
 }
 puts("policies OK");
}
