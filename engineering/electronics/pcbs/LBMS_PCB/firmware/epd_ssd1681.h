/* Longshot Rev 38. 1.54 inch 200x200 panel (Waveshare V2, SSD1681).
 * Command sequence only. The caller supplies the bus. Register values follow
 * the public Waveshare V2 and GxEPD2 (GDEH0154D67) drivers. Full refresh with
 * the waveform stored in the panel, about 2 s. */
#ifndef LONGSHOT_EPD_H
#define LONGSHOT_EPD_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
enum { EPD_W=200, EPD_H=200, EPD_BYTES=EPD_W/8*EPD_H };
struct epd_io {
    void *arg;
    /* DC low for the command byte, high for the data that follows */
    bool (*send)(void *arg,uint8_t cmd,const uint8_t *data,size_t n);
    void (*reset)(void *arg,bool low);
    bool (*idle)(void *arg,uint32_t limit_ms);      /* wait for BUSY low */
    void (*sleep_ms)(void *arg,uint32_t ms);
};
static inline bool epd_send(const struct epd_io *io,uint8_t c,const uint8_t *d,size_t n)
{ return io->send(io->arg,c,d,n); }
/* image: 25 bytes per row, MSB left, 1 = white. Leaves the panel in deep
 * sleep, so every call starts with a hardware reset. */
static inline bool epd_show(const struct epd_io *io,const uint8_t image[EPD_BYTES])
{
    static const uint8_t gate[]={0xC7,0x00,0x00},entry[]={0x03},border[]={0x05},
        sensor[]={0x80},xr[]={0x00,0x18},yr[]={0x00,0x00,0xC7,0x00},
        x0[]={0x00},y0[]={0x00,0x00},full[]={0xF7},deep[]={0x01};
    io->reset(io->arg,false); io->sleep_ms(io->arg,20);
    io->reset(io->arg,true);  io->sleep_ms(io->arg,2);
    io->reset(io->arg,false); io->sleep_ms(io->arg,20);
    if(!io->idle(io->arg,500)) return false;
    if(!epd_send(io,0x12,NULL,0)) return false;
    io->sleep_ms(io->arg,10);
    if(!io->idle(io->arg,500)) return false;
    if(!epd_send(io,0x01,gate,3) || !epd_send(io,0x3C,border,1) ||
       !epd_send(io,0x18,sensor,1) || !epd_send(io,0x11,entry,1) ||
       !epd_send(io,0x44,xr,2) || !epd_send(io,0x45,yr,4)) return false;
    for(int ram=0;ram<2;ram++)              /* previous image, then new image */
        if(!epd_send(io,0x4E,x0,1) || !epd_send(io,0x4F,y0,2) ||
           !epd_send(io,ram?0x24:0x26,image,EPD_BYTES)) return false;
    if(!epd_send(io,0x22,full,1) || !epd_send(io,0x20,NULL,0)) return false;
    if(!io->idle(io->arg,8000)) return false;
    return epd_send(io,0x10,deep,1);
}
#endif
