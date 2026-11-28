#pragma once
#include <stdint.h>
#include <stdbool.h>

typedef struct {
    uint32_t magic;
    uint32_t games, p1_wins, p2_wins, best_rally, total_hits;
    uint32_t checksum;
} stats_t;

bool sd_init(void);
bool stats_load(stats_t *s);//returns false (and zeroes *s) if card missing/blank
bool stats_save(const stats_t *s);