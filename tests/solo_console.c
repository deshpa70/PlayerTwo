/* Exercise the real firmware state machine with a fake clock and one UART. */
#include <assert.h>

#define main firmware_main
#include "../console/main.c"
#undef main

uart_inst_t mock_uart0 = {0}, mock_uart1 = {1};
static uint64_t clock_us = 1000000;
static uint8_t rx[PP_FRAME_LEN];
static size_t rx_pos = sizeof rx;
static unsigned effects[256];
static bool menu_ready_visible, cpu_visible;

uint64_t time_us_64(void) { return clock_us; }
uint32_t time_us_32(void) { return (uint32_t)clock_us; }
void gpio_set_function(unsigned pin, unsigned function) { (void)pin; (void)function; }
void multicore_launch_core1(void (*entry)(void)) { (void)entry; }

unsigned uart_init(uart_inst_t *uart, unsigned baud) {
    assert(uart == CTRL1_UART && baud == PP_BAUD);
    return baud;
}
void uart_set_format(uart_inst_t *uart, unsigned bits, unsigned stop, unsigned parity) {
    assert(uart == CTRL1_UART && bits == 8 && stop == 1 && parity == 0);
}
void uart_set_fifo_enabled(uart_inst_t *uart, bool enabled) {
    assert(uart == CTRL1_UART && enabled);
}
bool uart_is_readable(uart_inst_t *uart) {
    assert(uart == CTRL1_UART);
    return rx_pos < sizeof rx;
}
char uart_getc(uart_inst_t *uart) {
    assert(uart_is_readable(uart));
    return (char)rx[rx_pos++];
}
void uart_write_blocking(uart_inst_t *uart, const uint8_t *data, size_t size) {
    assert(uart == CTRL1_UART && size == PP_FRAME_LEN);
    assert(data[0] == PP_SOF && data[5] == pp_crc8(data + 1, 4));
    if (data[1] == PP_HAPTIC) {
        effects[data[2]]++;
    }
}

void hub75_init(void) {}
void hub75_clear(void) {}
void hub75_present(void) {}
void hub75_core1_entry(void) {}
void hub75_pixel(int x, int y, uint8_t c) { (void)x; (void)y; (void)c; }
void hub75_rect(int x, int y, int w, int h, uint8_t c) {
    (void)x; (void)y; (void)w; (void)h; (void)c;
}
void tft_init(void) {}
void tft_fill_rect(int x, int y, int w, int h, uint16_t c) {
    (void)x; (void)y; (void)w; (void)h; (void)c;
}
void tft_text(int x, int y, const char *text, int scale, uint16_t fg, uint16_t bg) {
    (void)x; (void)y; (void)scale; (void)fg; (void)bg;
    menu_ready_visible |= strstr(text, "READY") != NULL;
    cpu_visible |= strstr(text, "CPU") != NULL;
}

static void tick_with_tilt(int16_t tilt, uint64_t elapsed_us) {
    clock_us += elapsed_us;
    pp_encode(rx, PP_TILT, (uint8_t)tilt, (uint8_t)((uint16_t)tilt >> 8), 0);
    rx_pos = 0;
    poll_controller();
    assert(rx_pos == sizeof rx);
    game_tick(clock_us);
}

static void check_solo_start(void) {
    uart_setup();
    tick_with_tilt(0, TICK_US);
    ui_update(clock_us);
    assert(state == ST_MENU && menu_ready_visible && cpu_visible);

    for (unsigned i = 0; i < 12; i++) {
        tick_with_tilt(400, 100000);
        assert(state == ST_MENU);
    }
    for (unsigned i = 0; i < 4; i++) {
        tick_with_tilt(600, 100000);
        assert(state == ST_MENU);
    }
    tick_with_tilt(0, 100000);
    tick_with_tilt(600, 100000);
    assert(state == ST_MENU);
    for (unsigned i = 0; i < 12 && state == ST_MENU; i++) {
        tick_with_tilt(600, 100000);
    }
    assert(state == ST_PLAYING && score[0] == 0 && score[1] == 0);
    puts("PASS: one-controller start, interrupted gesture, and TFT ready/CPU labels");
}

