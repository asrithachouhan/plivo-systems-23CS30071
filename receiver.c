#include <arpa/inet.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
#include <stdlib.h>

#define MAX_FRAMES 15000
#define PAYLOAD_SIZE 160

static int delivered[MAX_FRAMES] = {0};

int main(void) {
    int in_fd = socket(AF_INET, SOCK_DGRAM, 0);
    struct sockaddr_in in_addr = {0};
    in_addr.sin_family = AF_INET;
    in_addr.sin_port = htons(47002);
    in_addr.sin_addr.s_addr = inet_addr("127.0.0.1");
    if (bind(in_fd, (struct sockaddr *)&in_addr, sizeof in_addr) < 0) {
        perror("bind 47002");
        return 1;
    }

    int out_fd = socket(AF_INET, SOCK_DGRAM, 0);
    struct sockaddr_in player = {0};
    player.sin_family = AF_INET;
    player.sin_port = htons(47020);
    player.sin_addr.s_addr = inet_addr("127.0.0.1");

    unsigned char buf[1024];
    unsigned char out_buf[1024];

    for (;;) {
        ssize_t n = recvfrom(in_fd, buf, sizeof buf, 0, NULL, NULL);
        if (n >= 4 + PAYLOAD_SIZE) {
            uint32_t seq;
            memcpy(&seq, buf, 4);
            seq = ntohl(seq);

            if (seq < MAX_FRAMES) {
                // 1. Deliver main payload immediately if not already delivered
                if (!delivered[seq]) {
                    uint32_t net_seq = htonl(seq);
                    memcpy(out_buf, &net_seq, 4);
                    memcpy(out_buf + 4, buf + 4, PAYLOAD_SIZE);
                    sendto(out_fd, out_buf, 4 + PAYLOAD_SIZE, 0, (struct sockaddr *)&player, sizeof player);
                    delivered[seq] = 1;
                }

                // 2. Extract and deliver the companion FEC payload (seq - 1) if present and not delivered
                if (n >= 4 + PAYLOAD_SIZE + PAYLOAD_SIZE) {
                    uint32_t prev_seq = seq - 1;
                    if (prev_seq < MAX_FRAMES && !delivered[prev_seq]) {
                        uint32_t net_prev_seq = htonl(prev_seq);
                        memcpy(out_buf, &net_prev_seq, 4);
                        memcpy(out_buf + 4, buf + 4 + PAYLOAD_SIZE, PAYLOAD_SIZE);
                        sendto(out_fd, out_buf, 4 + PAYLOAD_SIZE, 0, (struct sockaddr *)&player, sizeof player);
                        delivered[prev_seq] = 1;
                    }
                }
            }
        }
    }
    return 0;
}