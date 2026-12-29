/* Longshot Rev 46. microSD log: one CSV file per power cycle, /LSnnnnn.CSV.
 * Formatting and scheduling only, the caller owns the file system. */
#ifndef LONGSHOT_SD_LOG_H
#define LONGSHOT_SD_LOG_H
#include <stdio.h>
#include "supervisor.h"
enum { LS_LOG_FAST_MS=200, LS_LOG_SLOW_MS=10000, LS_LOG_SYNC_MS=2000,
       LS_LOG_LINE=320, LS_LOG_MAX_BYTES=64*1024*1024 };
#define LS_LOG_HEADER "ms,level,alarms,main,aux,amps,volts,soc,c1,c2,c3,c4,c5," \
    "c6,c7,c8,c9,c10,c11,c12,c13,c14,t1,t2,t3,t4,fet,chg,drop_mv,gate_mv,stage,boot,rev,wdt\n"
struct ls_log_row {
    const struct ls_meas *m;
    const struct ls_alarm *a;
    float soc;
    bool aux_on;
    unsigned drop_mv,gate_mv,stage;
    int boot;                   /* esp_reset_reason(): 1 power on, 4 panic, 6 task watchdog, 9 brownout */
    unsigned watched;           /* the watchdog has ls_fast 1, ls_super 2, ls_button 4 */
};
/* 5 rows per second while power flows or an alarm is up, else one per 10 s. */
static inline uint32_t ls_log_period(const struct ls_log_row *r)
{
    return r->m->main_on || r->aux_on || r->a->level!=LS_OK ||
           fabsf(r->m->amps)>1 ? LS_LOG_FAST_MS : LS_LOG_SLOW_MS;
}
static inline int ls_log_num(char *p,size_t n,float v,int digits)
{
    /* an empty field for a missing value, never "nan" */
    return isfinite(v) ? snprintf(p,n,",%.*f",digits,(double)v) : snprintf(p,n,",");
}
/* Returns the length, 0 if the line did not fit. */
static inline size_t ls_log_format(char *p,size_t n,const struct ls_log_row *r)
{
    size_t u=0; int k; float sum=0;
    for(int i=0;i<LS_CELLS;i++) sum+=r->m->cell[i];
    if(!r->m->fresh) sum=NAN;
#define LS_PUT(x) do{ if(u>=n) return 0; k=(x); if(k<0 || (size_t)k>=n-u) return 0; u+=(size_t)k; }while(0)
    LS_PUT(snprintf(p,n,"%lu,%d,%u,%d,%d",(unsigned long)r->m->ms,(int)r->a->level,
                    (unsigned)r->a->active,r->m->main_on,r->aux_on));
    LS_PUT(ls_log_num(p+u,n-u,r->m->fresh?r->m->amps:NAN,1));
    LS_PUT(ls_log_num(p+u,n-u,sum,2));
    LS_PUT(ls_log_num(p+u,n-u,r->soc>=0?r->soc:NAN,3));
    for(int i=0;i<LS_CELLS;i++) LS_PUT(ls_log_num(p+u,n-u,r->m->fresh?r->m->cell[i]:NAN,3));
    for(int i=0;i<LS_TEMPS;i++) LS_PUT(ls_log_num(p+u,n-u,r->m->temp[i],1));
    LS_PUT(ls_log_num(p+u,n-u,r->m->fet.main.status==LS_NTC_OK?r->m->fet.main.board_c:NAN,1));
    LS_PUT(ls_log_num(p+u,n-u,r->m->fet.charge.status==LS_NTC_OK?r->m->fet.charge.board_c:NAN,1));
    LS_PUT(snprintf(p+u,n-u,",%u,%u,%u,%d," LS_REV ",%u\n",r->drop_mv,r->gate_mv,r->stage,r->boot,r->watched));
#undef LS_PUT
    return u;
}
#endif
