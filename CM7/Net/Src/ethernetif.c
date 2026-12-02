#include "stm32h7xx_hal.h"
#include <string.h>
#include "lwip/opt.h"
#include "lwip/mem.h"
#include "lwip/memp.h"
#include "lwip/pbuf.h"
#include "lwip/netif.h"
#include "lwip/etharp.h"
#include "netif/ethernet.h"
#include "ethernetif.h"
#include "net_config.h"
extern ETH_HandleTypeDef heth;
#define IFNAME0 's'
#define IFNAME1 't'
#define ADDR_IN_DTCM(a) (((uint32_t)(a)>=0x20000000UL)&&((uint32_t)(a)<0x20020000UL))
#define ADDR_IN_ITCM(a) ((uint32_t)(a)<0x00010000UL)
typedef struct{struct pbuf_custom pbuf_custom;uint8_t buff[(ETH_RX_BUFFER_SIZE+31u)&~31u] __ALIGNED(32);}RxBuff_t;
__attribute__((section(".Rx_PoolSection"))) extern u8_t memp_memory_RX_POOL_base[];
LWIP_MEMPOOL_DECLARE(RX_POOL,ETH_RX_BUFFER_CNT,sizeof(RxBuff_t),"Zero-copy RX PBUF pool")
typedef enum{RX_ALLOC_OK=0,RX_ALLOC_ERROR}rx_alloc_status_t;
static volatile rx_alloc_status_t s_rx_alloc_status=RX_ALLOC_OK;static ETH_TxPacketConfig s_txcfg;static lan8742_t s_phy;static lan8742_link_t s_phy_state=LAN8742_LINK_DOWN;static ethernetif_stats_t s_stats;
static void pbuf_free_custom(struct pbuf*p);
static inline int dcache_on(void){return(SCB->CCR&SCB_CCR_DC_Msk)!=0u;}
static void dcache_clean(const void*a,uint32_t len){if(!dcache_on()||!len)return;uint32_t start=(uint32_t)a&~31u,end=((uint32_t)a+len+31u)&~31u;SCB_CleanDCache_by_Addr((uint32_t*)start,(int32_t)(end-start));}
static err_t low_level_init(struct netif*n){if(heth.gState==HAL_ETH_STATE_RESET)return ERR_IF;n->hwaddr_len=ETH_HWADDR_LEN;memcpy(n->hwaddr,heth.Init.MACAddr,ETH_HWADDR_LEN);n->mtu=1500;n->flags|=NETIF_FLAG_BROADCAST|NETIF_FLAG_ETHARP;LWIP_MEMPOOL_INIT(RX_POOL);memset(&s_txcfg,0,sizeof(s_txcfg));s_txcfg.Attributes=ETH_TX_PACKETS_FEATURES_CSUM|ETH_TX_PACKETS_FEATURES_CRCPAD;s_txcfg.ChecksumCtrl=ETH_CHECKSUM_IPHDR_PAYLOAD_INSERT_PHDR_CALC;s_txcfg.CRCPadCtrl=ETH_CRC_PAD_INSERT;(void)lan8742_init(&s_phy,&heth);return ERR_OK;}
static int pbuf_needs_copy(const struct pbuf*p){uint32_t n=0;for(const struct pbuf*q=p;q;q=q->next){if(ADDR_IN_DTCM(q->payload)||ADDR_IN_ITCM(q->payload))return 1;if(++n>ETH_TX_DESC_CNT)return 1;}return 0;}
static err_t low_level_output(struct netif*n,struct pbuf*p){ETH_BufferTypeDef txbuf[ETH_TX_DESC_CNT];struct pbuf*send;uint32_t i=0;(void)n;if(heth.gState!=HAL_ETH_STATE_STARTED)return ERR_IF;(void)HAL_ETH_ReleaseTxPacket(&heth);if(pbuf_needs_copy(p)){send=pbuf_alloc(PBUF_RAW,p->tot_len,PBUF_RAM);if(!send){s_stats.tx_errors++;return ERR_MEM;}if(pbuf_copy(send,p)!=ERR_OK){pbuf_free(send);s_stats.tx_errors++;return ERR_MEM;}s_stats.tx_copied++;}else{send=p;pbuf_ref(send);}memset(txbuf,0,sizeof(txbuf));for(struct pbuf*q=send;q;q=q->next,i++){txbuf[i].buffer=(uint8_t*)q->payload;txbuf[i].len=q->len;if(i>0)txbuf[i-1].next=&txbuf[i];dcache_clean(q->payload,q->len);}s_txcfg.Length=send->tot_len;s_txcfg.TxBuffer=txbuf;s_txcfg.pData=send;heth.ErrorCode=HAL_ETH_ERROR_NONE;if(HAL_ETH_Transmit(&heth,&s_txcfg,ETH_TX_TIMEOUT_MS)!=HAL_OK){s_stats.tx_errors++;if(heth.ErrorCode&(HAL_ETH_ERROR_BUSY|HAL_ETH_ERROR_PARAM))pbuf_free(send);return ERR_IF;}(void)HAL_ETH_ReleaseTxPacket(&heth);s_stats.tx_frames++;return ERR_OK;}
void HAL_ETH_TxFreeCallback(uint32_t*buff){pbuf_free((struct pbuf*)buff);}
static void pbuf_free_custom(struct pbuf*p){struct pbuf_custom*pc=(struct pbuf_custom*)p;LWIP_MEMPOOL_FREE(RX_POOL,pc);if(s_rx_alloc_status==RX_ALLOC_ERROR)s_rx_alloc_status=RX_ALLOC_OK;}
void HAL_ETH_RxAllocateCallback(uint8_t**buff){struct pbuf_custom*p=LWIP_MEMPOOL_ALLOC(RX_POOL);if(p){*buff=(uint8_t*)p+offsetof(RxBuff_t,buff);p->custom_free_function=pbuf_free_custom;pbuf_alloced_custom(PBUF_RAW,0,PBUF_REF,p,*buff,ETH_RX_BUFFER_SIZE);}else{s_rx_alloc_status=RX_ALLOC_ERROR;s_stats.rx_alloc_fail++;*buff=NULL;}}
void HAL_ETH_RxLinkCallback(void**pStart,void**pEnd,uint8_t*buff,uint16_t Length){struct pbuf**a=(struct pbuf**)pStart,**z=(struct pbuf**)pEnd;struct pbuf*p=(struct pbuf*)(buff-offsetof(RxBuff_t,buff));p->next=NULL;p->tot_len=0;p->len=Length;if(!*a)*a=p;else(*z)->next=p;*z=p;for(p=*a;p;p=p->next)p->tot_len+=Length;if(dcache_on())SCB_InvalidateDCache_by_Addr((uint32_t*)buff,(int32_t)((Length+31u)&~31u));}
void ethernetif_input(struct netif*n){if(heth.gState!=HAL_ETH_STATE_STARTED)return;(void)HAL_ETH_ReleaseTxPacket(&heth);for(uint32_t i=0;i<16;i++){struct pbuf*p=NULL;if(s_rx_alloc_status!=RX_ALLOC_OK)break;if(HAL_ETH_ReadData(&heth,(void**)&p)!=HAL_OK||!p)break;s_stats.rx_frames++;if(n->input(p,n)!=ERR_OK)pbuf_free(p);}}
void ethernetif_link_check(struct netif*n){if(!s_phy.ready){if(lan8742_init(&s_phy,&heth)!=0){s_phy_state=LAN8742_ERR;return;}}lan8742_link_t st=lan8742_get_link(&s_phy);s_phy_state=st;int up=st>=LAN8742_100_FULL;if(up&&!netif_is_link_up(n)){ETH_MACConfigTypeDef mac;if(HAL_ETH_GetMACConfig(&heth,&mac)!=HAL_OK)return;mac.Speed=(st==LAN8742_100_FULL||st==LAN8742_100_HALF)?ETH_SPEED_100M:ETH_SPEED_10M;mac.DuplexMode=(st==LAN8742_100_FULL||st==LAN8742_10_FULL)?ETH_FULLDUPLEX_MODE:ETH_HALFDUPLEX_MODE;if(HAL_ETH_SetMACConfig(&heth,&mac)!=HAL_OK)return;if(HAL_ETH_Start(&heth)!=HAL_OK)return;netif_set_link_up(n);}else if(!up&&netif_is_link_up(n)){(void)HAL_ETH_Stop(&heth);netif_set_link_down(n);}}
lan8742_link_t ethernetif_phy_state(void){return s_phy_state;} const ethernetif_stats_t*ethernetif_get_stats(void){return &s_stats;}
err_t ethernetif_init(struct netif*n){LWIP_ASSERT("netif != NULL",(n!=NULL));
#if LWIP_NETIF_HOSTNAME
n->hostname="amr-stm32h747";
#endif
n->name[0]=IFNAME0;n->name[1]=IFNAME1;n->output=etharp_output;n->linkoutput=low_level_output;return low_level_init(n);}
