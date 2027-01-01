#include "rwip_config.h"
#include "gattc_task.h"
#include "gap.h"
#include "app_easy_timer.h"
#include "user_peripheral.h"
#include "prf.h"
#include "custs1_task.h"
#include "user_custs1_def.h"
#include "hm42.h"
#include <string.h>

volatile uint32_t diag[16];
static bool started, advertising, connected, synced;
static uint8_t con;
static timer_hnd tick, close_link, stop_adv;
static unsigned mm;
static void cancel(timer_hnd *id){
    if(*id!=EASY_TIMER_INVALID_TIMER)app_easy_timer_cancel(*id);
    *id=EASY_TIMER_INVALID_TIMER;
}
static void close_cb(void){
    close_link=EASY_TIMER_INVALID_TIMER;
    if(connected)app_easy_gap_disconnect(con);
}
static void stop_cb(void){
    stop_adv=EASY_TIMER_INVALID_TIMER;
    if(advertising && !connected)app_easy_gap_advertise_stop();
}
void sync_advertise(void){
    if(advertising||connected)return;
    advertising=true;
    diag[1]++;
    // Advertise more often while the QR prompt is waiting for its first sync.
    // The periodic resync windows keep the 350 ms SDK configuration.
    if(!synced){
        struct gapm_start_advertise_cmd *adv=app_easy_gap_undirected_advertise_get_active();
        adv->intv_min=adv->intv_max=MS_TO_BLESLOTS(100);
    }
    app_easy_gap_undirected_advertise_start();
    if(synced)stop_adv=app_easy_timer(3000,stop_cb);
}
void user_app_init(void){
    tick=close_link=stop_adv=EASY_TIMER_INVALID_TIMER;
    diag[0]=0x484d3432;
    default_app_on_init();
}
void user_app_adv_start(void){
    sync_advertise();
    if(!started){
        started=true;
        app_easy_timer(20,screen_boot);
    }
}
void user_app_connection(uint8_t idx,struct gapc_connection_req_ind const *param){
    advertising=false;connected=true;con=idx;
    cancel(&stop_adv);
    default_app_on_connection(idx,param);
    close_link=app_easy_timer(4500,close_cb);
    diag[2]++;
}
void user_app_adv_undirect_complete(uint8_t status){
    if(status)advertising=false;
}
void user_app_disconnect(struct gapc_disconnect_ind const *param){
    (void)param;
    connected=false;advertising=false;
    cancel(&close_link);
    if(!synced)sync_advertise();
}
static void minute_cb(void){
    tick=app_easy_timer(6000,minute_cb);
    mm=(mm+1)%60;
    screen_minute();
    if(mm%10==0)sync_advertise();
}
static unsigned days_in_month(unsigned y,unsigned m){
    static const uint8_t d[]={31,28,31,30,31,30,31,31,30,31,30,31};
    return d[m]+(m==1&&y%4==0);
}
// HMCLOCK 0x91, little-endian year, zero-based Gregorian month.
// Only use civil time. Recompute weekday and lunar date on the board.
static bool set_time(const uint8_t *v,unsigned n){
    if(n!=12||v[0]!=0x91)return false;
    unsigned y=v[1]+256u*v[2],m=v[3],d=v[4];
    if(y<2025||y>2051||m>11||d<1||d>days_in_month(y,m)||v[5]>23||v[6]>59||v[7]>59)return false;
    unsigned days=d-1;
    for(unsigned j=2025;j<y;j++)days+=365+(j%4==0);
    for(unsigned j=0;j<m;j++)days+=days_in_month(y,j);
    cancel(&tick);
    tick=app_easy_timer((60-v[7])*100,minute_cb);
    if(tick==EASY_TIMER_INVALID_TIMER)return false;
    synced=true;mm=v[6];
    screen_set(days,v[5],mm);
    diag[3]++;
    cancel(&close_link);
    close_link=app_easy_timer(500,close_cb);
    return true;
}
void user_catch_rest_hndl(ke_msg_id_t const id,void const *param,ke_task_id_t const dest,ke_task_id_t const src){
    (void)src;(void)dest;
    if(id!=CUSTS1_VAL_WRITE_IND)return;
    const struct custs1_val_write_ind *m=param;
    if(m->handle!=HM_SYNC||!connected)return;
    bool ok=set_time(m->value,m->length);
    struct custs1_val_set_req *ack=KE_MSG_ALLOC_DYN(CUSTS1_VAL_SET_REQ,
        prf_get_task_from_id(TASK_ID_CUSTS1),TASK_APP,custs1_val_set_req,12);
    ack->conidx=con;
    ack->handle=HM_ACK;
    ack->length=12;
    if(ok)memcpy(ack->value,m->value,12);
    else memset(ack->value,0,12);
    ke_msg_send(ack);
}
