/**
 * @file    net_config.h
 * @brief   One place to tune the AMR Ethernet link (STM32H747I-DISCO, CM7).
 *
 * PC = TCP client, STM32 = TCP server.
 * Default: direct cable PC <-> board, static IPs.
 *   STM32 : 192.168.1.10 : 5000
 *   PC    : 192.168.1.100 / 255.255.255.0  (set manually on the PC NIC)
 */
#ifndef NET_CONFIG_H
#define NET_CONFIG_H

/* ---------------- IP configuration ---------------- */
#define NET_USE_DHCP            0       /* 1 = get IP from router, 0 = static below */

#define NET_IP_ADDR0            192
#define NET_IP_ADDR1            168
#define NET_IP_ADDR2            1
#define NET_IP_ADDR3            10

#define NET_NETMASK0            255
#define NET_NETMASK1            255
#define NET_NETMASK2            255
#define NET_NETMASK3            0

#define NET_GW_ADDR0            192
#define NET_GW_ADDR1            168
#define NET_GW_ADDR2            1
#define NET_GW_ADDR3            1

/* ---------------- TCP server ---------------- */
#define AMR_TCP_PORT            5000u

/* If no valid frame arrives from the PC for this long, amr_on_comm_timeout()
 * fires (stop the motors!). Set 0 to disable. The PC client sends CMD_VEL or
 * PING faster than this as a heartbeat. */
#define AMR_CMD_TIMEOUT_MS      500u

/* TCP keepalive: detects a PC that vanished without FIN (cable pulled, crash). */
#define AMR_KEEPALIVE_IDLE_MS   2000u
#define AMR_KEEPALIVE_INTVL_MS  1000u
#define AMR_KEEPALIVE_CNT       3u

/* ---------------- Polling ---------------- */
#define NET_LINK_POLL_MS        100u    /* PHY link check period */

/* ---------------- Memory map (must match linker + MPU) ----------------
 * D2 SRAM1 0x30000000 128K : left for CM4 (its 0x10000000 alias)
 * D2 SRAM2 0x30020000 128K : lwIP heap        (MPU: normal, non-cacheable)
 * D2 SRAM3 0x30040000  32K : ETH descriptors (first 256 B, MPU: device)
 *                            + RX buffer pool (MPU: normal, non-cacheable)
 */
#define NET_LWIP_HEAP_ADDR      0x30020000UL
#define NET_LWIP_HEAP_SIZE      (128UL * 1024UL)
#define NET_ETH_RAM_ADDR        0x30040000UL
#define NET_ETH_RAM_SIZE        (32UL * 1024UL)

/* Rx buffers handed to the ETH DMA (zero-copy pbufs) */
#define ETH_RX_BUFFER_SIZE      1536u
#define ETH_RX_BUFFER_CNT       12u

/* Blocking TX timeout */
#define ETH_TX_TIMEOUT_MS       20u

#endif /* NET_CONFIG_H */
