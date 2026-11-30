//Player Two-console firmware
//core 0:UART from 2 controllers, game logic, TFT menu/score, SD stats
//core 1:HUB75 matrix refresh (PIO)
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include <math.h>
#include "pico/stdlib.h"
#include "pico/multicore.h"
#include "hardware/uart.h"
#include "pins.h"
#include "protocol.h"
#include "hub75.h"
#include "ili9341.h"
#include "sd_stats.h"

//tunables
#define PADDLE_H 8
#define PADDLE_W 2
#define WIN_SCORE 7
#define TILT_RANGE_CDEG 3000//+/-30 deg sweeps full paddle travel
#define TILT_INVERT 0//1 = flip direction
#define START_TILT_CDEG 4000//both players tilt past 40 deg
#define START_HOLD_US 800000//for this long to start
#define LINK_TIMEOUT_US 250000//no frames for this long=>controller unplugged
#define RESUME_DELAY_US 1000000
#define BALL_SPEED_START 0.8f
#define BALL_SPEED_MAX 2.0f
#define TICK_US 16667//60 Hz game tick

typedef enum {
    ST_MENU,
    ST_PLAYING,
    ST_PAUSED,
    ST_GAMEOVER
} state_t;

typedef struct {
    uart_inst_t *uart;
    pp_parser_t parser;
    int16_t tilt_cdeg;
    uint64_t last_rx_us, stream_since_us;
    uint8_t tx_seq;
} ctrl_t;

static ctrl_t ctrl[2];
static stats_t stats;
static bool stats_saved;

static state_t state = ST_MENU;
static int score[2];
static float paddle_y[2] = {12, 12};
static float bx, by, bvx, bvy;
static uint32_t rally, hits_game, best_rally_game;
static uint64_t serve_until_us, hold_start_us, state_since_us;
static int winner;

//controllers
static void uart_setup(void) {
    ctrl[0].uart = CTRL1_UART;
    ctrl[1].uart = CTRL2_UART;

    uart_init(CTRL1_UART, PP_BAUD);
    uart_init(CTRL2_UART, PP_BAUD);

    gpio_set_function(CTRL1_TX, UART_FUNCSEL_NUM(CTRL1_UART, CTRL1_TX));
    gpio_set_function(CTRL1_RX, UART_FUNCSEL_NUM(CTRL1_UART, CTRL1_RX));
    gpio_set_function(CTRL2_TX, UART_FUNCSEL_NUM(CTRL2_UART, CTRL2_TX));
    gpio_set_function(CTRL2_RX, UART_FUNCSEL_NUM(CTRL2_UART, CTRL2_RX));

    for (int i = 0; i < 2; i++) {
        uart_set_format(ctrl[i].uart, 8, 1, UART_PARITY_NONE);
        uart_set_fifo_enabled(ctrl[i].uart, true);
    }
}

static void poll_controllers(void) {
    for (int i = 0; i < 2; i++) {
        while (uart_is_readable(ctrl[i].uart)) {
            pp_frame_t f;

            if (pp_parse_byte(&ctrl[i].parser, uart_getc(ctrl[i].uart), &f) &&
                f.type == PP_TILT) {
                uint64_t now = time_us_64();
                if (!ctrl[i].last_rx_us || now - ctrl[i].last_rx_us >= LINK_TIMEOUT_US) {
                    ctrl[i].stream_since_us = now;
                }
                ctrl[i].tilt_cdeg = (int16_t)(f.a | (f.b << 8));
                ctrl[i].last_rx_us = now;
            }
        }
    }
}

static bool connected(int i, uint64_t now) {
    return ctrl[i].last_rx_us != 0 &&
           (now - ctrl[i].last_rx_us) < LINK_TIMEOUT_US;
}

static void send_frame(int i, uint8_t type, uint8_t a) {
    uint8_t pkt[PP_FRAME_LEN];

    pp_encode(pkt, type, a, 0, ctrl[i].tx_seq++);
    uart_write_blocking(ctrl[i].uart, pkt, PP_FRAME_LEN);
}

static void haptic(int i, uint8_t fx) {
    send_frame(i, PP_HAPTIC, fx);
}

//game
static void serve(int dir, uint64_t now) {
    bx = MATRIX_W / 2 - 1;
    by = MATRIX_H / 2 - 1;

    bvx = dir * BALL_SPEED_START;
    bvy = ((rand() % 200) - 100) / 100.0f * 0.5f;

    rally = 0;
    serve_until_us = now + 1000000;
}

