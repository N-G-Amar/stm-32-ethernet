#ifndef LAN8742_DRV_H
#define LAN8742_DRV_H
#include "stm32h7xx_hal.h"
#include <stdint.h>
#define LAN8742_BCR 0x00u
#define LAN8742_BSR 0x01u
#define LAN8742_PHYID1 0x02u
#define LAN8742_PHYID2 0x03u
#define LAN8742_ANAR 0x04u
#define LAN8742_SMR 0x12u
#define LAN8742_ISFR 0x1Du
#define LAN8742_IMR 0x1Eu
#define LAN8742_PHYSCSR 0x1Fu
#define LAN8742_BCR_SOFT_RESET 0x8000u
#define LAN8742_BCR_SPEED_100 0x2000u
#define LAN8742_BCR_AUTONEG_EN 0x1000u
#define LAN8742_BCR_POWER_DOWN 0x0800u
#define LAN8742_BCR_ISOLATE 0x0400u
#define LAN8742_BCR_RESTART_AN 0x0200u
#define LAN8742_BCR_FULL_DUPLEX 0x0100u
#define LAN8742_BSR_LINK_UP 0x0004u
#define LAN8742_BSR_AN_COMPLETE 0x0020u
#define LAN8742_PHYSCSR_AN_DONE 0x1000u
#define LAN8742_PHYSCSR_SPEED_MASK 0x001Cu
#define LAN8742_PHYSCSR_10_HD 0x0004u
#define LAN8742_PHYSCSR_10_FD 0x0014u
#define LAN8742_PHYSCSR_100_HD 0x0008u
#define LAN8742_PHYSCSR_100_FD 0x0018u
#define LAN8742_SMR_ADDR_MASK 0x001Fu
#define LAN8742_PHYID1_SMSC 0x0007u
typedef enum {
    LAN8742_ERR=-1, LAN8742_LINK_DOWN=0, LAN8742_AUTONEG_PENDING=1,
    LAN8742_100_FULL=2, LAN8742_100_HALF=3, LAN8742_10_FULL=4, LAN8742_10_HALF=5
} lan8742_link_t;
typedef struct { ETH_HandleTypeDef *heth; uint32_t addr; uint8_t ready; } lan8742_t;
int32_t lan8742_init(lan8742_t *phy, ETH_HandleTypeDef *heth);
lan8742_link_t lan8742_get_link(lan8742_t *phy);
int32_t lan8742_restart_autoneg(lan8742_t *phy);
int32_t lan8742_read(lan8742_t *phy, uint32_t reg, uint32_t *val);
int32_t lan8742_write(lan8742_t *phy, uint32_t reg, uint32_t val);
const char *lan8742_link_str(lan8742_link_t l);
#endif
