// Rev33: fixed step reduced-order switch models. Time in seconds, SI values.
// Gate supply: one conducting branch. Output capacitance after diode separated.
// Below UVLO no driver output model. Hysteresis edges are fixed, no proprietary compensation.
#include <stdio.h>
#include <math.h>
#define MAX(a,b) ((a)>(b)?(a):(b))
#define MIN(a,b) ((a)<(b)?(a):(b))
void gate(int branches, double ramp, double ilim, double vin,double cf,double derate,double esr,double L,double delay,double dt,double ref,int record){
 double en=0; double u=0,v=0,w=0,i=0,fb=0,in=0,init=0;
 int on=0,timer=-1; double ip=0,ipe=0,vmin=99,vmax=0,vt=0,vs=0,irms=0,t10=-1,t87=-1,ts=0,k20=0,k100=0,peakstart=0;int pulses=0,clamps=0;
 int N=lround(.32/dt); double co=14.1e-6*derate,cb=9.7e-6*derate;
 for(int k=0;k<N;k++){
  double t=k*dt;
  double supply=vin*MIN(1.,t/ramp);
  en+=dt*((supply-en)/140000.-en/10000.)/100e-9;
  double led=MAX(0.,(u-2.)/1800.);
  double load=v<1.?0.003*v:.003;
  if(v>8.7)load+=v/10020.;
  if(t>.24)load+=.013;
  double d=MAX(0.,(u+esr*(i-led)-v-.30)/(.16+esr));
  double io=i-led-d;double vo=u+esr*io;
  fb=vo-w;
  if(timer<0 && ((on && fb>=ref+.015)||(!on && fb<=ref-.015)))timer=lround(delay/dt);
  if(timer==0){on=!on;timer=-1;if(on&&t>.29)pulses++;}
  else if(timer>0)timer--;
  if(in<4 || en<1.55){on=0;timer=-1;}
  if(i>=ilim&&on){on=0;timer=-1;clamps++;}
  double sw=on?(in-.5*i):(-.55);
  in+=dt*((supply-in)/10.-on*i)/4.5e-6;
  i=MAX(0.,i+dt*(sw-vo-.244*i)/L);
  w+=dt*(fb/10000.-w/590000.)/cf;
  u+=dt*io/co;v=MAX(0.,v+dt*(d*branches-load)/cb);
  if(v>=10&&t10<0)t10=t;if(v>=8.7&&t87<0)t87=t;
  if(k==lround(.020/dt))k20=v;if(k==lround(.100/dt))k100=v;
  if(t>.29){vmin=MIN(vmin,v);vmax=MAX(vmax,v);vt+=v*dt;vs+=vo*dt;irms+=i*i*dt;ts+=dt;ipe=MAX(ipe,i);}
  ip=MAX(i,ip);if(t<.001)peakstart=MAX(i,peakstart);
  if(record && k%lround(.0001/dt)==0)printf("%.5f,%.5f,%.5f,%.5f\n",vin,t*1e3,vo,v);
 }
 fprintf(stdout,"%d,%.4f,%.2f,",branches,ramp*1e3,ilim);fprintf(stdout,"%.1f,%.1f,%.2f,%.1f,%.2f,%.1f,%.1f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.4f,%.4f,%.4f,%.4f,%.4f,%d,%d\n",vin,cf*1e9,derate,esr*1e3,L*1e6,delay*1e9,dt*1e9,ref,k20,k100,t87*1000,t10*1000,vmin,vt/ts,vmax,ip,ipe,sqrt(irms/ts),vs/ts,peakstart,pulses,clamps);
}
int main(){puts("branches,ramp_ms,currentLimit_A,Vin,Cff_nF,Cout_fraction,ESR_mohm,L_uH,delay_ns,dt_ns,FB_V,Vbus20ms,Vbus100ms,t8.7_ms,t10_ms,min_V,mean_V,max_V,peak_A,peak_late_A,rms_late_A,mean_preOR_V,peak1ms_A,pulses_30ms,limit_count");

 for(int j=0;j<3;j++)for(int n=1;n<3;n++)for(int i=0;i<2;i++)for(int k=0;k<2;k++){
 double vin=(double[]){42.,50.4,58.8}[j];
 gate(n,i?.005:.0001,k?1.7:2.5,vin,100e-9,1,.005,33e-6,100e-9,1e-8,.2,0);
 }
}
