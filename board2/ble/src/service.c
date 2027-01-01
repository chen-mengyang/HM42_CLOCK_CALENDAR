#include "co_utils.h"
#include "prf_types.h"
#include "user_custs1_def.h"
static const uint16_t service=0xff00, sync_id=0xff01, ack_id=0xff02, data_id=0xff04;
static const uint16_t primary=ATT_DECL_PRIMARY_SERVICE, characteristic=ATT_DECL_CHARACTERISTIC;
const uint8_t custs1_services[]={HM_SERVICE,CUSTS1_IDX_NB};
const uint8_t custs1_services_size=1;
const uint16_t custs1_att_max_nb=CUSTS1_IDX_NB;
const struct attm_desc_128 custs1_att_db[CUSTS1_IDX_NB]={
    [HM_SERVICE]={(uint8_t*)&primary,ATT_UUID_16_LEN,PERM(RD,ENABLE),2,2,(uint8_t*)&service},
    [HM_SYNC_CHAR]={(uint8_t*)&characteristic,ATT_UUID_16_LEN,PERM(RD,ENABLE),0,0,NULL},
    [HM_SYNC]={(uint8_t*)&sync_id,ATT_UUID_16_LEN,PERM(WR,ENABLE)|PERM(WRITE_REQ,ENABLE),12,0,NULL},
    [HM_ACK_CHAR]={(uint8_t*)&characteristic,ATT_UUID_16_LEN,PERM(RD,ENABLE),0,0,NULL},
    [HM_ACK]={(uint8_t*)&ack_id,ATT_UUID_16_LEN,PERM(RD,ENABLE),12,0,NULL},
    [HM_DATA_CHAR]={(uint8_t*)&characteristic,ATT_UUID_16_LEN,PERM(RD,ENABLE),0,0,NULL},
    [HM_DATA]={(uint8_t*)&data_id,ATT_UUID_16_LEN,PERM(WR,ENABLE)|PERM(WRITE_REQ,ENABLE),180,0,NULL}
};