static void set_state(state_t s, uint64_t now) {
    state = s;
    state_since_us = now;
}

static void new_game(uint64_t now) {
    score[0] = 0;
    score[1] = 0;

    hits_game = 0;
    best_rally_game = 0;

    serve((rand() & 1) ? 1 : -1, now);
    set_state(ST_PLAYING, now);
}

static void end_game(int w, uint64_t now) {
    winner = w;

    stats.games++;

    if (w == 0) {
        stats.p1_wins++;
    } else {
        stats.p2_wins++;
    }

    if (best_rally_game > stats.best_rally) {
        stats.best_rally = best_rally_game;
    }

    stats.total_hits += hits_game;
    stats_saved = stats_save(&stats);

    haptic(w, FX_WIN);
    haptic(1 - w, FX_LOSE);

    set_state(ST_GAMEOVER, now);
}

static void update_paddles(void) {
    for (int i = 0; i < 2; i++) {
        float t = ctrl[i].tilt_cdeg;

        if (TILT_INVERT) {
            t = -t;
        }

        float n = (t + TILT_RANGE_CDEG) / (2.0f * TILT_RANGE_CDEG);

        if (n < 0) n = 0;
        if (n > 1) n = 1;

        float target = n * (MATRIX_H - PADDLE_H);
        paddle_y[i] += (target - paddle_y[i]) * 0.35f;//low-pass smoothing
    }
}

static bool start_gesture(uint64_t now) {
    bool both = connected(0, now) && connected(1, now) &&
                abs(ctrl[0].tilt_cdeg) > START_TILT_CDEG &&
                abs(ctrl[1].tilt_cdeg) > START_TILT_CDEG;

    if (!both) {
        hold_start_us = 0;
        return false;
    }

    if (!hold_start_us) {
        hold_start_us = now;
    }

    return (now - hold_start_us) > START_HOLD_US;
}

static void step_ball(uint64_t now) {
    if (now < serve_until_us) {
        return;
    }

    float prev_x = bx;
    bx += bvx;
    by += bvy;

    if (by < 0) {
        by = 0;
        bvy = -bvy;
    }

    if (by > MATRIX_H - 2) {
        by = MATRIX_H - 2;
        bvy = -bvy;
    }

    for (int p = 0; p < 2; p++) {
        bool left = (p == 0);

        bool reaching = left ?
            (prev_x > PADDLE_W && bx <= PADDLE_W) :
            (prev_x + 2 < MATRIX_W - PADDLE_W && bx + 2 >= MATRIX_W - PADDLE_W);

        if (!reaching) {
            continue;
        }

        float py = paddle_y[p];

        if (by + 2 > py && by < py + PADDLE_H) {
            bx = left ? PADDLE_W : MATRIX_W - PADDLE_W - 2;

            float sp = fabsf(bvx) * 1.06f;

            if (sp > BALL_SPEED_MAX) {
                sp = BALL_SPEED_MAX;
            }

            bvx = left ? sp : -sp;

            bvy += ((by + 1) - (py + PADDLE_H / 2.0f)) / PADDLE_H * 1.2f;//aim by contact point

            if (bvy > 1.8f) bvy = 1.8f;
            if (bvy < -1.8f) bvy = -1.8f;

            rally++;
            hits_game++;

            if (rally > best_rally_game) {
                best_rally_game = rally;
            }

            haptic(p, FX_HIT);
        }
    }

    int scorer = -1;

    if (bx < -3) {
        scorer = 1;
    }

    if (bx > MATRIX_W + 1) {
        scorer = 0;
    }

    if (scorer >= 0) {
        score[scorer]++;
        haptic(scorer, FX_SCORE);

        if (score[scorer] >= WIN_SCORE) {
            end_game(scorer, now);
        } else {
            serve(scorer == 0 ? -1 : 1, now);//loser receives serve
        }
    }
}

