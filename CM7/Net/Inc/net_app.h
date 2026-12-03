/**
 * @file    net_app.h
 * @brief   Top-level network bring-up + main-loop service for the AMR link.
 *
 * main.c usage (already done in CM7/Core/Src/main.c of this project):
 *
 *   USER CODE BEGIN 1       ->  eth_mpu_config();        // before caches are enabled
 *   USER CODE BEGIN SysInit ->  eth_d2sram_clk_enable(); // after boot sync, before MX_ETH_Init
 *   USER CODE BEGIN 2       ->  net_app_init();          // after MX_ETH_Init()
 *   while(1) USER CODE      ->  net_app_process();       // as often as possible
 */
#ifndef NET_APP_H
#define NET_APP_H

#include <stdint.h>
#include "lwip/netif.h"

void           net_app_init(void);
void           net_app_process(void);
struct netif  *net_app_netif(void);

#endif /* NET_APP_H */
