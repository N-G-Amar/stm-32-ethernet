/**
 * @file    amr_link.h
 * @brief   AMR command/telemetry layer on top of tcp_server + amr_proto.
 *
 * Override the weak hooks below in your motor-control code (or forward them
 * to the CM4 through shared memory + HSEM).
 */
#ifndef AMR_LINK_H
#define AMR_LINK_H

#include <stdint.h>
#include "amr_proto.h"

#ifndef AMR_MAX_LIN_VEL
#define AMR_MAX_LIN_VEL   2.0f
#endif
#ifndef AMR_MAX_ANG_VEL
#define AMR_MAX_ANG_VEL   4.0f
#endif
#define AMR_MIN_TELEMETRY_PERIOD_MS  10u

int  amr_link_init(void);
void amr_link_process(uint32_t now_ms);
void amr_link_get_status(amr_status_t *st);
int  amr_link_send(uint8_t msg_id, const void *payload, uint16_t len);

void amr_on_cmd_vel(float v_mps, float w_radps);
void amr_on_estop(uint8_t engaged);
void amr_on_comm_timeout(void);
void amr_on_client(uint8_t connected);

#endif /* AMR_LINK_H */