static void game_tick(uint64_t now) {
    bool c0 = connected(0, now);
    bool c1 = connected(1, now);

    switch (state) {
        case ST_MENU:
            update_paddles();
            if (start_gesture(now)) {
                hold_start_us = 0;
                new_game(now);
            }
            break;

        case ST_PLAYING:
            //A controller can reconnect between game ticks after a full timeout.
            if (!c0 || !c1 || ctrl[0].stream_since_us > state_since_us ||
                ctrl[1].stream_since_us > state_since_us) {
                set_state(ST_PAUSED, now);//cable pulled->pause
                break;
            }

            update_paddles();
            step_ball(now);
            break;

        case ST_PAUSED:
            if (c0 && c1 && now - ctrl[0].stream_since_us >= RESUME_DELAY_US &&
                now - ctrl[1].stream_since_us >= RESUME_DELAY_US) {
                serve_until_us = now + 500000;
                set_state(ST_PLAYING, now);
            }
            break;

        case ST_GAMEOVER:
            if (now - state_since_us > 2000000 && start_gesture(now)) {
                hold_start_us = 0;
                set_state(ST_MENU, now);
            }
            break;
    }
}

//matrix rendering
static const uint8_t digit3x5[10][5] = {
    {7,5,5,5,7},
    {2,6,2,2,7},
    {7,1,7,4,7},
    {7,1,7,1,7},
    {5,5,7,1,1},
    {7,4,7,1,7},
    {7,4,7,5,7},
    {7,1,1,1,1},
    {7,5,7,5,7},
    {7,5,7,1,7}
};

static void draw_digit(int x, int y, int d, uint8_t c) {
    if (d < 0 || d > 9) {
        return;
    }

    for (int r = 0; r < 5; r++) {
        for (int k = 0; k < 3; k++) {
            if (digit3x5[d][r] & (4 >> k)) {
                hub75_pixel(x + k, y + r, c);
            }
        }
    }
}

static void render_matrix(uint64_t now) {
    hub75_clear();

    for (int y = 0; y < MATRIX_H; y += 2) {
        hub75_pixel(MATRIX_W / 2, y, C_YELLOW);
    }

    hub75_rect(0, (int)(paddle_y[0] + 0.5f), PADDLE_W, PADDLE_H, C_RED);
    hub75_rect(MATRIX_W - PADDLE_W, (int)(paddle_y[1] + 0.5f),
               PADDLE_W, PADDLE_H, C_CYAN);

    if (state != ST_MENU) {
        draw_digit(MATRIX_W / 2 - 8, 1, score[0] % 10, C_RED);
        draw_digit(MATRIX_W / 2 + 6, 1, score[1] % 10, C_CYAN);
    }

    if (state == ST_PLAYING || state == ST_PAUSED || state == ST_MENU) {
        bool blink = (state == ST_PLAYING && now < serve_until_us) ?
                     ((now / 150000) & 1) : true;

        if (state == ST_MENU) {
            bx = MATRIX_W / 2 - 1;
            by = MATRIX_H / 2 - 1;
        }

        if (blink) {
            hub75_rect((int)bx, (int)by, 2, 2, C_WHITE);
        }
    }

    if (state == ST_PAUSED) {
        hub75_rect(28, 10, 3, 12, C_WHITE);
        hub75_rect(34, 10, 3, 12, C_WHITE);
    }

    if (state == ST_GAMEOVER) {
        uint8_t c = winner == 0 ? C_RED : C_CYAN;

        if ((now / 300000) & 1) {
            hub75_rect(winner == 0 ? 8 : 40, 12, 16, 8, c);
        }
    }

    hub75_present();
}

#define UI_SLOTS 8

static char ui_cache[UI_SLOTS][40];
static state_t ui_state = (state_t)-1;

//TFT UI (only redraws text that changed)
static void ui_line(int slot, int x, int y, int scale, uint16_t fg,
                    int pad, const char *fmt, ...) {
    char raw[40];
    char out[40];

    va_list ap;
    va_start(ap, fmt);
    vsnprintf(raw, sizeof raw, fmt, ap);
    va_end(ap);

    int previous = strlen(ui_cache[slot]);
    snprintf(out, sizeof out, "%-*s", previous > pad ? previous : pad, raw);

    if (strcmp(out, ui_cache[slot]) == 0) {
        return;
    }

    strncpy(ui_cache[slot], out, sizeof ui_cache[slot] - 1);
    ui_cache[slot][sizeof ui_cache[slot] - 1] = '\0';

    tft_text(x, y, out, scale, fg, TFT_BLACK);
    poll_controllers();
}

