// Rev33: fixed step reduced-order switch models. Time in seconds, SI values.
// Gate supply: one conducting branch. Output capacitance after diode separated.
// Below UVLO no driver output model. Hysteresis edges are fixed, no proprietary compensation.
#include <stdio.h>
#include <math.h>
#define MAX(a,b) ((a)>(b)?(a):(b))
#define MIN(a,b) ((a)<(b)?(a):(b))
void gate(double vin,double cf,double derate,double esr,double L,double delay,double dt,double ref,int record){
 double u=0,v=0,w=0,i=0,fb=0,in=0,init=0;
 int on=0,timer=-1; double ip=0,ipe=0,vmin=99,vmax=0,vt=0,vs=0,irms=0,t10=-1,t87=-1,ts=0,k20=0,k100=0,peakstart=0;int pulses=0,clamps=0;
 int N=lround(.32/dt); double co=14.1e-6*derate,cb=9.7e-6*derate;
 for(int k=0;k<N;k++){
  double t=k*dt;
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
  if(in<4 || t<.00008){on=0;timer=-1;}
  if(i>=2.5&&on){on=0;timer=-1;clamps++;}
  double sw=on?(in-.5*i):(-.55);
  in+=dt*((vin-in)/10.-on*i)/4.5e-6;
  i=MAX(0.,i+dt*(sw-vo-.244*i)/L);
  w+=dt*(fb/10000.-w/590000.)/cf;
  u+=dt*io/co;v=MAX(0.,v+dt*(d-load)/cb);
  if(v>=10&&t10<0)t10=t;if(v>=8.7&&t87<0)t87=t;
  if(k==lround(.020/dt))k20=v;if(k==lround(.100/dt))k100=v;
  if(t>.29){vmin=MIN(vmin,v);vmax=MAX(vmax,v);vt+=v*dt;vs+=vo*dt;irms+=i*i*dt;ts+=dt;ipe=MAX(ipe,i);}
  ip=MAX(i,ip);if(t<.001)peakstart=MAX(i,peakstart);
  if(record && k%lround(.0001/dt)==0)printf("%.5f,%.5f,%.5f,%.5f\n",vin,t*1e3,vo,v);
 }
 fprintf(stderr,"%.1f,%.1f,%.2f,%.1f,%.2f,%.1f,%.1f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.4f,%.4f,%.4f,%.4f,%.4f,%d,%d\n",vin,cf*1e9,derate,esr*1e3,L*1e6,delay*1e9,dt*1e9,ref,k20,k100,t87*1000,t10*1000,vmin,vt/ts,vmax,ip,ipe,sqrt(irms/ts),vs/ts,peakstart,pulses,clamps);
}
void buck(FILE *out,double vin,double co,double L,double dt){
 double i=.10,u=5,x=0,y=3.8,peak=0,vlow=99,vhigh=0,mean=0,ms=0,ts=0,lo=9,hi=0,ip=0;int on=0,count=0,off=0;
 int N=lround(.003/dt);
 for(int k=0;k<N;k++){
  double t=k*dt;
  double load=.10+.75*MIN(1.,MAX(0.,(t-.001)/3e-6))-.75*MIN(1.,MAX(0.,(t-.002)/3e-6));
  double v=u+.005*(i-load);double fb=v+x-y;
  if(!on && !off && fb<1.2 && i<1.20){on=lround(41.2e3/(2.5e9*vin*dt));if(t>.0015&&t<.002)count++;}
  double sw=on?vin-.5*i:(i>0?-.3*i:v);
  double b=fb/49900.-(v-fb)/158000.;
  x+=dt*((sw-v-x)/226000.-b)/3.3e-9;y+=dt*b/56e-12;
  u+=dt*(i-load)/co;
  i=MAX(0.,i+dt*(sw-v-.2*i)/L);
  if(i>1.5&&on)on=1;
  if(on){if(--on==0)off=lround(150e-9/dt);}else if(off)off--;
  if(t>.0009){vlow=MIN(vlow,v);vhigh=MAX(vhigh,v);peak=MAX(i,peak);}
  if(t>.0015&&t<.002){mean+=v*dt;ms+=i*i*dt;ts+=dt;hi=MAX(hi,v);lo=MIN(lo,v);ip=MAX(ip,i);}
 }
 fprintf(out,"%.1f,%.1f,%.1f,%.1f,%.5f,%.5f,%.5f,%.5f,%.5f,%.5f,%.5f,%.3f\n",vin,co*1e6,L*1e6,dt*1e9,vlow,vhigh,mean/ts,(hi-lo)*1000,peak,ip,sqrt(ms/ts),count/ts/1000.);
}
int main(){
 FILE *out=fopen("buck.csv","w");
 fprintf(out,"Vin,Ceff_uF,L_uH,dt_ns,Vmin_step,Vmax_step,Vmean_850mA,ripple_mV,peak_A,peak850_A,rms850_A,kHz\n");
 fprintf(stderr,"Vin,Cff_nF,Cout_fraction,ESR_mohm,L_uH,delay_ns,dt_ns,FB_V,Vbus20ms,Vbus100ms,t8.7_ms,t10_ms,min_V,mean_V,max_V,peak_A,peak_late_A,rms_late_A,mean_preOR_V,peak1ms_A,pulses_30ms,limit_count\n");
 puts("Vin,t_ms,Vout,Vbus");
 for(int j=0;j<3;j++){
  double vin=(double[]){42.,50.4,58.8}[j];
  for(int k=0;k<3;k++)for(int l=0;l<2;l++)for(int m=0;m<2;m++)buck(out,vin,(double[]){15e-6,25e-6,44e-6}[k],l?37.6e-6:47e-6,m?1e-9:2e-9);
  gate(vin,100e-9,1,.005,33e-6,100e-9,1e-8,.2,1);
  gate(vin,100e-9,1,.005,33e-6,100e-9,5e-9,.2,0);
  gate(vin,100e-9,.5,.005,33e-6,100e-9,1e-8,.2,0);
  gate(vin,75e-9,.5,.02,26.4e-6,50e-9,1e-8,.206,0);
  gate(vin,110e-9,.8,.003,26.4e-6,100e-9,1e-8,.194,0);
  gate(vin,100e-9,1,.10,33e-6,100e-9,1e-8,.2,0);
  gate(vin,100e-9,1,.005,33e-6,0,1e-8,.2,0);
 }
 fclose(out);return 0;
}
