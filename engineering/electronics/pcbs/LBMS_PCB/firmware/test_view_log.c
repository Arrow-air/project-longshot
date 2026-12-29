#include "panel_view.h"
#include "sd_log.h"
#include <assert.h>
#include <stdlib.h>
static uint8_t f[EPD_BYTES]; static char seq[256]; static size_t bytes; static bool stuck;
static bool snd(void *a,uint8_t c,const uint8_t *d,size_t n){ (void)a;(void)d; char t[8]; snprintf(t,8,"%02X ",c); strcat(seq,t); bytes+=n; return true; }
static void rst(void *a,bool low){ (void)a; strcat(seq,low?"r ":"R "); }
static bool idle(void *a,uint32_t t){ (void)a;(void)t; strcat(seq,"b "); return !stuck; }
static void slp(void *a,uint32_t t){ (void)a;(void)t; }
static void save(const char *dir,const char *name)
{
    if(!dir) return;
    char p[256]; snprintf(p,256,"%s/%s.pbm",dir,name); FILE *o=fopen(p,"wb"); assert(o);
    fprintf(o,"P4\n200 200\n"); for(int i=0;i<EPD_BYTES;i++) fputc(f[i]^0xFF,o);
    fclose(o);
}
int main(int argc,char **argv)
{
    const char *dir=argc>1?argv[1]:NULL;
    struct ls_view v={.soc=.87f,.volts=55.3f,.amps=42,.vmin=3.94f,.vmax=3.96f,.tmax=31,.main_on=true};
    ls_draw(f,&v); save(dir,"on");
    int black=0; for(int i=0;i<EPD_BYTES;i++) black+=__builtin_popcount(f[i]^0xFFu); assert(black>3000 && black<20000);
    struct ls_view c=v; c.main_on=false; c.charging=true; c.amps=-30; c.soc=.46f; c.volts=52.1f; c.vmin=3.71f; c.vmax=3.73f; ls_draw(f,&c); save(dir,"charging");
    struct ls_view cb=c; cb.main_on=true; ls_draw(f,&cb); save(dir,"charging_on");
    struct ls_view a=v; a.level=LS_LAND; a.alarms=LS_A_CELL_LOW|LS_A_CELL_EMPTY; a.soc=.04f; a.volts=43.1f; a.vmin=3.04f; a.vmax=3.12f; a.amps=96; a.tmax=52; ls_draw(f,&a); save(dir,"land");
    assert(!strcmp(ls_alarm_text(a.alarms),"CELL EMPTY"));
    struct ls_view u={.soc=-1,.tmax=NAN,.level=LS_WARN,.alarms=LS_A_NO_DATA}; ls_draw(f,&u); save(dir,"nodata");
    /* the monitor image shows it in the header and nowhere else */
    static uint8_t g[EPD_BYTES]; ls_draw(f,&v); memcpy(g,f,sizeof g); ls_draw_monitor(f,7); save(dir,"monitor");
    assert(!memcmp(f+36*25,g+36*25,sizeof g-36*25) && memcmp(f,g,36*25) && ls_text_w("MONITOR BUILD",2)<=EPD_W && ls_text_w("REV " LS_REV " WDT 3/3",2)<=EPD_W);
    /* every text fits the panel */
    for(unsigned b=0;b<15;b++) assert(ls_text_w(ls_alarm_text((uint16_t)(1u<<b)),2)<=EPD_W && ls_text_w(ls_alarm_text((uint16_t)(1u<<b)),2)>0);
    puts("PASS display pictures: output on, charging, landing alarm, missing data, monitor header; all alarm texts fit");
    struct epd_io io={NULL,snd,rst,idle,slp};
    assert(epd_show(&io,f));
    assert(!strcmp(seq,"R r R b 12 b 01 3C 18 11 44 45 4E 4F 26 4E 4F 24 22 20 b 10 "));
    assert(bytes==2*EPD_BYTES+3+1+1+1+2+4+2*3+1+1);
    stuck=true; assert(!epd_show(&io,f)); puts("PASS SSD1681 command order and BUSY timeout");
    assert(ls_led_bar(1)==15 && ls_led_bar(.6f)==7 && ls_led_bar(.3f)==3 && ls_led_bar(.05f)==1 && ls_led_bar(-1)==9);
    struct ls_view w=v; assert(!ls_view_due(&v,&w,4000,true) && ls_view_due(&v,&w,6000,true) && !ls_view_due(&v,&w,600000,false));
    w.soc=.80f; assert(!ls_view_due(&v,&w,200000,false) && ls_view_due(&v,&w,300000,false));
    w=v; w.level=LS_LAND; assert(ls_view_due(&v,&w,6000,false)); assert(ls_view_due(&v,&v,86400000u,false));
    puts("PASS LED bar and refresh limits");
    struct ls_meas m={.ms=4294967295u,.fresh=true,.amps=-123.4f,.main_on=true};
    for(int i=0;i<LS_CELLS;i++) m.cell[i]=4.199f;
    for(int i=0;i<LS_TEMPS;i++) m.temp[i]=-12.3f;
    m.temp[2]=NAN; m.fet.main=(struct ls_ntc){LS_NTC_OK,0,101.5f};
    struct ls_alarm al={.active=0x1FFF,.level=LS_LAND}; struct ls_log_row r={&m,&al,.5f,true,58800,58800,7,6,7};
    char line[LS_LOG_LINE]; size_t n=ls_log_format(line,sizeof line,&r); assert(n>0 && n<LS_LOG_LINE-20 && line[n-1]=='\n');
    int k=0,h=0; for(size_t i=0;i<n;i++) k+=line[i]==','; for(const char *q=LS_LOG_HEADER;*q;q++) h+=*q==',';
    assert(k==33 && h==33 && !strstr(line,"nan")); assert(!ls_log_format(line,40,&r));
    m.fresh=false; assert(ls_log_format(line,sizeof line,&r) && strstr(line,",,,,"));
    assert(ls_log_period(&r)==LS_LOG_FAST_MS); struct ls_alarm q={0}; m.main_on=false; m.amps=0; r.a=&q; r.aux_on=false; assert(ls_log_period(&r)==LS_LOG_SLOW_MS);
    puts("PASS log line: 34 columns, missing values stay empty, rate follows activity");
}
