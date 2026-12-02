#ifndef ETHERNETIF_H
#define ETHERNETIF_H
#include "lwip/err.h"
#include "lwip/netif.h"
#include "lan8742_drv.h"
err_t ethernetif_init(struct netif *netif);
void ethernetif_input(struct netif *netif);
void ethernetif_link_check(struct netif *netif);
lan8742_link_t ethernetif_phy_state(void);
typedef struct {
    uint32_t rx_frames;
    uint32_t tx_frames;
    uint32_t tx_errors;
    uint32_t tx_copied;
    uint32_t rx_alloc_fail;
} ethernetif_stats_t;
const ethernetif_stats_t *ethernetif_get_stats(void);
#endif
