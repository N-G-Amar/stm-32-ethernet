/**
 * @file    amr_proto.h
 * @brief   AMR PC <-> STM32 framing over TCP. Portable C.
 */
#ifndef AMR_PROTO_H
#define AMR_PROTO_H

#include <stdint.h>
#include <stddef.h>

#define AMR_SOF0            0xAAu
#define AMR_SOF1            0x55u
#define AMR_HDR_LEN         6u
#define AMR_CRC_LEN         2u
#define AMR_MAX_PAYLOAD     256u
#define AMR_MAX_FRAME       (AMR_HDR_LEN + AMR_MAX_PAYLOAD + AMR_CRC_LEN)

#define AMR_MSG_PING            0x01u
#define AMR_MSG_CMD_VEL         0x10u
#define AMR_MSG_ESTOP           0x11u
#define AMR_MSG_GET_STATUS      0x20u
#define AMR_MSG_SET_TELEMETRY   0x21u

#define AMR_MSG_PONG            0x81u
#define AMR_MSG_ACK             0x90u
#define AMR_MSG_STATUS          0xA0u
#define AMR_MSG_TELEMETRY       0xB0u
#define AMR_MSG_NACK             0xFFu

#define AMR_OK                  0u
#define AMR_ERR_LEN             1u
#define AMR_ERR_UNKNOWN_MSG     2u
#define AMR_ERR_ESTOP_ACTIVE    3u
#define AMR_ERR_RANGE           4u

#pragma pack(push, 1)
typedef struct {
    uint32_t uptime_ms;
    uint32_t rx_frames;
    uint32_t crc_errors;
    uint32_t tx_drops;
    float    v_cmd;
    float    w_cmd;
    uint8_t  estop;
    uint8_t  comm_timeout;
    uint8_t  link;
    uint8_t  reserved;
} amr_status_t;
#pragma pack(pop)

typedef void (*amr_frame_cb)(void *ctx, uint8_t msg_id, uint8_t seq,
                             const uint8_t *payload, uint16_t len);

typedef struct {
    uint8_t      state;
    uint8_t      msg_id;
    uint8_t      seq;
    uint16_t     len;
    uint16_t     idx;
    uint16_t     crc_rx;
    uint8_t      buf[AMR_MAX_PAYLOAD];
    uint32_t     frames_ok;
    uint32_t     crc_errors;
    uint32_t     len_errors;
    amr_frame_cb cb;
    void        *ctx;
} amr_parser_t;

void amr_parser_init(amr_parser_t *p, amr_frame_cb cb, void *ctx);
void amr_parser_reset(amr_parser_t *p);
void amr_parser_feed(amr_parser_t *p, const uint8_t *data, size_t n);
size_t amr_frame_build(uint8_t *out, size_t out_size, uint8_t msg_id, uint8_t seq,
                       const void *payload, uint16_t len);
uint16_t amr_crc16(uint16_t crc, const uint8_t *data, size_t n);

#endif /* AMR_PROTO_H */
