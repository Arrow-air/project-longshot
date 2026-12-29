#include "supervisor.h"
#include <assert.h>
#include <stdio.h>
static struct ls_meas m; static struct ls_alarm a;
static const struct ls_limits *L=&ls_default_limits;
static void clean(bool on)
{
    memset(&a,0,sizeof(a)); memset(&m,0,sizeof(m));
    m.fresh=true; m.main_on=on; m.amps=on?40:0;
    for(int i=0;i<LS_CELLS;i++) m.cell[i]=3.8f;
    for(int i=0;i<LS_TEMPS;i++) m.temp[i]=25;
    m.fet.main=(struct ls_ntc){LS_NTC_OK,10000,40};
    m.fet.charge=(struct ls_ntc){LS_NTC_OK,10000,30};
}
static enum ls_level run(uint32_t ms)
{
    enum ls_level l=a.level;
    for(uint32_t t=0;t<ms;t+=50){ l=ls_alarm_step(&a,L,&m); m.ms+=50; }
    return l;
}
int main(void)
{
    int n=0;
#define T(c) do{ assert(c); n++; }while(0)
    clean(true); T(run(10000)==LS_OK && !a.active);
    /* sag shorter than the delay does nothing */
    m.cell[4]=3.0f; T(run(800)==LS_OK); m.cell[4]=3.8f; T(run(1000)==LS_OK);
    /* warning, then landing, and landing stays latched in flight */
    m.cell[4]=3.25f; T(run(2900)==LS_OK); T(run(400)==LS_WARN && a.active==LS_A_CELL_LOW);
    m.cell[4]=3.05f; T(run(1200)==LS_LAND && (a.active&LS_A_CELL_EMPTY));
    m.cell[4]=3.8f; T(run(20000)==LS_LAND);
    m.main_on=false; T(run(500)==LS_OK);
    clean(true); m.cell[13]=4.27f; T(run(1200)==LS_LAND && a.active==LS_A_CELL_HIGH);
    clean(true); m.temp[2]=65; T(run(3200)==LS_WARN && a.active==LS_A_CELL_HOT);
    m.temp[2]=72; T(run(1200)==LS_LAND); T(a.tmax==72);
    clean(true); m.temp[0]=-15; T(run(3200)==LS_WARN && a.active==LS_A_CELL_COLD);
    clean(true); m.fet.main.board_c=95; T(run(3200)==LS_WARN && a.active==LS_A_FET_HOT);
    m.fet.main.board_c=110; T(run(1200)==LS_LAND);
    clean(true); m.amps=160; T(run(2900)==LS_OK); T(run(300)==LS_WARN && a.active==LS_A_CURRENT);
    clean(true); m.cell[0]=3.6f; m.amps=60; T(run(5000)==LS_OK); m.amps=5; T(run(3200)==LS_WARN && a.active==LS_A_IMBALANCE);
    clean(true); m.temp[1]=NAN; T(run(3200)==LS_WARN && a.active==LS_A_SENSOR);
    clean(true); m.fresh=false; T(run(900)==LS_OK); T(run(300)==LS_WARN && a.active==LS_A_NO_DATA);
    /* a cell alarm survives the loss of data */
    clean(true); m.cell[2]=3.0f; run(1200); m.fresh=false; T(run(5000)==LS_LAND);
    clean(false); m.tripped=true; T(run(50)==LS_LAND && a.active==LS_A_TRIPPED);
    /* clock wrap */
    clean(true); m.ms=UINT32_MAX-500; m.cell[4]=3.0f; T(run(900)==LS_OK); T(run(300)==LS_LAND);
    printf("PASS %d alarm checks: delays, hysteresis, landing latch, sensor loss, clock wrap\n",n);

    uint8_t d[8]; clean(true); m.cell[3]=3.612f; m.temp[1]=47; run(100);
    ls_alarm_frame(d,&a,.63f,true,false,70);
    assert(d[0]==0 && d[1]==0 && d[3]+256*d[4]==3612 && d[5]==87 && d[6]==63 && d[7]==(0x80|6));
    a.tmax=NAN; ls_alarm_frame(d,&a,-1,false,true,1);
    assert(d[5]==255 && d[6]==255 && d[7]==0x41);
    puts("PASS CAN alarm frame encoding and unknown values");
    /* Latch on, main switch open: a warning, not a landing. An unknown drop changes nothing. */
    clean(true); m.drop=4.6f; assert(run(450)==LS_OK); assert(run(100)==LS_WARN && a.active==LS_A_SWITCH);
    m.drop=NAN; assert(run(5000)==LS_WARN); m.drop=3.6f; assert(run(5000)==LS_WARN); m.drop=.1f; assert(run(50)==LS_OK);
    m.drop=NAN; assert(run(5000)==LS_OK); m.drop=56; assert(run(600)==LS_WARN); m.main_on=false; assert(run(50)==LS_OK && run(9000)==LS_OK);
    clean(true); m.drop=0; m.gate_low=true; assert(run(600)==LS_WARN && a.active==LS_A_SWITCH); m.gate_low=false; assert(run(50)==LS_OK);
    puts("PASS switch fault: warning 0.5 s after the latch is on with more than 4 V across the main switch or without gate voltage");

    clean(false); assert(ls_start_permit(&m)); m.cell[7]=2.7f; assert(!ls_start_permit(&m));
    m.cell[7]=NAN; assert(!ls_start_permit(&m)); m.cell[7]=3.8f; m.fresh=false; assert(!ls_start_permit(&m));
    puts("PASS start permission limits");

    /* ---- auxiliary port ---- */
    struct ls_aux x={0}; struct ls_aux_in i={.allow=true,.m=&m}; clean(true);
#define AUX(t) ({ bool o=false; for(uint32_t q=0;q<(t);q+=50){ o=ls_aux_step(&x,i); i.ms+=50; } o; })
#define NEVER(t) ({ bool o=false; for(uint32_t q=0;q<(t);q+=50){ o|=ls_aux_step(&x,i); i.ms+=50; } !o; })
#define ASKS(t) ({ int o=0; for(uint32_t q=0;q<(t);q+=50){ m.ms=i.ms; ls_aux_step(&x,i); o+=ls_aux_docked(&x,&m,50); i.ms+=50; } o; })
    i.port_v=0; assert(!AUX(5000));
    i.port_v=58; assert(!AUX(250)); assert(AUX(200)); m.amps=-30; assert(AUX(60000));
    /* unplugged: the port goes dead at the look */
    m.amps=0; bool on=true; unsigned last=0; for(int k=0;k<600;k++){ i.port_v=on?53:0; on=ls_aux_step(&x,i); if(on) last=k; i.ms+=50; }
    assert(!on && last<250);
    /* THE RULE. Every combination of latch, gate, drop, lock, port and block: a new
     * connection only while the main switch conducts. */
    unsigned combos=0, opened=0;
    static const float drops[]={-0.01f,0,.33f,2.97f,3.96f,4.0f,4.03f,5,20,45,56,NAN}, ports[]={-19,0,20,46,51,53.1f,57,58,58.8f,59.5f,NAN};
    for(int bits=0;bits<64;bits++) for(unsigned d=0;d<sizeof drops/sizeof *drops;d++) for(unsigned q=0;q<sizeof ports/sizeof *ports;q++){
        clean(bits&1); for(int k=0;k<LS_CELLS;k++) m.cell[k]=4.0f;     /* 56 V */
        m.gate_low=bits>>1&1; m.tripped=bits>>2&1;
        x=ls_aux_boot(!(bits>>3&1)); i=(struct ls_aux_in){.ms=100000,.allow=true,.m=&m,.locked=bits>>4&1,.port_v=ports[q],.drop_v=drops[d]};
        m.amps=bits>>5&1?-20:.3f;
        bool conducts=m.main_on && !m.gate_low && drops[d]<=4, source=ports[q]>=53;
        bool got_on=!NEVER(3000); assert(got_on==(conducts && source)); combos++; opened+=got_on;
    }
    printf("PASS the port connects only while the main switch conducts: %u combinations of latch, gate, drop, source, lock, trip and restart, %u connect\n",combos,opened);
    /* Connected, then the latch goes off. Without a trip the port opens within 0.3 s,
     * and one call before the trip is reported does not matter. */
    for(int trip=0;trip<2;trip++){
        clean(true); x=ls_aux_boot(true); i=(struct ls_aux_in){.allow=true,.port_v=58,.m=&m}; assert(AUX(500));
        m.main_on=false; m.gate_low=true; assert(AUX(50)); i.locked=m.tripped=trip; m.amps=-20;
        assert(trip ? AUX(600000) : !AUX(300) && NEVER(60000));
    }
    /* key OFF: always blocks, whatever the port reads at that moment */
    for(int k=0;k<5;k++) for(int was=0;was<2;was++){
        clean(true); x=ls_aux_boot(true); i=(struct ls_aux_in){.allow=was,.port_v=58,.m=&m}; assert(AUX(500)==was);
        i.key_off=true; i.port_v=(float[]){58,0,-19,NAN,30}[k]; assert(!ls_aux_step(&x,i) && x.blocked); i.key_off=false; i.ms+=50;
        m.main_on=false; m.gate_low=true; i.allow=true; i.drop_v=56; i.port_v=59.5f; assert(!ASKS(300000) && x.blocked);
        i.port_v=0; assert(!ASKS(250)); i.port_v=59.5f; assert(!ASKS(5000));       /* contact bounce */
        i.port_v=0; assert(!ASKS(400) && !x.blocked); i.port_v=59.5f; assert(ASKS(5000)==5);
    }
    /* or until the next start by key */
    x=ls_aux_boot(false); m.main_on=true; m.gate_low=false; i.drop_v=.1f; i.port_v=58; assert(AUX(400) && !x.blocked);
    puts("PASS key OFF blocks charging and the automatic start until the source was gone for 300 ms, ten cases with a bad reading at that moment");
    /* cell limit, application silent, stale data and temperature all stop it */
    for(int f=0;f<6;f++){
        clean(true); x=(struct ls_aux){0}; i=(struct ls_aux_in){.allow=true,.port_v=58,.m=&m}; m.amps=-30;
        assert(AUX(500));
        if(f==0) m.cell[9]=4.26f;
        if(f==1) i.allow_age=3500;
        if(f==2) m.fresh=false;
        if(f==3) m.fet.charge.board_c=101;
        if(f==4){ m.fet.main.board_c=91; m.gate_low=true; }
        if(f==5) i.allow=false;
        assert(!AUX(50)); m.amps=0; assert(!AUX(200000));
    }
    /* with the main switch conducting RT101 does not stop charging */
    clean(true); x=(struct ls_aux){0}; i=(struct ls_aux_in){.allow=true,.port_v=58,.m=&m}; m.amps=-30; m.fet.main.board_c=95;
    assert(AUX(500));
    m.gate_low=true; assert(!AUX(50)); m.gate_low=false; m.fet.main.board_c=40; m.amps=0; assert(!AUX(59000)); assert(AUX(2000));
    m.fet.charge.status=LS_NTC_INVALID; assert(!AUX(50));
    /* Generator in flight. The pack delivers 12 A: one look 10 s after the last
     * charge current, then the switch stays closed. */
    clean(true); x=(struct ls_aux){0}; i=(struct ls_aux_in){.allow=true,.port_v=56,.m=&m}; m.amps=12;
    assert(AUX(400)); unsigned off=0; uint32_t t0=i.ms,at=0;
    for(int k=0;k<24000;k++){ if(!ls_aux_step(&x,i)){ off++; at=i.ms-t0; } i.ms+=50; }     /* 20 min */
    assert(off>=1 && off<=3 && at<11000);
    /* charge current for a moment allows one more look */
    m.amps=-3; assert(AUX(2000)); m.amps=12; off=0; for(int k=0;k<2400;k++){ if(!ls_aux_step(&x,i)) off++; i.ms+=50; } assert(off>=1 && off<=3);
    /* full cells do not matter while the pack delivers 2 A, below they do */
    m.cell[9]=4.27f; assert(AUX(5000)); m.amps=2; assert(AUX(5000)); m.amps=1.9f; assert(!AUX(50));
    m.cell[9]=3.8f; m.amps=12; assert(!AUX(59000)); assert(AUX(2000));
    m.fet.charge.board_c=84; assert(AUX(50));
    m.fet.charge.board_c=86; assert(!AUX(50)); m.fet.charge.board_c=71; assert(!AUX(62000));
    m.fet.charge.board_c=69; assert(AUX(62000));
    /* the generator is gone: the port goes dead at the look */
    m.amps=-3; assert(AUX(100)); m.amps=12; on=true; for(int k=0;k<300;k++){ i.port_v=on?53:0; on=ls_aux_step(&x,i); i.ms+=50; } assert(!on && x.state==LS_AUX_IDLE);
    /* a broken divider or gate measurement in flight does not cut it, and there is no look that could not connect again */
    for(int k=0;k<3;k++){
        clean(true); x=(struct ls_aux){0}; i=(struct ls_aux_in){.allow=true,.port_v=56,.m=&m}; m.amps=12; assert(AUX(400));
        i.drop_v=k==0?NAN:k==1?40:0; m.gate_low=k==2; off=0;
        for(int c=0;c<24000;c++){ if(!ls_aux_step(&x,i)) off++; i.ms+=50; } assert(!off);
    }
    puts("PASS generator in flight: one look, cell limit only below 2 A net load, FET limit always, dead port after it is gone, a broken measurement does not cut it");
    /* After a trip a connected generator may push any current into the pack until RT101 is hot. */
    clean(true); x=ls_aux_boot(true); i=(struct ls_aux_in){.allow=true,.port_v=58,.m=&m}; assert(AUX(500)); m.main_on=false; i.locked=m.tripped=true;
    m.amps=-20; assert(AUX(600000)); m.fet.main.board_c=89; assert(AUX(1000));
    i.drop_v=NAN; assert(AUX(250)); i.drop_v=0; assert(AUX(1000)); i.drop_v=NAN; assert(!AUX(400));     /* 0.3 s without a reading */
    i.drop_v=0; assert(NEVER(200000));
    clean(true); x=ls_aux_boot(true); assert(AUX(500)); m.main_on=false; i.locked=m.tripped=true; assert(AUX(5000)); i.drop_v=4.1f; assert(!AUX(50));   /* output breaks down */
    i.locked=false; i.drop_v=0; clean(true); x=ls_aux_boot(true); assert(AUX(500)); m.main_on=false; i.locked=m.tripped=true; m.fet.main.board_c=91; assert(!AUX(50));
    m.fet.main.board_c=40; assert(NEVER(200000));
    puts("PASS generator after a trip: stays until 90 C at the main switch, off at once if the output falls, after 0.3 s without a reading");
    /* locked while the main switch conducts: the generator comes back after an interruption */
    clean(true); x=ls_aux_boot(true); i=(struct ls_aux_in){.allow=true,.port_v=58,.m=&m,.locked=true}; assert(AUX(500));
    i.allow=false; assert(!AUX(200)); i.allow=true; assert(AUX(62000));
    /* more than 35 A into the pack for a second */
    clean(true); x=(struct ls_aux){0}; i=(struct ls_aux_in){.allow=true,.port_v=56,.m=&m}; m.amps=-34; assert(AUX(60000));
    m.amps=-60; assert(AUX(950)); m.amps=-30; assert(AUX(50)); m.amps=-60; assert(AUX(950)); assert(!AUX(150));
    assert(!AUX(59000)); m.amps=0; assert(AUX(2000));
    /* 80 A over the main terminals with nothing at the port: this part stays out of it */
    clean(true); x=(struct ls_aux){0}; i.port_v=0; m.amps=-80; assert(!AUX(10000) && x.state==LS_AUX_IDLE);
    puts("PASS charge current above 35 A: off after 1 s, retry after a minute, main terminals untouched");
    /* load check before key OFF: open at once, closed again without a new wait */
    clean(true); x=(struct ls_aux){0}; i=(struct ls_aux_in){.allow=true,.port_v=56,.m=&m}; m.amps=0.2f; assert(AUX(500));
    i.pause=true; for(int k=0;k<20;k++){ assert(!ls_aux_step(&x,i)); i.ms+=50; } i.pause=false; m.amps=40;
    assert(!AUX(50)); assert(AUX(100));
    i.pause=true; assert(!AUX(500)); i.pause=false; i.port_v=0; assert(!AUX(500) && x.state==LS_AUX_IDLE);
    i.port_v=56; i.pause=true; assert(!AUX(2000)); i.pause=false; assert(!AUX(250)); assert(AUX(200));
    /* the main switch stops conducting while the port is open for the check: it stays open */
    for(int k=0;k<4;k++){
        clean(true); x=(struct ls_aux){0}; i=(struct ls_aux_in){.allow=true,.port_v=56,.m=&m}; assert(AUX(500)); i.pause=true; AUX(200);
        if(k==0) m.gate_low=true; else if(k==1) i.drop_v=5; else if(k==2) i.drop_v=NAN; else m.main_on=false;
        i.pause=false; assert(NEVER(20000));
    }
    puts("PASS port open during the load check, look after it");
    /* a source below the pack stays off until the pack has come down to it */
    clean(true); for(int k=0;k<LS_CELLS;k++) m.cell[k]=4.0f;            /* 56 V */
    x=(struct ls_aux){0}; i=(struct ls_aux_in){.allow=true,.port_v=48,.m=&m}; m.amps=12;
    assert(!AUX(60000)); i.port_v=52.9f; assert(!AUX(5000)); i.port_v=53.1f; assert(AUX(400));
    i.port_v=48; int k48=0; while(ls_aux_step(&x,i)){ i.ms+=50; assert(++k48<300); }    /* seen at the look */
    assert(!AUX(60000) && x.state==LS_AUX_IDLE);
    for(int k=0;k<LS_CELLS;k++) m.cell[k]=3.63f;                        /* 50.8 V */
    assert(AUX(400));
    /* full pack, charger at 58.8 V, divider and ADC read 3 % low */
    clean(true); for(int k=0;k<LS_CELLS;k++) m.cell[k]=4.2f;
    x=(struct ls_aux){0}; i.port_v=57.0f; m.amps=0; assert(AUX(400));
    /* a broken sense wire does not keep the generator away and does not cut it at the look */
    clean(true); m.cell[5]=NAN; x=(struct ls_aux){0}; i.port_v=56; m.amps=12; assert(AUX(400)); AUX(12000); assert(AUX(60000));
    puts("PASS source more than 3 V below the pack stays off, 3 % reading error and a broken sense wire do not matter");
    /* Main switch off: the divider reads the drop across it as well. Nothing connects,
     * an empty output asks for a start. */
    clean(false); m.gate_low=true; for(int k=0;k<LS_CELLS;k++) m.cell[k]=4.0f;            /* 56 V */
    static const struct { float port,drop; bool ask; } off_case[]={
        {49.71f,49.71f,false},{56,56,false},                            /* dead source, output empty */
        {54.38f,3.37f,false},{51,0,false},{59.5f,3.9f,false},{57,1,false},{53.7f,0,false},   /* output near pack voltage */
        {59.5f,0,false},{59.5f,.33f,false},                             /* voltage channel stuck, review of Rev 45 */
        {59.5f,4.1f,false},{59.5f,30,false},{59.5f,45,false},           /* output still holds charge */
        {59.5f,46.5f,true},{59.5f,56,true},{58.1f,57.9f,true},          /* output empty */
        {57,NAN,false},{59.5f,NAN,false}};
    for(unsigned k=0;k<sizeof off_case/sizeof *off_case;k++){
        x=(struct ls_aux){0}; i.port_v=off_case[k].port; i.drop_v=off_case[k].drop;
        assert(ASKS(5000)==(off_case[k].ask?5:0) && x.state==LS_AUX_IDLE);
        if(!off_case[k].ask) continue;
        /* the output comes up: 58 V fits, 51 V does not and is not tried again */
        i.drop_v=2.9f; i.port_v=59.5f; ls_aux_step(&x,i); assert(x.proof && !x.poor && !x.waiting);
        x=(struct ls_aux){0}; i.drop_v=56; i.port_v=59.5f; AUX(400); assert(x.waiting);
        i.drop_v=2.9f; i.port_v=53.9f; ls_aux_step(&x,i); i.ms+=50; assert(!x.proof && x.poor);
        i.drop_v=56; i.port_v=59.5f; assert(NEVER(60000) && !x.waiting && x.poor);
        i.port_v=0.5f; AUX(400); assert(!x.poor); i.port_v=59.5f; AUX(400); assert(x.waiting);      /* replugged */
        x.poor=true; m.main_on=true; m.gate_low=false; i.port_v=58; i.drop_v=.1f; assert(AUX(400) && !x.waiting && !x.poor); m.main_on=false; m.gate_low=true;
    }
    /* no request without permission, while locked, after a restart or with a broken sense wire */
    i.port_v=59.5f; i.drop_v=56; x=(struct ls_aux){0}; i.allow=false; assert(!ASKS(5000) && !x.waiting); i.allow=true;
    i.locked=true; assert(!ASKS(20000) && !x.waiting && !x.proof); i.locked=false;
    x=ls_aux_boot(false); assert(!ASKS(60000)); x=ls_aux_boot(true); assert(ASKS(5000)==5);
    x=(struct ls_aux){0}; m.cell[5]=NAN; assert(!ASKS(5000) && !x.waiting); m.cell[5]=4.0f;
    /* SW_STATE high for a while without a conducting main switch is no start by key: the block holds. */
    x=ls_aux_boot(false); m.main_on=true; assert(NEVER(5000) && x.blocked); m.main_on=false; assert(!ASKS(60000));
    puts("PASS main switch off: 17 readings of port and drop, no connection, one start request per second on an empty output, a source that does not fit is tried once");
    /* Restart: only 300 ms of valid readings without a source count, also after a late start. */
    for(int k=0;k<7;k++){
        x=ls_aux_boot(false); i.ms+=1000; i.drop_v=56; i.port_v=k==1?NAN:k==2?-19:0;
        int absent=(int[]){1,40,40,6,7,7,7}[k];
        for(int c=0;c<absent;c++){
            if(k==5 && c==3) i.port_v=58; else if(k==6 && c==3) i.port_v=NAN; else if(k>=3) i.port_v=0;
            ls_aux_step(&x,i); i.ms+=50;
        }
        i.port_v=59.5f; bool asked=ASKS(2000)>0;
        assert(asked==(k==4) && x.blocked==(k!=4));
    }
    x=ls_aux_boot(false); i.port_v=0; ls_aux_step(&x,i); i.ms+=400; ls_aux_step(&x,i); i.ms+=50; i.port_v=59.5f; assert(!ASKS(2000));  /* no calls in between */
    puts("PASS unplugging: 300 ms of valid readings in a row, not one low or missing reading, not after a pause of the supervisor");
    puts("PASS auxiliary port: detection, unplugging, six stop reasons, pause before retry, no action on the main switch");

    /* forgotten pack: 30 minutes below 3.10 V and 2 A without a break */
    struct ls_rest z0={0}; uint32_t got=0;
#define REST(t,c) ({ for(uint32_t q=0;q<(t);q+=50){ got=ls_rest_step(&z0,&m,c); m.ms+=50; } got; })
    clean(true); m.amps=.3f; assert(!REST(4000000,false));              /* 3.8 V: never */
    m.cell[6]=3.09f; assert(REST(1799000,false)<LS_REST_MS); assert(REST(1100,false)>=LS_REST_MS);
    for(int k=0;k<8;k++){
        clean(true); m.amps=.3f; m.cell[6]=3.0f; z0=(struct ls_rest){0}; assert(REST(1700000,false)>1600000);
        bool c=false;
        if(k==0) m.amps=2.1f;
        if(k==1) m.amps=-2.1f;
        if(k==2) m.fresh=false;
        if(k==3) m.main_on=false;
        if(k==4) m.cell[2]=NAN;
        if(k==5) c=true;                /* generator or charger connected */
        if(k==6) m.cell[6]=3.11f;
        if(k==7) m.rough=true;
        assert(!REST(50,c)); m.amps=.3f; m.rough=false; m.fresh=m.main_on=true; m.cell[2]=3.8f; m.cell[6]=3.0f;
        assert(REST(1799000,false)<LS_REST_MS); assert(REST(1100,false)>=LS_REST_MS);
    }
    /* a flight with a dead current sensor: 90 minutes above the limit, then landing in 10 */
    clean(true); m.amps=0; z0=(struct ls_rest){0}; assert(!REST(5400000,false)); m.cell[6]=3.05f; assert(REST(600000,false)<LS_REST_MS);
    puts("PASS forgotten pack: 30 minutes without a break, eight conditions start the time again, not in flight with a dead current sensor");

    struct ls_idle s={.idle_ms=LS_SLEEP_AFTER_MS}; assert(ls_may_sleep(s));
    for(int k=0;k<8;k++){ struct ls_idle z=s;
        if(k==0) z.main_on=true;
        if(k==1) z.starting=true;
        if(k==2) z.charger=true;
        if(k==3) z.connected=true;
        if(k==4) z.balancing=true;
        if(k==5) z.busy=true;
        if(k==6) z.amps=-3;
        if(k==7) z.idle_ms--;
        assert(!ls_may_sleep(z)); }
    puts("PASS deep sleep refused with the main switch on and in seven other cases");
}
