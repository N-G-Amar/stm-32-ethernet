#ifndef TCP_SERVER_H
#define TCP_SERVER_H
#include <stdint.h>
typedef struct {
    void (*on_connect)(uint32_t remote_ip_be, uint16_t remote_port);
    void (*on_data)(const uint8_t *data, uint16_t len);
    void (*on_disconnect)(void);
} tcp_server_handlers_t;
int tcp_server_start(uint16_t port, const tcp_server_handlers_t *h);
int tcp_server_send(const uint8_t *data, uint16_t len);
int tcp_server_is_connected(void);
void tcp_server_kick(void);
#endif
