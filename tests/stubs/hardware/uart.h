#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct { unsigned id; } uart_inst_t;
extern uart_inst_t mock_uart0, mock_uart1;
#define uart0 (&mock_uart0)
#define uart1 (&mock_uart1)
#define UART_FUNCSEL_NUM(uart, pin) 2u
#define UART_PARITY_NONE 0

unsigned uart_init(uart_inst_t *uart, unsigned baud);
void uart_set_format(uart_inst_t *uart, unsigned bits, unsigned stop, unsigned parity);
void uart_set_fifo_enabled(uart_inst_t *uart, bool enabled);
bool uart_is_readable(uart_inst_t *uart);
char uart_getc(uart_inst_t *uart);
void uart_write_blocking(uart_inst_t *uart, const uint8_t *data, size_t size);