static void ui_update(uint64_t now) {
    bool c0 = connected(0, now);
    bool c1 = connected(1, now);

    if (state != ui_state) {
        //Init clears the menu background. Drain UART between strips on later screens.
        if (ui_state != (state_t)-1) {
            for (int y = 0; y < TFT_H; y += 16) {
                tft_fill_rect(0, y, TFT_W, 16, TFT_BLACK);
                poll_controllers();
            }
        }
        ui_state = state;
        memset(ui_cache, 0, sizeof ui_cache);
    }

    switch (state) {
        case ST_MENU:
            ui_line(0, 40, 10, 4, TFT_WHITE, 10, "PLAYER TWO");
            ui_line(1, 16, 56, 2, TFT_YELLOW, 23, "BOTH TILT HARD TO START");
            ui_line(2, 16, 88, 2, TFT_RED, 22, "P1 %s", c0 ? "READY" : "NOT CONNECTED");
            ui_line(3, 16, 112, 2, TFT_CYAN, 22, "P2 %s", c1 ? "READY" : "NOT CONNECTED");
            ui_line(4, 16, 152, 2, TFT_GREY, 22, "GAMES PLAYED  %lu",
                    (unsigned long)stats.games);
            ui_line(5, 16, 182, 1, TFT_GREY, 22, "P1 WINS %lu P2 WINS %lu",
                    (unsigned long)stats.p1_wins, (unsigned long)stats.p2_wins);
            ui_line(6, 16, 204, 2, TFT_GREY, 22, "BEST RALLY    %lu",
                    (unsigned long)stats.best_rally);
            break;

        case ST_PLAYING:
            ui_line(0, 124, 24, 4, TFT_WHITE, 3, "%d-%d", score[0], score[1]);
            ui_line(1, 40, 100, 2, TFT_YELLOW, 10, "RALLY %lu",
                    (unsigned long)rally);
            ui_line(2, 40, 140, 2, TFT_GREY, 10, "HITS %lu",
                    (unsigned long)hits_game);
            ui_line(3, 40, 180, 2, TFT_GREY, 10, "BEST %lu",
                    (unsigned long)best_rally_game);
            break;

        case ST_PAUSED:
            ui_line(0, 88, 24, 4, TFT_YELLOW, 6, "PAUSED");
            ui_line(1, 16, 100, 2, TFT_RED, 12, "%s",
                    c0 ? "P1 OK" : "P1 UNPLUGGED");
            ui_line(2, 16, 148, 2, TFT_CYAN, 12, "%s",
                    c1 ? "P2 OK" : "P2 UNPLUGGED");
            ui_line(3, 16, 200, 2, TFT_GREY, 22, "%s",
                    (c0 && c1) ? "RESUMING..." : "RECONNECT CONTROLLER");
            break;

        case ST_GAMEOVER:
            ui_line(0, 76, 24, 4, winner == 0 ? TFT_RED : TFT_CYAN,
                    8, "P%d WINS", winner + 1);
            ui_line(1, 124, 86, 4, TFT_WHITE, 3, "%d-%d", score[0], score[1]);
            ui_line(2, 16, 156, 1, TFT_GREY, 22, "HITS %lu  BEST RALLY %lu",
                    (unsigned long)hits_game, (unsigned long)best_rally_game);
            if (!stats_saved) ui_line(4, 16, 180, 1, TFT_GREY, 17, "STATS IN RAM ONLY");
            ui_line(3, 16, 204, 2, TFT_YELLOW, 22, "BOTH TILT TO CONTINUE");
            break;
    }
}

//main
int main(void) {
    hub75_init();
    multicore_launch_core1(hub75_core1_entry);

    tft_init();
    uart_setup();

    if (sd_init()) {
        stats_load(&stats);
    }//missing card is fine: stats just won't persist

    srand((unsigned)time_us_32());

    uint64_t next_tick = time_us_64();
    uint8_t beat = 0;

    while (true) {
        poll_controllers();//keep UART FIFOs drained between ticks

        uint64_t now = time_us_64();

        if (now < next_tick) {
            continue;
        }

        next_tick += TICK_US;

        if (now > next_tick + 100000) {
            next_tick = now + TICK_US;
        }

        game_tick(now);
        render_matrix(now);

        if ((++beat % 3) == 0) {
            send_frame(0, PP_PING, 0);
            send_frame(1, PP_PING, 0);//~20 Hz heartbeat
        }

        ui_update(now);
    }
}
