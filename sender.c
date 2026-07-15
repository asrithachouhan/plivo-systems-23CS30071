#include <arpa/inet.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
#include <stdlib.h>

#define MAX_FRAMES 15000
#define PAYLOAD_SIZE 160

static unsigned char payload_cache[MAX_FRAMES][PAYLOAD_SIZE];
static int has_cached[MAX_FRAMES] = {0};

int main(void) {
    int in_fd = socket(AF_INET, SOCK_DGRAM, 0);
    struct sockaddr_in in_addr = {0};
    in_addr.sin_family = AF_INET;
    in_addr.sin_port = htons(47010);
    in_addr.sin_addr.s_addr = inet_addr("127.0.0.1");
    if (bind(in_fd, (struct sockaddr *)&in_addr, sizeof in_addr) < 0) {
        perror("bind 47010");
        return 1;
    }

    int out_fd = socket(AF_INET, SOCK_DGRAM, 0);
    struct sockaddr_in relay = {0};
    relay.sin_family = AF_INET;
    relay.sin_port = htons(47001);
    relay.sin_addr.s_addr = inet_addr("127.0.0.1");

    unsigned char buf[1024];
    unsigned char send_buf[1024];

    for (;;) {
        ssize_t n = recvfrom(in_fd, buf, sizeof buf, 0, NULL, NULL);
        if (n >= 4 + PAYLOAD_SIZE) {
            uint32_t seq;
            memcpy(&seq, buf, 4);
            seq = ntohl(seq);

            if (seq < MAX_FRAMES) {
                // Cache current frame's payload
                memcpy(payload_cache[seq], buf + 4, PAYLOAD_SIZE);
                has_cached[seq] = 1;

                // Build packet: 4-byte big-endian seq + 160-byte payload
                uint32_t net_seq = htonl(seq);
                memcpy(send_buf, &net_seq, 4);
                memcpy(send_buf + 4, buf + 4, PAYLOAD_SIZE);
                size_t send_len = 4 + PAYLOAD_SIZE;

                // Protect 14 out of 15 packets to stay strictly below 2.00x overhead
                if (seq > 0 && (seq % 15 != 0) && has_cached[seq - 1]) {
                    memcpy(send_buf + send_len, payload_cache[seq - 1], PAYLOAD_SIZE);
                    send_len += PAYLOAD_SIZE;
                }

                sendto(out_fd, send_buf, send_len, 0, (struct sockaddr *)&relay, sizeof relay);
            }
        }
    }
    return 0;
}