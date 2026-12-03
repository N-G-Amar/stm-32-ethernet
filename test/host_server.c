/* Host build of the firmware protocol layer (amr_link.c + amr_proto.c) behind a
 * POSIX implementation of tcp_server.h — lets you test the PC client without the board.
 *   (from repo root) gcc -I test/stubs -I CM7/Net/Inc test/host_server.c CM7/Net/Src/amr_link.c CM7/Net/Src/amr_proto.c -o host_server */
#include "tcp_server.h"
#include "amr_link.h"
#include "net_config.h"
#include <arpa/inet.h>
#include <netinet/tcp.h>
#include <stdio.h>
#include <string.h>
#include <sys/select.h>
#include <time.h>
#include <unistd.h>

static int lfd = -1, cfd = -1;
static tcp_server_handlers_t H;

uint32_t HAL_GetTick(void) {
    struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint32_t)(ts.tv_sec * 1000u + ts.tv_nsec / 1000000u);
}
int tcp_server_start(uint16_t port, const tcp_server_handlers_t *h) {
    H = *h; int one = 1;
    lfd = socket(AF_INET, SOCK_STREAM, 0);
    setsockopt(lfd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
    struct sockaddr_in a = { .sin_family = AF_INET, .sin_port = htons(port), .sin_addr.s_addr = htonl(INADDR_LOOPBACK) };
    if (bind(lfd, (void *)&a, sizeof a) || listen(lfd, 1)) return -1;
    return 0;
}
int tcp_server_send(const uint8_t *d, uint16_t n) { return (cfd >= 0 && send(cfd, d, n, 0) == n) ? 0 : -1; }
int tcp_server_is_connected(void) { return cfd >= 0; }
void tcp_server_kick(void) { if (cfd >= 0) { close(cfd); cfd = -1; H.on_disconnect(); } }

void amr_on_cmd_vel(float v, float w) { printf("[fw] cmd_vel v=%.3f w=%.3f\n", v, w); fflush(stdout); }
void amr_on_comm_timeout(void)        { printf("[fw] COMM TIMEOUT -> motors stopped\n"); fflush(stdout); }
void amr_on_client(uint8_t c)         { printf("[fw] client %s\n", c ? "connected" : "disconnected"); fflush(stdout); }

int main(void) {
    if (amr_link_init() != 0) { perror("start"); return 1; }
    printf("[fw] host server on 127.0.0.1:%u\n", AMR_TCP_PORT); fflush(stdout);
    for (;;) {
        fd_set rs; FD_ZERO(&rs); FD_SET(lfd, &rs); if (cfd >= 0) FD_SET(cfd, &rs);
        struct timeval tv = { 0, 5000 };
        select((cfd > lfd ? cfd : lfd) + 1, &rs, 0, 0, &tv);
        if (FD_ISSET(lfd, &rs)) {
            int n = accept(lfd, 0, 0), one = 1;
            setsockopt(n, IPPROTO_TCP, TCP_NODELAY, &one, sizeof one);
            if (cfd >= 0) tcp_server_kick();
            cfd = n; H.on_connect(0, 0);
        }
        if (cfd >= 0 && FD_ISSET(cfd, &rs)) {
            uint8_t b[1500]; ssize_t n = recv(cfd, b, sizeof b, 0);
            if (n <= 0) tcp_server_kick(); else H.on_data(b, (uint16_t)n);
        }
        amr_link_process(HAL_GetTick());
    }
}
