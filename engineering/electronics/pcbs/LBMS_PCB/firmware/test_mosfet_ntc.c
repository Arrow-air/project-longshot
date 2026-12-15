#include "mosfet_ntc.h"
#include <assert.h>
#include <stdio.h>
int main(void)
{
    float gpio[9] = {0,0,0,30.0f/43.0f,0.15f,0,0,0,0};
    struct ls_fet_pair t = ls_fet_read(gpio,3.0f,true);
    assert(t.main.status == LS_NTC_OK && fabsf(t.main.board_c-25)<.01f);
    assert(t.charge.status == LS_NTC_OK && t.charge.board_c>70);
    assert(fabsf(t.charge.ohms-1736.842f)<0.1f);
    assert(ls_fet_read(NULL,3.0f,true).charge.status==LS_NTC_INVALID);
    assert(isnan(ls_fet_read(gpio,3.0f,false).main.board_c));
    assert(ls_fet_ntc(0,3,true).status==LS_NTC_LOW_RAIL);
    assert(ls_fet_ntc(3,3,true).status==LS_NTC_HIGH_RAIL);
    assert(ls_fet_ntc(.006f,3,true).status==LS_NTC_OUT_OF_RANGE);
    assert(ls_fet_ntc(.5f,0,true).status==LS_NTC_INVALID);
    assert(ls_fet_ntc(NAN,3,true).status==LS_NTC_INVALID);
    assert(ls_fet_ntc(.5f,INFINITY,true).status==LS_NTC_INVALID);
    assert(ls_fet_ntc(3.2f,3,true).status==LS_NTC_INVALID);
    float last=130;
    for(int r=700; r<=200000; r+=100) {
        float a=(float)r/(33000+r);
        struct ls_ntc s=ls_fet_ntc(2.99f*a,2.99f,true);
        assert(s.status==LS_NTC_OK && s.board_c<last);
        assert(fabsf(s.board_c-ls_fet_ntc(3.01f*a,3.01f,true).board_c)<.001f);
        last=s.board_c;
    }
    puts("PASS Rev 36 NTC mapping, divider, temperature slope, reference tracking and invalid data");
}
