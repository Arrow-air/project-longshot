/* Longshot Rev 46. Picture for the 200x200 front display, drawn into a
 * 5000 byte buffer (25 bytes per row, MSB left, 1 = white). Pure C11. */
#ifndef LONGSHOT_PANEL_VIEW_H
#define LONGSHOT_PANEL_VIEW_H
#include <stdio.h>
#include "epd_ssd1681.h"
#include "supervisor.h"

/* Quarter turns clockwise. Set it on the first article, once the bonded panel
 * shows which edge is up. */
#ifndef LS_VIEW_TURNS
#define LS_VIEW_TURNS 0
#endif
struct ls_view {
    float soc, volts, amps, vmin, vmax, tmax;
    bool main_on, charging, starting, locked;
    enum ls_level level;
    uint16_t alarms;
};
static const uint8_t ls_font[59][7]={
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00}, /*   */
    {0x0E,0x11,0x01,0x02,0x04,0x00,0x04}, /* - */
    {0x0E,0x11,0x01,0x02,0x04,0x00,0x04}, /* - */
    {0x0E,0x11,0x01,0x02,0x04,0x00,0x04}, /* - */
    {0x0E,0x11,0x01,0x02,0x04,0x00,0x04}, /* - */
    {0x18,0x19,0x02,0x04,0x08,0x13,0x03}, /* % */
    {0x0E,0x11,0x01,0x02,0x04,0x00,0x04}, /* - */
    {0x0E,0x11,0x01,0x02,0x04,0x00,0x04}, /* - */
    {0x0E,0x11,0x01,0x02,0x04,0x00,0x04}, /* - */
    {0x0E,0x11,0x01,0x02,0x04,0x00,0x04}, /* - */
    {0x0E,0x11,0x01,0x02,0x04,0x00,0x04}, /* - */
    {0x00,0x04,0x04,0x1F,0x04,0x04,0x00}, /* + */
    {0x0E,0x11,0x01,0x02,0x04,0x00,0x04}, /* - */
    {0x00,0x00,0x00,0x1F,0x00,0x00,0x00}, /* - */
    {0x00,0x00,0x00,0x00,0x00,0x0C,0x0C}, /* . */
    {0x00,0x01,0x02,0x04,0x08,0x10,0x00}, /* / */
    {0x0E,0x11,0x13,0x15,0x19,0x11,0x0E}, /* 0 */
    {0x04,0x0C,0x04,0x04,0x04,0x04,0x0E}, /* 1 */
    {0x0E,0x11,0x01,0x02,0x04,0x08,0x1F}, /* 2 */
    {0x1F,0x02,0x04,0x02,0x01,0x11,0x0E}, /* 3 */
    {0x02,0x06,0x0A,0x12,0x1F,0x02,0x02}, /* 4 */
    {0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E}, /* 5 */
    {0x06,0x08,0x10,0x1E,0x11,0x11,0x0E}, /* 6 */
    {0x1F,0x01,0x02,0x04,0x08,0x08,0x08}, /* 7 */
    {0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E}, /* 8 */
    {0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C}, /* 9 */
    {0x00,0x0C,0x0C,0x00,0x0C,0x0C,0x00}, /* : */
    {0x0E,0x11,0x01,0x02,0x04,0x00,0x04}, /* - */
    {0x0E,0x11,0x01,0x02,0x04,0x00,0x04}, /* - */
    {0x0E,0x11,0x01,0x02,0x04,0x00,0x04}, /* - */
    {0x0E,0x11,0x01,0x02,0x04,0x00,0x04}, /* - */
    {0x0E,0x11,0x01,0x02,0x04,0x00,0x04}, /* ? */
    {0x0E,0x11,0x01,0x02,0x04,0x00,0x04}, /* - */
    {0x0E,0x11,0x11,0x1F,0x11,0x11,0x11}, /* A */
    {0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E}, /* B */
    {0x0E,0x11,0x10,0x10,0x10,0x11,0x0E}, /* C */
    {0x1C,0x12,0x11,0x11,0x11,0x12,0x1C}, /* D */
    {0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F}, /* E */
    {0x1F,0x10,0x10,0x1E,0x10,0x10,0x10}, /* F */
    {0x0E,0x11,0x10,0x17,0x11,0x11,0x0F}, /* G */
    {0x11,0x11,0x11,0x1F,0x11,0x11,0x11}, /* H */
    {0x0E,0x04,0x04,0x04,0x04,0x04,0x0E}, /* I */
    {0x07,0x02,0x02,0x02,0x02,0x12,0x0C}, /* J */
    {0x11,0x12,0x14,0x18,0x14,0x12,0x11}, /* K */
    {0x10,0x10,0x10,0x10,0x10,0x10,0x1F}, /* L */
    {0x11,0x1B,0x15,0x15,0x11,0x11,0x11}, /* M */
    {0x11,0x11,0x19,0x15,0x13,0x11,0x11}, /* N */
    {0x0E,0x11,0x11,0x11,0x11,0x11,0x0E}, /* O */
    {0x1E,0x11,0x11,0x1E,0x10,0x10,0x10}, /* P */
    {0x0E,0x11,0x11,0x11,0x15,0x12,0x0D}, /* Q */
    {0x1E,0x11,0x11,0x1E,0x14,0x12,0x11}, /* R */
    {0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E}, /* S */
    {0x1F,0x04,0x04,0x04,0x04,0x04,0x04}, /* T */
    {0x11,0x11,0x11,0x11,0x11,0x11,0x0E}, /* U */
    {0x11,0x11,0x11,0x11,0x11,0x0A,0x04}, /* V */
    {0x11,0x11,0x11,0x15,0x15,0x15,0x0A}, /* W */
    {0x11,0x11,0x0A,0x04,0x0A,0x11,0x11}, /* X */
    {0x11,0x11,0x11,0x0A,0x04,0x04,0x04}, /* Y */
    {0x1F,0x01,0x02,0x04,0x08,0x10,0x1F}, /* Z */
};
static inline void ls_px(uint8_t *f,int x,int y,bool black)
{
    if(x<0 || y<0 || x>=EPD_W || y>=EPD_H) return;
    for(int k=0;k<(LS_VIEW_TURNS & 3);k++){ int t=x; x=EPD_W-1-y; y=t; }
    uint8_t b=(uint8_t)(0x80>>(x&7));
    if(black) f[y*25+x/8]&=(uint8_t)~b; else f[y*25+x/8]|=b;
}
static inline void ls_box(uint8_t *f,int x,int y,int w,int h,bool black)
{ for(int j=0;j<h;j++) for(int i=0;i<w;i++) ls_px(f,x+i,y+j,black); }
static inline int ls_text_w(const char *s,int k)
{ int n=(int)strlen(s); return n ? n*6*k-k : 0; }
static inline void ls_text(uint8_t *f,int x,int y,int k,const char *s,bool black)
{
    for(;*s;s++,x+=6*k){
        unsigned c=(unsigned char)*s; if(c<32 || c>90) c='?';
        for(int r=0;r<7;r++) for(int q=0;q<5;q++)
            if(ls_font[c-32][r]>>(4-q)&1) ls_box(f,x+q*k,y+r*k,k,k,black);
    }
}
static inline void ls_text_mid(uint8_t *f,int y,int k,const char *s,bool black)
{ ls_text(f,(EPD_W-ls_text_w(s,k))/2,y,k,s,black); }
/* Most urgent cause first. */
static inline const char *ls_alarm_text(uint16_t a)
{
    static const struct { uint16_t bit; const char *s; } t[]={
        {LS_A_OFF_SOON,"OFF IN 5 MIN"},{LS_A_TRIPPED,"OUTPUT TRIPPED"},{LS_A_CELL_EMPTY,"CELL EMPTY"},
        {LS_A_CELL_HIGH,"CELL HIGH"},{LS_A_CELL_TOO_HOT,"CELLS TOO HOT"},
        {LS_A_FET_TOO_HOT,"SWITCH TOO HOT"},{LS_A_SWITCH,"SWITCH FAULT"},{LS_A_NO_DATA,"NO CELL DATA"},
        {LS_A_CELL_LOW,"CELL LOW"},{LS_A_CELL_HOT,"CELLS HOT"},
        {LS_A_FET_HOT,"SWITCH HOT"},{LS_A_CURRENT,"OVER 150 A"},
        {LS_A_IMBALANCE,"IMBALANCE"},{LS_A_CELL_COLD,"CELLS COLD"},
        {LS_A_SENSOR,"TEMP SENSOR"}};
    for(unsigned i=0;i<sizeof t/sizeof *t;i++) if(a & t[i].bit) return t[i].s;
    return "";
}
static inline void ls_draw(uint8_t f[EPD_BYTES],const struct ls_view *v)
{
    char s[24];
    memset(f,0xFF,EPD_BYTES);
    ls_text(f,8,8,2,"LONGSHOT",true);
    ls_text(f,EPD_W-8-ls_text_w("14S9P",2),8,2,"14S9P",true);
    ls_box(f,8,27,184,2,true);
    bool known=v->soc>=0 && v->soc<=1;
    int pc=known ? (int)(v->soc*100+.5f) : 0;
    if(known) snprintf(s,sizeof s,"%d%%",pc); else snprintf(s,sizeof s,"--%%");
    ls_text_mid(f,37,7,s,true);
    /* charge bar */
    ls_box(f,8,95,180,20,true); ls_box(f,10,97,176,16,false); ls_box(f,188,100,4,10,true);
    if(known) ls_box(f,12,99,172*pc/100,12,true);
    if(v->volts>0) snprintf(s,sizeof s,"%.1fV",(double)v->volts); else snprintf(s,sizeof s,"--V");
    ls_text(f,8,124,2,s,true);
    snprintf(s,sizeof s,"%.0fA",(double)fabsf(v->amps));
    ls_text(f,100-ls_text_w(s,2)/2,124,2,s,true);
    if(isfinite(v->tmax)) snprintf(s,sizeof s,"%.0fC",(double)v->tmax); else snprintf(s,sizeof s,"--C");
    ls_text(f,EPD_W-8-ls_text_w(s,2),124,2,s,true);
    if(v->vmin>0) snprintf(s,sizeof s,"%.2f-%.2fV",(double)v->vmin,(double)v->vmax);
    else snprintf(s,sizeof s,"NO CELL DATA");
    ls_text(f,8,146,2,s,true);
    const char *st=v->locked ? "LOCKED" : v->starting ? "STARTING" :
                   v->charging ? "CHARGING" : v->main_on ? "OUTPUT ON" : "OUTPUT OFF";
    if(v->level==LS_OK){
        /* Charging does not hide that the output is live. */
        bool both=v->charging && v->main_on && !v->locked && !v->starting;
        ls_box(f,8,both?164:168,184,2,true);
        if(both){ ls_text_mid(f,168,2,"CHARGING",true); ls_text_mid(f,184,2,"OUTPUT ON",true); }
        else ls_text_mid(f,176,2,st,true);
    } else {
        ls_box(f,0,164,EPD_W,36,true);
        snprintf(s,sizeof s,"%s",v->level==LS_LAND ? "ALARM" : st);
        ls_text_mid(f,167,2,s,false);
        ls_text_mid(f,184,2,ls_alarm_text(v->alarms),false);
    }
}
/* Header of the monitor image, whose power outputs always stay low. The second
 * line names the revision and how many of the three services the watchdog has. */
