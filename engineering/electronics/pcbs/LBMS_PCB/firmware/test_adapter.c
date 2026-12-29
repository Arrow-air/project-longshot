#include "pc_esp32.h"
#include <assert.h>
#include <stdio.h>
int main(void){
    struct pc s={0};
    for(int t=0;t<640;t++){
        tick_us=t*1000;
        int mv=t<175?1700:t<255?600:50;
        assert(longshot_precharge_tick(&s,mv,1700,56100,true,true,t>=5)==ESP_OK);
        if(pin[6]){assert(t>=265 && pin[7] && pin[18]);pin[3]=1;}
        assert(!pin[45]);
    }
    assert(s.stage==RUN && pin[3] && !pin[7] && !pin[6] && !pin[18]);
    s=(struct pc){0};
    assert(longshot_precharge_tick(&s,0,1700,56100,false,false,false)==ESP_OK);
    assert(s.stage==RUN && pin[3] && !pin[45] && !pin[7] && !pin[6]);
    pin[3]=0;bad_pin=7;
    assert(longshot_precharge_tick(&s,0,1700,56100,false,false,false)==ESP_FAIL);
    assert(s.stage==LOCKED && !pin[45]);
    puts("PASS ESP32 mock for ADC scaling, GPIO mapping, reset and GPIO write error");
}
