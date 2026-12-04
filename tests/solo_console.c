/* Exercise the real firmware state machine with a fake clock and one UART. */
#include <assert.h>

#define main firmware_main
#include "../console/main.c"
#undef main

uart_inst_t mock_uart0 = {0}, mock_uart1 = {1};
static uint64_t clock_us = 1000000;
static uint8_t rx[PP_FRAME_LEN];
static size_t rx_pos = sizeof rx;
static unsigned rumble_count;
static bool menu_ready_visible, cpu_visible;
static bool split_score_visible, pause_visible, tilt_to_resume_visible;
static uint16_t tft_pixels[TFT_H][TFT_W];
static unsigned tft_draws;

uint64_t time_us_64(void) { return clock_us; }
uint32_t time_us_32(void) { return (uint32_t)clock_us; }
void gpio_set_function(unsigned pin, unsigned function) { (void)pin; (void)function; }
void gpio_pull_up(unsigned pin) { assert(pin == CTRL1_RX); }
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
        assert(data[2] == 14); // The same strong buzz used for goals.
        rumble_count++;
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
    assert(x >= 0 && y >= 0 && w > 0 && h > 0 && x + w <= TFT_W && y + h <= TFT_H);
    tft_draws++;
    for (int py = y; py < y + h; py++) {
        for (int px = x; px < x + w; px++) tft_pixels[py][px] = c;
    }
}
void tft_text(int x, int y, const char *text, int scale, uint16_t fg, uint16_t bg) {
    (void)x; (void)scale; (void)fg; (void)bg;
    menu_ready_visible |= strstr(text, "READY") != NULL;
    cpu_visible |= strstr(text, "CPU") != NULL;
    split_score_visible |= y < TFT_H / 2 && strcmp(text, "2-1") == 0;
    pause_visible |= y < TFT_H / 2 && strstr(text, "PAUSED") != NULL;
    tilt_to_resume_visible |= strstr(text, "TILT TO RESUME") != NULL;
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

    serve_until_us = clock_us + 600000;
    const float ball_before = bx;
    const float paddle_before = paddle_y[0];
    clock_us += LINK_TIMEOUT_US - 1;
    assert(connected(clock_us));
    clock_us++;
    game_tick(clock_us);
    assert(state == ST_PAUSED && bx == ball_before && paddle_y[0] == paddle_before);
    const uint64_t serve_remaining = serve_until_us - clock_us;

    tick_with_tilt(0, 100000);
    tick_with_tilt(0, LINK_TIMEOUT_US + 1); // An isolated packet cannot resume play.
    tick_with_tilt(0, 100000);
    tick_with_tilt(0, 100000);
    assert(state == ST_PAUSED && bx == ball_before && score[0] == 0 && score[1] == 0);
    tick_with_tilt(0, RESUME_STABLE_US - 200000);
    assert(state == ST_PLAYING && bx == ball_before);
    assert(serve_until_us - clock_us == serve_remaining);

    // Detect a complete outage even if the link came back before the next game tick.
    tick_with_tilt(0, LINK_TIMEOUT_US + 1);
    assert(state == ST_PAUSED && bx == ball_before);
    puts("PASS: fast pause, stable reconnect, frozen score/ball, and preserved serve");
}

static void check_haptic_routing(void) {
    tick_with_tilt(0, TICK_US);
    new_game(clock_us);
    serve_until_us = 0;
    paddle_y[0] = (MATRIX_H - PADDLE_H) / 2;
    bx = PADDLE_W + 0.5f;
    by = paddle_y[0] + 3;
    bvx = -1;
    bvy = 0;
    tick_with_tilt(0, TICK_US);
    assert(state == ST_PLAYING && bvx > 0 && rally == 1 && rumble_count == 1);

    bx = MATRIX_W - PADDLE_W - 2.5f;
    by = paddle_y[1] + 3;
    bvx = 1;
    bvy = 0;
    tick_with_tilt(0, TICK_US);
    assert(bvx < 0 && rumble_count == 1 && hits_game == 2);

    bx = MATRIX_W / 2;
    by = 0;
    bvy = -1;
    tick_with_tilt(0, TICK_US);
    assert(bvy > 0 && rumble_count == 1);
    puts("PASS: the live game tick sends the strong buzz on player returns only");
}