static inline void ls_draw_monitor(uint8_t f[EPD_BYTES],unsigned watched)
{
    char s[24]; unsigned n=(watched&1)+(watched>>1&1)+(watched>>2&1);
    ls_box(f,0,0,EPD_W,35,true);
    ls_text_mid(f,2,2,"MONITOR BUILD",false);
    snprintf(s,sizeof s,"REV " LS_REV " WDT %u/3",n);
    ls_text_mid(f,19,2,s,false);
}
/* Bar of four LEDs, bit 0 = D705. One LED per started quarter. Below 10 % a
 * single LED; the caller lets it blink. */
static inline uint8_t ls_led_bar(float soc)
{
    if(!(soc>=0)) return 0x09;              /* both ends: value unknown */
    int n=soc>.75f?4:soc>.5f?3:soc>.25f?2:1;
    return (uint8_t)((1u<<n)-1);
}
/* A refresh flickers for 2 s and wears the panel. Redraw at once when the
 * state or alarm changes, otherwise at most every 5 minutes, and once a day
 * even without a change. */
static inline bool ls_view_due(const struct ls_view *was,const struct ls_view *now,
                               uint32_t age_ms,bool requested)
{
    if(age_ms<5000) return false;
    if(requested || was->main_on!=now->main_on || was->charging!=now->charging ||
       was->locked!=now->locked || was->level!=now->level ||
       (now->level!=LS_OK && was->alarms!=now->alarms)) return true;
    if(age_ms>=86400000u) return true;
    return age_ms>=300000u && fabsf(was->soc-now->soc)>=.01f;
}
#endif
