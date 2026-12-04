//Player Two-shared UART protocol (controller<->console)
//fixed 6-byte frame:[SOF][type][a][b][seq][crc8 of type..seq]
#pragma once
#include <stdint.h>
#include <string.h>

#define PP_SOF 0xA5
#define PP_FRAME_LEN 6
#define PP_BAUD 115200

typedef enum {
    PP_TILT = 1,//controller->console:a|b<<8=int16 tilt in 1/100 degree
    PP_HAPTIC = 2,//console->controller:a=DRV2605L effect id
    PP_PING = 3,//console->controller:heartbeat
} pp_type_t;

//DRV2605L library effect IDs used by game
#define FX_HIT 12//triple click 100% for startup and bench test
#define FX_SCORE 14//strong buzz 100% for player paddle returns and goals
#define FX_WIN 10//double click 100%
#define FX_LOSE 47//buzz 100%

typedef struct { uint8_t type, a, b, seq; } pp_frame_t;
typedef struct { uint8_t buf[PP_FRAME_LEN]; uint8_t n; } pp_parser_t;

static inline uint8_t pp_crc8(const uint8_t *d, int n) {
    uint8_t c = 0;
    while (n--) {
        c ^= *d++;
        for (int i = 0; i < 8; i++) c = (c & 0x80) ? (uint8_t)((c << 1) ^ 0x07) : (uint8_t)(c << 1);
    }
    return c;
}

static inline void pp_encode(uint8_t out[PP_FRAME_LEN], uint8_t type, uint8_t a, uint8_t b, uint8_t seq) {
    out[0] = PP_SOF; out[1] = type; out[2] = a; out[3] = b; out[4] = seq;
    out[5] = pp_crc8(&out[1], 4);
}

//feed 1 received byte; returns true when valid frame decoded into *f
static inline bool pp_parse_byte(pp_parser_t *p, uint8_t byte, pp_frame_t *f) {
    if (p->n == 0 && byte != PP_SOF) return false;
    p->buf[p->n++] = byte;
    if (p->n < PP_FRAME_LEN) return false;

    if (pp_crc8(&p->buf[1], 4) == p->buf[5]) {
        f->type = p->buf[1]; f->a = p->buf[2]; f->b = p->buf[3]; f->seq = p->buf[4];
        p->n = 0;
        return true;
    }
    //bad CRC: resync on next SOF inside buf
    uint8_t i = 1;
    while (i < PP_FRAME_LEN && p->buf[i] != PP_SOF) i++;
    uint8_t rem = PP_FRAME_LEN - i;
    memmove(p->buf, &p->buf[i], rem);
    p->n = rem;
    return false;
}