static void check_cpu_and_reconnect(void) {
    // The CPU has room to move toward the ball without a collision.
    paddle_y[1] = 0;
    serve_until_us = 0;
    by = MATRIX_H - 2;
    bvx = BALL_SPEED_START;
    const float player_before = paddle_y[0];
    tick_with_tilt(-3000, TICK_US);
    assert(state == ST_PLAYING && paddle_y[0] < player_before);
    assert(paddle_y[1] > 0 && paddle_y[1] < MATRIX_H - PADDLE_H);

    // A whole link timeout can occur between two game ticks.
    const float ball_before = bx;
    tick_with_tilt(0, LINK_TIMEOUT_US + 1);
    assert(state == ST_PAUSED && bx == ball_before);
    for (unsigned i = 0; i < 4; i++) {
        tick_with_tilt(0, 100000);
        assert(state == ST_PAUSED && bx == ball_before);
    }
    for (unsigned i = 0; i < 15 && state == ST_PAUSED; i++) {
        tick_with_tilt(0, 100000);
    }
    assert(state == ST_PLAYING && bx == ball_before);

    clock_us += LINK_TIMEOUT_US + 1;
    game_tick(clock_us);
    assert(state == ST_PAUSED && bx == ball_before);
    puts("PASS: CPU paddle, human tilt, and one-controller pause/recovery");
}

static void check_haptic_routing(void) {
    new_game(clock_us);
    serve_until_us = 0;
    bx = PADDLE_W + 0.5f;
    by = paddle_y[0] + 3;
    bvx = -1;
    bvy = 0;
    step_ball(clock_us);
    assert(bvx > 0 && effects[FX_HIT] == 1);

    bx = MATRIX_W - PADDLE_W - 2.5f;
    by = paddle_y[1] + 3;
    bvx = 1;
    bvy = 0;
    step_ball(clock_us);
    assert(bvx < 0 && effects[FX_HIT] == 1 && hits_game == 2);
    puts("PASS: human return vibrates, CPU return stays silent");
}

static void check_scoring(void) {
    new_game(clock_us);
    for (unsigned i = 0; i < WIN_SCORE; i++) {
        serve_until_us = 0;
        bx = MATRIX_W + 2;
        bvx = 1.0f;
        step_ball(clock_us);
    }
    assert(state == ST_GAMEOVER && winner == 0 && score[0] == WIN_SCORE);
    assert(stats.games == 1 && stats.p1_wins == 1 && effects[FX_WIN] == 1);

    new_game(clock_us);
    for (unsigned i = 0; i < WIN_SCORE; i++) {
        serve_until_us = 0;
        bx = -4;
        bvx = -1.0f;
        step_ball(clock_us);
    }
    assert(state == ST_GAMEOVER && winner == 1 && score[1] == WIN_SCORE);
    assert(stats.games == 2 && stats.cpu_wins == 1 && effects[FX_LOSE] == 1);
    puts("PASS: player and CPU victories, RAM stats, and player-only haptics");
}

static void check_return_to_menu(void) {
    for (unsigned i = 0; i < 32 && state == ST_GAMEOVER; i++) {
        tick_with_tilt(-600, 100000);
    }
    assert(state == ST_MENU);
    for (unsigned i = 0; i < 12; i++) {
        tick_with_tilt(-600, 100000);
        assert(state == ST_MENU);
    }
    tick_with_tilt(0, 100000);
    for (unsigned i = 0; i < 12 && state == ST_MENU; i++) {
        tick_with_tilt(-600, 100000);
    }
    assert(state == ST_PLAYING && score[0] == 0 && score[1] == 0);
    puts("PASS: return to menu and release-before-restart gesture");
}

int main(void) {
    check_solo_start();
    check_cpu_and_reconnect();
    check_haptic_routing();
    check_scoring();
    check_return_to_menu();
    return 0;
}
