#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

uint64_t time_us_64(void);
uint32_t time_us_32(void);
void gpio_set_function(unsigned pin, unsigned function);
void gpio_pull_up(unsigned pin);
