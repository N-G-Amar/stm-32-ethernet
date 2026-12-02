#include "amr_link.h"
#include "tcp_server.h"
#include "ethernetif.h"
#include "net_config.h"
#include <string.h>
#include "stm32h7xx_hal.h"
typedef struct{amr_parser_t parser;float v_cmd,w_cmd;uint8_t estop,comm_timeout,tx_seq;uint32_t last_rx_ms,tx_drops;uint16_t telem_period_ms;uint32_t telem_last_ms;} amr_link_t;
static amr_link_t s;
__weak void amr_on_cmd_vel(float v,float w){(void)v;(void)w;} __weak void amr_on_estop(uint8_t e){(void)e;} __weak void amr_on_comm_timeout(void){} __weak void amr_on_client(uint8_t c){(void)c;}
int amr_link_send(uint8_t id,const void*pl,uint16_t len){uint8_t f[AMR_MAX_FRAME];size_t n=amr_frame_build(f,sizeof(f),id,s.tx_seq,pl,len);if(!n)return-10;int r=tcp_server_send(f,(uint16_t)n);if(!r)s.tx_seq++;else if(r==-2||r==-3)s.tx_drops++;return r;}
static void ack(uint8_t id,uint8_t st){uint8_t p[2]={id,st};amr_link_send(st==AMR_OK?AMR_MSG_ACK:AMR_MSG_NACK,p,2);}
static void stop(void){s.v_cmd=s.w_cmd=0;amr_on_cmd_vel(0,0);}
void amr_link_get_status(amr_status_t*st){memset(st,0,sizeof(*st));st->uptime_ms=HAL_GetTick();st->rx_frames=s.parser.frames_ok;st->crc_errors=s.parser.crc_errors;st->tx_drops=s.tx_drops;st->v_cmd=s.v_cmd;st->w_cmd=s.w_cmd;st->estop=s.estop;st->comm_timeout=s.comm_timeout;st->link=(uint8_t)ethernetif_phy_state();}
static int finite_f(float x){return(x==x)&&(x-x==0);}
static void frame(void*ctx,uint8_t id,uint8_t seq,const uint8_t*p,uint16_t n){(void)ctx;(void)seq;s.last_rx_ms=HAL_GetTick();s.comm_timeout=0;switch(id){case AMR_MSG_PING:amr_link_send(AMR_MSG_PONG,p,n);break;case AMR_MSG_CMD_VEL:{float v,w;if(n!=8){ack(id,AMR_ERR_LEN);break;}if(s.estop){ack(id,AMR_ERR_ESTOP_ACTIVE);break;}memcpy(&v,p,4);memcpy(&w,p+4,4);if(!finite_f(v)||!finite_f(w)||v>AMR_MAX_LIN_VEL||v<-AMR_MAX_LIN_VEL||w>AMR_MAX_ANG_VEL||w<-AMR_MAX_ANG_VEL){ack(id,AMR_ERR_RANGE);break;}s.v_cmd=v;s.w_cmd=w;amr_on_cmd_vel(v,w);ack(id,AMR_OK);break;}case AMR_MSG_ESTOP:if(n!=1){ack(id,AMR_ERR_LEN);break;}s.estop=p[0]?1:0;if(s.estop)stop();amr_on_estop(s.estop);ack(id,AMR_OK);break;case AMR_MSG_GET_STATUS:{amr_status_t st;amr_link_get_status(&st);amr_link_send(AMR_MSG_STATUS,&st,sizeof(st));break;}case AMR_MSG_SET_TELEMETRY:{if(n!=2){ack(id,AMR_ERR_LEN);break;}uint16_t per=(uint16_t)(p[0]|(p[1]<<8));if(per&&per<AMR_MIN_TELEMETRY_PERIOD_MS)per=AMR_MIN_TELEMETRY_PERIOD_MS;s.telem_period_ms=per;s.telem_last_ms=HAL_GetTick();ack(id,AMR_OK);break;}default:ack(id,AMR_ERR_UNKNOWN_MSG);break;}}
static void on_connect(uint32_t ip,uint16_t port){(void)ip;(void)port;amr_parser_reset(&s.parser);s.last_rx_ms=HAL_GetTick();s.comm_timeout=0;s.telem_period_ms=0;amr_on_client(1);}
static void on_data(const uint8_t*d,uint16_t n){amr_parser_feed(&s.parser,d,n);}
static void on_disconnect(void){s.telem_period_ms=0;stop();amr_on_client(0);}
int amr_link_init(void){memset(&s,0,sizeof(s));amr_parser_init(&s.parser,frame,NULL);static const tcp_server_handlers_t h={on_connect,on_data,on_disconnect};return tcp_server_start(AMR_TCP_PORT,&h);}
void amr_link_process(uint32_t now){if(!tcp_server_is_connected())return;if(!s.comm_timeout&&(now-s.last_rx_ms)>AMR_CMD_TIMEOUT_MS){s.comm_timeout=1;stop();amr_on_comm_timeout();}if(s.telem_period_ms&&(now-s.telem_last_ms)>=s.telem_period_ms){s.telem_last_ms=now;amr_status_t st;amr_link_get_status(&st);amr_link_send(AMR_MSG_TELEMETRY,&st,sizeof(st));}}