static void check_scoring(void) {
    const unsigned prior_rumbles = rumble_count;
    new_game(clock_us);
    for (unsigned i = 0; i < WIN_SCORE; i++) {
        serve_until_us = 0;
        bx = MATRIX_W + 2;
        bvx = 1.0f;
        step_ball(clock_us);
    }
    assert(state == ST_GAMEOVER && winner == 0 && score[0] == WIN_SCORE);
    assert(stats.games == 1 && stats.p1_wins == 1);
    assert(rumble_count == prior_rumbles + WIN_SCORE);

    new_game(clock_us);
    for (unsigned i = 0; i < WIN_SCORE; i++) {
        serve_until_us = 0;
        bx = -4;
        bvx = -1.0f;
        step_ball(clock_us);
    }
    assert(state == ST_GAMEOVER && winner == 1 && score[1] == WIN_SCORE);
    assert(stats.games == 2 && stats.cpu_wins == 1);
    assert(rumble_count == prior_rumbles + WIN_SCORE);
    puts("PASS: every player point vibrates, every CPU point stays silent");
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

static uint16_t court_pixel(int x, int y) {
    return tft_pixels[COURT_Y + y * COURT_SCALE][COURT_X + x * COURT_SCALE];
}

static void check_split_tft(void) {
    new_game(clock_us);
    serve_until_us = 0;
    score[0] = 2;
    score[1] = 1;
    paddle_y[0] = 4;
    paddle_y[1] = 8;
    bx = MATRIX_W / 2;
    by = 12;

    ui_update(clock_us);
    assert(split_score_visible);
    assert(COURT_Y >= TFT_H / 2);
    assert(court_pixel(0, 4) == TFT_RED && court_pixel(MATRIX_W - 1, 8) == TFT_CYAN);
    assert(court_pixel(MATRIX_W / 2, 12) == TFT_WHITE);

    bx = 40;
    ui_update(clock_us);
    assert(court_pixel(MATRIX_W / 2, 12) == TFT_YELLOW);
    assert(court_pixel(40, 12) == TFT_WHITE);
    const unsigned draws = tft_draws;
    ui_update(clock_us);
    assert(draws == tft_draws);

    set_state(ST_PAUSED, clock_us);
    ui_update(clock_us);
    assert(pause_visible && court_pixel(40, 12) == TFT_WHITE);
    assert(tft_draws == draws);
    puts("PASS: TFT score and live court, moving ball cleanup, and paused court");
}

static void check_tilt_sensitivity(void) {
    const float travel = MATRIX_H - PADDLE_H;
    ctrl.tilt_cdeg = -1000;
    for (int i = 0; i < 24; i++) update_paddles();
    assert(paddle_y[0] < 0.01f);

    ctrl.tilt_cdeg = 500;
    for (int i = 0; i < 24; i++) update_paddles();
    assert(fabsf(paddle_y[0] - travel * 0.75f) < 0.01f);

    ctrl.tilt_cdeg = 1000;
    for (int i = 0; i < 24; i++) update_paddles();
    assert(paddle_y[0] > travel - 0.01f);
    puts("PASS: 10 degrees reaches either paddle limit and 5 degrees moves halfway from center");
}

static void check_stationary_pause(void) {
    tick_with_tilt(0, TICK_US);
    new_game(clock_us);
    serve_until_us = clock_us + 10000000;
    for (int i = 0; i < 29; i++) {
        tick_with_tilt(0, 100000);
        assert(state == ST_PLAYING);
    }

    tick_with_tilt(200, 100000); // Intentional motion restarts the timer.
    for (int i = 0; i < 29; i++) {
        tick_with_tilt(i % 2 ? 240 : 180, 100000);
        assert(state == ST_PLAYING);
    }
    const float frozen_ball = bx, frozen_paddle = paddle_y[0];
    tick_with_tilt(200, 100000);
    assert(state == ST_PAUSED && pause_reason == PAUSE_STATIONARY);
    assert(bx == frozen_ball && paddle_y[0] == frozen_paddle);
    ui_update(clock_us);
    assert(tilt_to_resume_visible);

    tick_with_tilt(250, 100000);
    assert(state == ST_PAUSED);
    tick_with_tilt(350, 100000);
    assert(state == ST_PLAYING && bx == frozen_ball);
    puts("PASS: 3 seconds of steady tilt pauses, small jitter is ignored, and motion resumes");
}

int main(void) {
    check_solo_start();
    check_cpu_and_reconnect();
    check_haptic_routing();
    check_scoring();
    check_return_to_menu();
    check_split_tft();
    check_tilt_sensitivity();
    check_stationary_pause();
    return 0;
}
