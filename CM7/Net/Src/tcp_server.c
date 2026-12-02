#include "tcp_server.h"
#include "net_config.h"
#include "lwip/tcp.h"
#include "lwip/ip_addr.h"
static struct tcp_pcb*s_listen,*s_client;static tcp_server_handlers_t s_h;static uint8_t s_in_recv,s_kick_pending;
static void detach(struct tcp_pcb*p){tcp_arg(p,NULL);tcp_recv(p,NULL);tcp_sent(p,NULL);tcp_err(p,NULL);tcp_poll(p,NULL,0);}
static void notify(void){s_client=NULL;s_kick_pending=0;if(s_h.on_disconnect)s_h.on_disconnect();}
static err_t closec(struct tcp_pcb*p){detach(p);notify();if(tcp_close(p)!=ERR_OK){tcp_abort(p);return ERR_ABRT;}return ERR_OK;}
static void errcb(void*a,err_t e){(void)a;(void)e;notify();}
static err_t recvcb(void*a,struct tcp_pcb*p,struct pbuf*b,err_t e){(void)a;if(!b)return closec(p);if(e!=ERR_OK){pbuf_free(b);return e;}s_in_recv=1;for(struct pbuf*q=b;q;q=q->next)if(s_h.on_data)s_h.on_data((const uint8_t*)q->payload,q->len);s_in_recv=0;tcp_recved(p,b->tot_len);pbuf_free(b);if(s_kick_pending){detach(p);notify();tcp_abort(p);return ERR_ABRT;}return ERR_OK;}
static err_t pollcb(void*a,struct tcp_pcb*p){(void)a;tcp_output(p);return ERR_OK;}
static err_t acceptcb(void*a,struct tcp_pcb*n,err_t e){(void)a;if(e!=ERR_OK||!n)return ERR_VAL;if(s_client){struct tcp_pcb*old=s_client;detach(old);notify();tcp_abort(old);}s_client=n;tcp_setprio(n,TCP_PRIO_MAX);tcp_arg(n,NULL);tcp_recv(n,recvcb);tcp_err(n,errcb);tcp_poll(n,pollcb,2);tcp_nagle_disable(n);ip_set_option(n,SOF_KEEPALIVE);n->keep_idle=AMR_KEEPALIVE_IDLE_MS;n->keep_intvl=AMR_KEEPALIVE_INTVL_MS;n->keep_cnt=AMR_KEEPALIVE_CNT;if(s_h.on_connect)s_h.on_connect(ip4_addr_get_u32(ip_2_ip4(&n->remote_ip)),n->remote_port);return ERR_OK;}
int tcp_server_start(uint16_t port,const tcp_server_handlers_t*h){if(h)s_h=*h;struct tcp_pcb*p=tcp_new_ip_type(IPADDR_TYPE_V4);if(!p)return-1;ip_set_option(p,SOF_REUSEADDR);if(tcp_bind(p,IP4_ADDR_ANY,port)!=ERR_OK){tcp_close(p);return-2;}s_listen=tcp_listen_with_backlog(p,1);if(!s_listen){tcp_close(p);return-3;}tcp_accept(s_listen,acceptcb);return 0;}
int tcp_server_send(const uint8_t*d,uint16_t n){if(!s_client)return-1;if(tcp_sndbuf(s_client)<n||tcp_sndqueuelen(s_client)>=(TCP_SND_QUEUELEN-1))return-2;if(tcp_write(s_client,d,n,TCP_WRITE_FLAG_COPY)!=ERR_OK)return-3;if(!s_in_recv)tcp_output(s_client);return 0;}
int tcp_server_is_connected(void){return s_client!=NULL;}
void tcp_server_kick(void){if(!s_client)return;if(s_in_recv){s_kick_pending=1;return;}struct tcp_pcb*p=s_client;detach(p);notify();tcp_abort(p);}
