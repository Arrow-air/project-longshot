#include "precharge.h"
#include <assert.h>
#include <stdio.h>
#include <math.h>
int main(void) {
  const char *names[]={"normal 4.7 mF","short","initial zero","stale ADC","lost permission",
    "reset with latch on","boot request high","no latch reply","slow 10 mF","clock wrap",
    "stalled task","gate supply low","post-start trip","cancel request","single low sample",
    "missing ADC in ramp","ADC beyond range","abrupt zero","voltage sag"};
  for(int mode=0;mode<19;mode++) {
    struct pc s={0};
    unsigned nset=0, pre=0;
    bool latch=mode==5;
    for(unsigned t=0;t<750;t++) {
      if(mode==10 && t>80 && t<110) continue;
      if(mode==12 && t>=450) latch=false;
      double tau=16.5*(mode==8?10.:4.7);
      uint32_t drop=t<=30?58000:(uint32_t)(58000*exp(-(double)(t-30)/tau));
      if(mode==1 || mode==14) drop=(mode==14 && t==50)?0:58000;
      if(mode==2 || (mode==17 && t>=35)) drop=0;
      if(mode==16 && t>=80) drop=UINT32_MAX;
      struct pc_input i={.ms=t+(mode==9?UINT32_MAX-80u:0),.pack_mv=(mode==18 && t>=45)?48000:58000,
        .gate_mv=mode==11?30000:58000,.drop_mv=drop,
        .valid=!(mode==3 || (mode==15 && t==120)),.permit=mode!=4||t<80,
        .request=(mode==6 || t>=10) && !(mode==13 && t>=80),.latched=latch};
      struct pc_output o=pc_step(&s,i);
      if(o.set6) {assert(o.pre7 && o.gate18 && i.drop_mv<=1740);nset++;
        if(mode!=7) latch=true;}
      if(o.pre7) pre++;
      if(mode==5) assert(!o.gate18 && !o.set6 && !o.pre7);
      if(t>=450) assert(!o.pre7 && !o.set6);
    }
    assert(nset==((mode==0||mode==7||mode==9||mode==12)?2u:0u));
    assert(s.stage==((mode==0||mode==5||mode==9)?RUN:(mode==3||mode==6)?IDLE:LOCKED));
    assert(pre<=420);
    printf("PASS %-25s  PRE=%3u ms  SET=%u ms\n",names[mode],pre,nset);
  }
}
