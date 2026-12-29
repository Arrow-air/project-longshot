/* Largest constant-power load that still starts, for the packaged
 * precharge.h. The load draws P/V above 18 V. R529 and R530 in series plus
 * 70 mohm, +/-5 %. Gate delay counts from GPIO18. */
#include <math.h>
#include <stdio.h>
#include "precharge.h"
static int run(double V,double C,double P,int d,double R,double *step)
{
    struct pc s={0}; struct pc_output o={0}; double v=0; bool q=false;
    pc_step(&s,(struct pc_input){.pack_mv=V*1000,.drop_mv=V*1000,.valid=true,.permit=true});
    for(int t=1;t<900;t++){
        for(int k=0;k<100;k++){ double i=o.pre7 && t>d ? (V-v)/R : 0;
            v+=(i-(P>0 && v>18 ? P/v : 0))/C*1e-5; if(v<0) v=0; }
        o=pc_step(&s,(struct pc_input){.ms=t,.pack_mv=V*1000,.gate_mv=o.gate18?V*1000:0,
            .drop_mv=(V-v)*1000,.valid=true,.permit=true,.request=true,.latched=q});
        if(o.set6 && !q){ q=true; *step=V-v; }
        if(s.stage==RUN) return t;
        if(s.stage==LOCKED) return -1;
    }
    return -1;
}
int main(void)
{
    puts("pack_V,C_mF,gate_delay_ms,R_ohm,max_load_W,switch_step_V,start_ms");
    static const double Vs[]={58.8,50.4,42,36},Cs[]={1,2.2,4.7,8},Rs[]={7.87*.95,7.87,7.87*1.05};
    static const int ds[]={40,100,150};
    for(int a=0;a<4;a++) for(int c=0;c<4;c++) for(int g=0;g<3;g++) for(int r=0;r<3;r++){
        double best=-1,step=0,st=0; int ms=0;
        for(double P=0;P<=40;P+=.5){ int x=run(Vs[a],Cs[c]*1e-3,P,ds[g],Rs[r],&st); if(x<0) break; best=P; step=st; ms=x; }
        printf("%.1f,%.1f,%d,%.2f,%.1f,%.2f,%d\n",Vs[a],Cs[c],ds[g],Rs[r],best,step,ms);
    }
}
