#include <stdio.h>
#include <math.h>
#include "precharge.h"
int main(void){
 fprintf(stderr,"ms,drop_V,latch_in,gate18,pre7,set6,stage,seen_mid,good\n");
 puts("C_mF,gate_ready_ms,request_ms,SET_ms,locked_ms,drop_V,last_phase");
 double caps[]={2.2,4.7,5.6,6.8,10};
 for(int a=0;a<5;a++)for(int ready=20;ready<=150;ready++){
 struct pc s={0};int armed=-1,locked=-1,latch=0,start=-1; double drop=58.8;
 for(int k=-2;k<550;k++){
 struct pc_input i={.ms=k+2,.pack_mv=58800,.gate_mv=k>=2?58800:0,.drop_mv=lround(drop*1000),.valid=1,.permit=1,.request=k>=0,.latched=latch};
 struct pc_output out=pc_step(&s,i);
 if(a==1 && ready==60) fprintf(stderr,"%d,%.6f,%d,%d,%d,%d,%d,%d,%u\n",k,drop,latch,out.gate18,out.pre7,out.set6,s.stage,s.progress,s.good);
 if(out.pre7 && start<0) start=k;
 if(out.set6 && armed<0){armed=k;latch=1;}
 if(s.stage==LOCKED){locked=k;break;}
 if(s.stage==RUN)break;
 if(out.pre7&&k>=ready) drop*=exp(-1./((16.5+.0702)*caps[a]));
 }
 printf("%.1f,%d,%d,%d,%d,%.5f,%d\n",caps[a],ready,start,armed,locked,drop,s.stage);
 }
}
