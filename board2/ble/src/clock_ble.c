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
static timer_hnd tick, transfer_timer;
static bool chunk_seen;
static void cancel(timer_hnd *id){
    if(*id!=EASY_TIMER_INVALID_TIMER)app_easy_timer_cancel(*id);
    *id=EASY_TIMER_INVALID_TIMER;
}
// Only an unfinished frame expires. The phone owns the connection lifetime.
static void check_transfer(void){
    transfer_timer=EASY_TIMER_INVALID_TIMER;
    if(chunk_seen){
        chunk_seen=false;
        transfer_timer=app_easy_timer(3000,check_transfer);
    }
    if(transfer_timer==EASY_TIMER_INVALID_TIMER)screen_abort();
}
void sync_advertise(void){
    if(advertising||connected)return;
    advertising=true;
    diag[1]++;
    // Keep mode switching available without requiring a power cycle.
    struct gapm_start_advertise_cmd *adv=app_easy_gap_undirected_advertise_get_active();
    adv->intv_min=adv->intv_max=synced?MS_TO_BLESLOTS(1500):MS_TO_BLESLOTS(100);
    app_easy_gap_undirected_advertise_start();
}
void user_app_init(void){
    tick=transfer_timer=EASY_TIMER_INVALID_TIMER;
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
    default_app_on_connection(idx,param);
    diag[2]++;
}
void user_app_adv_undirect_complete(uint8_t status){
    if(status)advertising=false;
}
void user_app_disconnect(struct gapc_disconnect_ind const *param){
    (void)param;
    connected=false;advertising=false;
    cancel(&transfer_timer);
    screen_abort();
    sync_advertise();
}
static void minute_cb(void){
    tick=app_easy_timer(6000,minute_cb);
    screen_minute();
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
    timer_hnd next=EASY_TIMER_INVALID_TIMER;
    if(v[9]!=0xc2){
        next=app_easy_timer((60-v[7])*100,minute_cb);
        if(next==EASY_TIMER_INVALID_TIMER)return false;
    }
    if(!screen_set(days,v)){cancel(&next);return false;}
    cancel(&tick);tick=next;
    synced=true;
    diag[3]++;
    return true;
}
void user_catch_rest_hndl(ke_msg_id_t const id,void const *param,ke_task_id_t const dest,ke_task_id_t const src){
    (void)src;(void)dest;
    if(id!=CUSTS1_VAL_WRITE_IND)return;
    const struct custs1_val_write_ind *m=param;
    if(!connected || m->conidx!=con)return;
    bool ok,busy=false;
    if(m->handle==HM_DATA){
        bool start=m->length>=2 && m->value[0]==255 && m->value[1]==255;
        if(!start){
            if(screen_receive(m->value,m->length,false))chunk_seen=true;
            else {cancel(&transfer_timer);screen_abort();}
            return;
        }
        cancel(&transfer_timer);
        busy=screen_queued();
        ok=!busy && screen_receive(m->value,m->length,true);
        if(ok){
            chunk_seen=false;
            transfer_timer=app_easy_timer(3000,check_transfer);
            ok=transfer_timer!=EASY_TIMER_INVALID_TIMER;
        }
        if(!ok)screen_abort();
    }else if(m->handle==HM_SYNC){
        cancel(&transfer_timer);
        ok=set_time(m->value,m->length);
        if(!ok)screen_abort();
    }else return;
    struct custs1_val_set_req *ack=KE_MSG_ALLOC_DYN(CUSTS1_VAL_SET_REQ,
        prf_get_task_from_id(TASK_ID_CUSTS1),TASK_APP,custs1_val_set_req,12);
    ack->conidx=con;
    ack->handle=HM_ACK;
    ack->length=12;
    if(ok)memcpy(ack->value,m->value,12);
    else {
        memset(ack->value,0,12);
        if(busy)memcpy(ack->value,"BUSY",4);
    }
    ke_msg_send(ack);
}
