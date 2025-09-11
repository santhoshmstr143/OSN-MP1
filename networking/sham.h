#ifndef SHAM_H
#define SHAM_H

#include <stdint.h>

#define SHAM_DATA_MAXLEN 1024
#define SHAM_SYN 0x1
#define SHAM_ACK 0x2
#define SHAM_FIN 0x4
#define SHAM_DEFAULT_WINDOW 8192
#define SHAM_FILENAME 0x08  

struct sham_header {
    uint32_t seq_num;
    uint32_t ack_num;
    uint16_t flags;
    uint16_t window_size;
} __attribute__((packed));

#endif
