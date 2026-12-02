#ifndef NET_APP_H
#define NET_APP_H
#include <stdint.h>
#include "lwip/netif.h"
void net_app_init(void);
void net_app_process(void);
struct netif *net_app_netif(void);
#endif
