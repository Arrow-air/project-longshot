#include "precharge.h"
#include <assert.h>
#include <stdio.h>
#include <math.h>
int main(void) {
  const char *names[]={"normal 4.7 mF","short","initial zero","stale ADC","lost permission",
    "reset with latch on","boot request high","no latch reply","slow 20 mF","clock wrap",
    "stalled task","gate supply low","post-start trip","cancel request","single low sample",
    "missing ADC in ramp","ADC beyond range","abrupt zero","voltage sag"};
  for(int mode=0;mode<19;mode++) {
    struct pc s={0};
    unsigned nset=0, pre=0;
    bool latch=mode==5;
    for(unsigned t=0;t<900;t++) {
      if(mode==10 && t>220 && t<250) continue;
      if(mode==12 && t>=590) latch=false;
      double tau=7.87*(mode==8?20.:4.7);
      uint32_t drop=t<=170?58000:(uint32_t)(58000*exp(-(double)(t-170)/tau));
      if(mode==1 || mode==14) drop=(mode==14 && t==190)?0:58000;
      if(mode==2 || (mode==17 && t>=175)) drop=0;
      if(mode==16 && t>=220) drop=UINT32_MAX;
      struct pc_input i={.ms=t+(mode==9?UINT32_MAX-80u:0),.pack_mv=(mode==18 && t>=185)?48000:58000,
        .gate_mv=mode==11?30000:58000,.drop_mv=drop,
        .valid=!(mode==3 || (mode==15 && t==260)),.permit=mode!=4||t<220,
        .request=(mode==6 || t>=10) && !(mode==13 && t>=220),.latched=latch};
      struct pc_output o=pc_step(&s,i);
      if(o.set6) {assert(o.pre7 && o.gate18 && i.drop_mv<=PC_DROP_MAX);nset++;
        if(mode!=7) latch=true;}
      if(o.pre7) pre++;
      if(mode==5) assert(!o.gate18 && !o.set6 && !o.pre7);
      if(t>=590) assert(!o.pre7 && !o.set6);
    }
    assert(nset==((mode==0||mode==7||mode==9||mode==12)?2u:0u));
    assert(s.stage==((mode==0||mode==5||mode==9)?RUN:(mode==2||mode==3||mode==6||mode==10||mode==15)?IDLE:LOCKED));
    if(mode==10 || mode==15) assert(s.refused);
    if(mode==2) assert(s.refused && !pre);
    if(mode==1) assert(pre>=18 && pre<=21);  /* 58 V short: seen at PC_SHORT_AT */
    if(mode==8) assert(pre<=60);
    assert(pre<=420);
    printf("PASS %-25s  PRE=%3u ms  SET=%u ms\n",names[mode],pre,nset);
  }
  /* Constant power loads that start at 18 V, with resistor tolerance and gate
     supply delay. 15 W must start from 42 V up, and nothing above the drop
     limit may ever be switched on. */
  int starts=0,rejected=0;
  for(int v=36;v<=58;v+=2) for(int w=0;w<=60;w+=5) for(int c=1;c<=4;c++)
  for(int gd=20;gd<=150;gd+=65) for(int tol=-1;tol<=1;tol++) {
    double r=7.87*(1+.05*tol),cap=1.175e-3*c,vo=0,vb=v; bool q=false; struct pc s={0};
    struct pc_output o=pc_step(&s,(struct pc_input){.pack_mv=v*1000u,.drop_mv=v*1000u,.valid=true,.permit=true});
    for(unsigned t=1;t<860 && s.stage!=RUN && s.stage!=LOCKED;t++){
      for(int k=0;k<20;k++){ double i=o.pre7 && t>2u+(unsigned)gd ? (vb-vo)/r : 0;
        vo+=(i-(vo>18 ? w/vo : 0))/cap*5e-5; if(vo<0) vo=0; }
      struct pc_input i={.ms=t,.pack_mv=v*1000u,.gate_mv=o.gate18?v*1000u:0,
        .drop_mv=(uint32_t)lround(1000*(vb-vo)),.valid=true,.permit=true,.request=true,.latched=q};
      o=pc_step(&s,i);
      if(o.set6){ assert(i.drop_mv<=PC_DROP_MAX+PC_DROP_HYST); q=true; }
    }
    if(s.stage==RUN) starts++; else rejected++;
    if(w<=15 && v>=42) assert(s.stage==RUN);
    if(w>=35) assert(s.stage==LOCKED);
  }
  printf("PASS loaded starts: 0..15 W always from 42 V, >=35 W never (%d started, %d refused)\n",starts,rejected);
  /* Resistor energy: shorts at every pack voltage and a hard partial short stop
     below the SMW3 curve, P(t)=560 W*(t/10 ms)^-0.82. 6.8 mF starts only with
     fresh samples and no load tolerance, 4.7 mF is the design value. */
  for(int v=36;v<=58;v+=2) for(int part=0;part<=60;part+=10){
    struct pc s={0}; unsigned on=0; double e=0,p=pow(v*(1-part/100.)/7.87,2)*3.9;
    pc_step(&s,(struct pc_input){.pack_mv=v*1000u,.drop_mv=v*1000u,.valid=true,.permit=true});
    for(unsigned t=1;t<860;t++){
      struct pc_output o=pc_step(&s,(struct pc_input){.ms=t,.pack_mv=v*1000u,.gate_mv=v*1000u,
        .drop_mv=(uint32_t)(on>5?v*10*(100-part):v*1000),.valid=true,.permit=true,.request=true});
      if(o.pre7){ on++; e+=p*1e-3; } assert(!o.set6); }
    assert(s.stage==LOCKED && on<560);
    assert(p<=560*pow(on/10.,-.82)*1.05);
  }
  for(int c=0;c<2;c++){
    struct pc s={0}; bool q=false; double vo=0,cap=c?12e-3:6.8e-3; struct pc_output o={0};
    pc_step(&s,(struct pc_input){.pack_mv=58800,.drop_mv=58800,.valid=true,.permit=true});
    for(unsigned t=1;t<860;t++){ if(o.pre7) vo+=(58.8-vo)/7.87/cap*1e-3;
      o=pc_step(&s,(struct pc_input){.ms=t,.pack_mv=58800,.gate_mv=58800,.drop_mv=(uint32_t)((58.8-vo)*1000),
        .valid=true,.permit=true,.request=true,.latched=q}); if(o.set6) q=true; }
    assert(s.stage==(c?LOCKED:RUN));
  }
  puts("PASS resistor energy: shorts and 12 mF stop inside the pulse curve, 6.8 mF starts with fresh samples");
  /* A short with late ticks. One gap of 2..10 ms anywhere in the ramp never
     lets one resistor take more than the curve allows, 6.97 J in 32 ms. */
  double worst=0;
  for(unsigned gap=1;gap<=10;gap++) for(unsigned at=1;at<=40;at++){
    struct pc s={0}; double e=0,p=pow(58.8/7.87,2)*3.9; unsigned on=0,ramp=0; bool pre=false;
    pc_step(&s,(struct pc_input){.pack_mv=58800,.drop_mv=58800,.valid=true,.permit=true});
    for(unsigned t=1;t<700;){
      struct pc_output o=pc_step(&s,(struct pc_input){.ms=t,.pack_mv=58800,.gate_mv=58800,.drop_mv=58800,
        .valid=true,.permit=true,.request=true});
      assert(!o.set6);
      if(o.pre7 && !ramp) ramp=t;
      pre=o.pre7;
      unsigned step=ramp && t-ramp==at ? gap : 1;
      if(pre){ e+=p*step*1e-3; on+=step; }
      t+=step;
    }
    assert(s.stage==LOCKED && on<=30 && e<=6.6);
    if(e>worst) worst=e;
  }
  /* The early check must not refuse a real load: 0.5 to 6.8 mF, 15 W, 42 to 58.8 V, fresh samples. */
  for(int v=42;v<=58;v+=4) for(double cap=.5e-3;cap<7e-3;cap+=.7e-3){
    struct pc s={0}; bool q=false; double vo=0; struct pc_output o={0};
    pc_step(&s,(struct pc_input){.pack_mv=v*1000u,.drop_mv=v*1000u,.valid=true,.permit=true});
    for(unsigned t=1;t<860;t++){ if(o.pre7) for(int k=0;k<10;k++) vo+=((v-vo)/7.87-(vo>18?15/vo:0))/cap*1e-4;
      o=pc_step(&s,(struct pc_input){.ms=t,.pack_mv=v*1000u,.gate_mv=v*1000u,.drop_mv=(uint32_t)((v-vo)*1000),
        .valid=true,.permit=true,.request=true,.latched=q}); if(o.set6) q=true; }
    assert(s.stage==RUN);
  }
  printf("PASS shorted output: off after 20 ms, at most %.2f J per resistor with one gap of up to 10 ms, 0.5 to 6.8 mF with 15 W still start\n",worst);
  /* Samples up to 4 ms old make the energy count run ahead. 4.7 mF with 15 W
     has to start all the same, resistors +-5 %, 42 to 58.8 V. */
  double most=0; int cases=0;
  for(int v=420;v<=588;v+=24) for(int tol=-1;tol<=1;tol++) for(int age=0;age<=4;age++){
    double V=v/10.,r=7.8*(1+.05*tol)+.07,vo=0,old[8]; bool q=false; struct pc s={0}; struct pc_output o={0};
    for(int k=0;k<8;k++) old[k]=V;
    pc_step(&s,(struct pc_input){.pack_mv=v*100u,.drop_mv=v*100u,.valid=true,.permit=true});
    for(unsigned t=1;t<860;t++){
      if(o.pre7 && !q) for(int k=0;k<10;k++) vo+=((V-vo)/r-(vo>18?15/vo:0))/4.7e-3*1e-4;
      if(q) vo=V;
      for(int k=7;k;k--) old[k]=old[k-1];
      old[0]=V-vo;
      if(t%2) continue;
      o=pc_step(&s,(struct pc_input){.ms=t,.pack_mv=v*100u,.gate_mv=v*100u,.drop_mv=(uint32_t)(old[age]*1000),
        .valid=true,.permit=true,.request=true,.latched=q});
      if(o.set6) q=true;
      if(s.energy>most) most=s.energy;
    }
    assert(s.stage==RUN); cases++;
  }
  printf("PASS 4.7 mF with 15 W starts with samples up to 4 ms old and resistors +-5 %%: %d cases, energy count at most %.2f J of 6.5 J\n",cases,most/1e6);
  /* Nothing at the output, the drop collapses at once. Asked for by the charge
     port this is a start, by key it locks as before. A drop that never moves
     locks in both cases. */
  for(int bare=0;bare<2;bare++) for(int stuck=0;stuck<2;stuck++){
    struct pc s={0}; bool q=false, on=false; unsigned set=0;
    for(unsigned t=0;t<700;t+=2){
      struct pc_output o=pc_step(&s,(struct pc_input){.ms=t,.pack_mv=52000,.gate_mv=t>60?52000:0,
        .drop_mv=on && !stuck?300:52000,.valid=true,.permit=true,.request=t>=2,.latched=q,.dock=bare,.proof=true});
      on=o.pre7; if(o.set6){ set++; q=true; } }
    assert(bare && !stuck ? s.stage==RUN && set==1 : s.stage==LOCKED && !set);
  }
  puts("PASS start without an aircraft: accepted for the charge port, locked for the key");
  /* A blind tick right after SET follows the latch feedback. */
  for(int q=0;q<2;q++) for(int gap=0;gap<2;gap++){
    struct pc s={.stage=CONFIRM,.prior=100,.entered=99,.ramp_start=50,.baseline=52000};
    pc_step(&s,(struct pc_input){.ms=gap?130u:102u,.pack_mv=52000,.gate_mv=52000,.drop_mv=0,
      .valid=gap,.permit=true,.request=true,.latched=q});
    assert(s.stage==(q?RUN:LOCKED));
  }
  puts("PASS late tick or missing sample: retry before SET, latch feedback after SET");
}
