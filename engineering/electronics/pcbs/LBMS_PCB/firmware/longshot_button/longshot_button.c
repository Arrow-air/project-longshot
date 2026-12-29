#include "longshot_button.h"
#include "driver/gpio.h"
#include "esp_timer.h"
#include <stddef.h>

static struct ls_app app;
static ls_snapshot sample_now;
static ls_publish report;
static esp_timer_handle_t timer;

static void clear_requests(void)
{
    (void)gpio_set_level(GPIO_NUM_6,0);
    (void)gpio_set_level(GPIO_NUM_7,0);
    (void)gpio_set_level(GPIO_NUM_18,0);
    (void)gpio_set_level(GPIO_NUM_45,0);
}
static bool apply(struct ls_output o)
{
    if(!LS_POWER) o=(struct ls_output){0};      /* monitor build */
    struct pc_output d=o.drive;
    if(o.reset45 && (d.set6 || d.pre7 || d.gate18)) return false;
    if(!o.reset45 && gpio_set_level(GPIO_NUM_45,0)!=ESP_OK) return false;
    if(!d.set6 && gpio_set_level(GPIO_NUM_6,0)!=ESP_OK) return false;
    if(d.gate18 && gpio_set_level(GPIO_NUM_18,1)!=ESP_OK) return false;
    if(gpio_set_level(GPIO_NUM_7,d.pre7)!=ESP_OK) return false;
    if(d.set6 && gpio_set_level(GPIO_NUM_6,1)!=ESP_OK) return false;
    if(!d.gate18 && gpio_set_level(GPIO_NUM_18,0)!=ESP_OK) return false;
    if(o.reset45 && gpio_set_level(GPIO_NUM_45,1)!=ESP_OK) return false;
    return true;
}
static void tick(void *unused)
{
    (void)unused;
    struct ls_sample m={0};
    sample_now(&m);
    bool pressed=gpio_get_level(GPIO_NUM_5)==0;
    bool q=gpio_get_level(GPIO_NUM_3)!=0;
    uint32_t now=(uint32_t)(esp_timer_get_time()/1000);
    struct ls_output o=ls_step(&app,now,pressed,q,m);
    if(!apply(o)){
        clear_requests();
        app.write_fault=true; app.seq.stage=LOCKED; app.stopping=false;
        o.drive=(struct pc_output){0}; o.reset45=false; o.action=LS_WRITE_FAULT;
    }
    if(report) report(&o,app.seq.stage,app.key.state,app.stopping);
}
esp_err_t longshot_button_start(ls_snapshot read_inputs,ls_publish publish,bool locked)
{
    if(!read_inputs || timer) return ESP_FAIL;
    if(!apply((struct ls_output){0})){ clear_requests();return ESP_FAIL; }
    sample_now=read_inputs;
    report=publish;
    if(locked && gpio_get_level(GPIO_NUM_3)==0) app.seq.stage=LOCKED;
    const esp_timer_create_args_t args={.callback=tick,.name="ls_button",
                                         .skip_unhandled_events=true};
    esp_err_t err=esp_timer_create(&args,&timer);
    if(err!=ESP_OK) return err;
    err=esp_timer_start_periodic(timer,2000);
    if(err!=ESP_OK){ (void)esp_timer_delete(timer); timer=NULL; }
    return err;
}
