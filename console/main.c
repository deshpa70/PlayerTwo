//Player Two-console firmware
//core 0:P1 controller UART, game logic, TFT menu/score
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

//tunables
#define PADDLE_H 8
#define PADDLE_W 2
#define WIN_SCORE 7
#define TILT_RANGE_CDEG 1000//+/-10 deg sweeps full paddle travel
#define TILT_INVERT 0//1 = flip direction
#define START_TILT_CDEG 500//P1 tilts past 5 deg
#define START_HOLD_US 800000//for this long to start
#define LINK_TIMEOUT_US 120000//pause after this long without tilt packets
#define RESUME_STABLE_US 300000//require a steady stream before resuming
#define STATIONARY_US 3000000
#define MOTION_CDEG 100//ignore roll jitter below one degree
#define BALL_SPEED_START 0.8f
#define BALL_SPEED_MAX 2.0f
#define CPU_PADDLE_SPEED 0.4f//pixels per game tick
#define TICK_US 16667//60 Hz game tick

typedef enum {
    ST_MENU,
    ST_PLAYING,
    ST_PAUSED,
    ST_GAMEOVER
} state_t;

typedef enum { PAUSE_LINK, PAUSE_STATIONARY } pause_reason_t;

typedef struct {
    pp_parser_t parser;
    int16_t tilt_cdeg;
    uint64_t last_rx_us, stream_since_us;
    uint8_t tx_seq;
} ctrl_t;

static ctrl_t ctrl;
static struct {
    uint32_t games, p1_wins, cpu_wins, best_rally, total_hits;
} stats;

static state_t state = ST_MENU;
static pause_reason_t pause_reason;
static int16_t motion_tilt;
static uint64_t last_motion_us;
static int score[2];
static float paddle_y[2] = {12, 12};
static float bx, by, bvx, bvy;
static uint32_t rally, hits_game, best_rally_game;
static uint64_t serve_until_us, hold_start_us, state_since_us;
static bool hold_consumed;
static int winner;

//P1 controller
static void uart_setup(void) {
    uart_init(CTRL1_UART, PP_BAUD);

    gpio_set_function(CTRL1_TX, UART_FUNCSEL_NUM(CTRL1_UART, CTRL1_TX));
    gpio_set_function(CTRL1_RX, UART_FUNCSEL_NUM(CTRL1_UART, CTRL1_RX));
    gpio_pull_up(CTRL1_RX);//UART stays idle when the handheld wire is removed

    uart_set_format(CTRL1_UART, 8, 1, UART_PARITY_NONE);
    uart_set_fifo_enabled(CTRL1_UART, true);
}

static void poll_controller(void) {
    while (uart_is_readable(CTRL1_UART)) {
        pp_frame_t f;

        if (pp_parse_byte(&ctrl.parser, uart_getc(CTRL1_UART), &f) &&
            f.type == PP_TILT) {
            uint64_t now = time_us_64();
            if (!ctrl.last_rx_us || now - ctrl.last_rx_us >= LINK_TIMEOUT_US) {
                ctrl.stream_since_us = now;
            }
            ctrl.tilt_cdeg = (int16_t)(f.a | (f.b << 8));
            ctrl.last_rx_us = now;
        }
    }
}

static bool connected(uint64_t now) {
    return ctrl.last_rx_us != 0 && now - ctrl.last_rx_us < LINK_TIMEOUT_US;
}

static void send_frame(uint8_t type, uint8_t a) {
    uint8_t pkt[PP_FRAME_LEN];

    pp_encode(pkt, type, a, 0, ctrl.tx_seq++);
    uart_write_blocking(CTRL1_UART, pkt, PP_FRAME_LEN);
}

static void game_rumble(void) {
    //Use the same strong buzz for paddle contacts and scoring.
    send_frame(PP_HAPTIC, FX_SCORE);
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

static void reset_motion(uint64_t now) {
    motion_tilt = ctrl.tilt_cdeg;
    last_motion_us = now;
}

static bool moved(void) {
    return abs(ctrl.tilt_cdeg - motion_tilt) >= MOTION_CDEG;
}

static void new_game(uint64_t now) {
    score[0] = 0;
    score[1] = 0;

    hits_game = 0;
    best_rally_game = 0;
    hold_start_us = 0;
    hold_consumed = false;

    serve((rand() & 1) ? 1 : -1, now);
    reset_motion(now);
    set_state(ST_PLAYING, now);
}

static void end_game(int w, uint64_t now) {
    winner = w;

    stats.games++;

    if (w == 0) {
        stats.p1_wins++;
    } else {
        stats.cpu_wins++;
    }

    if (best_rally_game > stats.best_rally) {
        stats.best_rally = best_rally_game;
    }

    stats.total_hits += hits_game;

    set_state(ST_GAMEOVER, now);
}

static void update_paddles(void) {
    float t = ctrl.tilt_cdeg;

    if (TILT_INVERT) {
        t = -t;
    }

    float travel = MATRIX_H - PADDLE_H;
    float n = (t + TILT_RANGE_CDEG) / (2.0f * TILT_RANGE_CDEG);
    n = fminf(1, fmaxf(0, n));
    paddle_y[0] += (n * travel - paddle_y[0]) * 0.35f;//low-pass smoothing

    //Track the incoming ball and recenter when it moves away.
    float target = (state == ST_PLAYING && bvx > 0) ?
                   by + 1 - PADDLE_H / 2.0f : travel / 2;
    target = fminf(travel, fmaxf(0, target));
    float delta = target - paddle_y[1];
    paddle_y[1] += fminf(CPU_PADDLE_SPEED, fmaxf(-CPU_PADDLE_SPEED, delta));
}

static bool start_gesture(uint64_t now) {
    if (!connected(now) || abs(ctrl.tilt_cdeg) <= START_TILT_CDEG) {
        hold_start_us = 0;
        hold_consumed = false;
        return false;
    }

    if (!hold_start_us || hold_start_us < ctrl.stream_since_us) {
        hold_start_us = now;
        hold_consumed = false;
    }

    if (hold_consumed || now - hold_start_us < START_HOLD_US) {
        return false;
    }

    hold_consumed = true;
    return true;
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

            if (left) {
                game_rumble();
            }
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
        if (scorer == 0) {
            game_rumble();
        }
        if (score[scorer] >= WIN_SCORE) {
            end_game(scorer, now);
        } else {
            serve(scorer == 0 ? -1 : 1, now);//loser receives serve
        }
    }
}

static void game_tick(uint64_t now) {
    bool p1_connected = connected(now);

    switch (state) {
        case ST_MENU:
            update_paddles();
            if (start_gesture(now)) {
                new_game(now);
            }
            break;

        case ST_PLAYING:
            //A controller can reconnect between game ticks after a full timeout.
            if (!p1_connected || ctrl.stream_since_us > state_since_us) {
                pause_reason = PAUSE_LINK;
                set_state(ST_PAUSED, now);
                break;
            }

            if (moved()) {
                reset_motion(now);
            } else if (now - last_motion_us >= STATIONARY_US) {
                pause_reason = PAUSE_STATIONARY;
                reset_motion(now);
                set_state(ST_PAUSED, now);
                break;
            }

            update_paddles();
            step_ball(now);
            break;

        case ST_PAUSED:
            if (!p1_connected || ctrl.stream_since_us > state_since_us) {
                pause_reason = PAUSE_LINK;
            }
            if (p1_connected && (pause_reason == PAUSE_STATIONARY ? moved() :
                                 now - ctrl.stream_since_us >= RESUME_STABLE_US)) {
                if (serve_until_us > state_since_us) {
                    serve_until_us += now - state_since_us;//preserve time remaining on the serve
                }
                reset_motion(now);
                set_state(ST_PLAYING, now);
            }
            break;

        case ST_GAMEOVER:
            if (now - state_since_us > 2000000 && start_gesture(now)) {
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

static bool ball_visible(uint64_t now) {
    return state != ST_PLAYING || now >= serve_until_us || ((now / 150000) & 1);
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
        if (state == ST_MENU) {
            bx = MATRIX_W / 2 - 1;
            by = MATRIX_H / 2 - 1;
        }

        if (ball_visible(now)) {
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
#define COURT_SCALE 3
#define COURT_X ((TFT_W - MATRIX_W * COURT_SCALE) / 2)
#define COURT_Y (TFT_H / 2 + (TFT_H / 2 - MATRIX_H * COURT_SCALE) / 2)

static char ui_cache[UI_SLOTS][40];
static state_t ui_state = (state_t)-1;
static uint8_t court_shown[MATRIX_H][MATRIX_W];

static void ui_court_border(void) {
    const int width = MATRIX_W * COURT_SCALE;
    const int height = MATRIX_H * COURT_SCALE;
    tft_fill_rect(COURT_X - 1, COURT_Y - 1, width + 2, 1, TFT_GREY);
    tft_fill_rect(COURT_X - 1, COURT_Y + height, width + 2, 1, TFT_GREY);
    tft_fill_rect(COURT_X - 1, COURT_Y, 1, height, TFT_GREY);
    tft_fill_rect(COURT_X + width, COURT_Y, 1, height, TFT_GREY);
}

static void ui_court(uint64_t now) {
    static const uint16_t color[] = {
        [C_BLACK] = TFT_BLACK, [C_RED] = TFT_RED, [C_CYAN] = TFT_CYAN,
        [C_YELLOW] = TFT_YELLOW, [C_WHITE] = TFT_WHITE,
    };
    const int p1_y = (int)(paddle_y[0] + 0.5f);
    const int cpu_y = (int)(paddle_y[1] + 0.5f);
    const int ball_x = (int)bx, ball_y = (int)by;
    const bool show_ball = ball_visible(now);

    for (int y = 0; y < MATRIX_H; y++) {
        uint8_t row[MATRIX_W] = {0};
        if ((y & 1) == 0) row[MATRIX_W / 2] = C_YELLOW;
        if (y >= p1_y && y < p1_y + PADDLE_H) memset(row, C_RED, PADDLE_W);
        if (y >= cpu_y && y < cpu_y + PADDLE_H) {
            memset(row + MATRIX_W - PADDLE_W, C_CYAN, PADDLE_W);
        }
        if (show_ball && y >= ball_y && y < ball_y + 2) {
            for (int x = ball_x; x < ball_x + 2; x++) {
                if ((unsigned)x < MATRIX_W) row[x] = C_WHITE;
            }
        }

        //Only send changed runs over SPI so the court can update during play.
        for (int x = 0; x < MATRIX_W;) {
            const uint8_t pixel = row[x];
            if (pixel == court_shown[y][x]) {
                x++;
                continue;
            }
            const int first = x;
            do {
                court_shown[y][x++] = pixel;
            } while (x < MATRIX_W && row[x] == pixel && court_shown[y][x] != pixel);
            tft_fill_rect(COURT_X + first * COURT_SCALE, COURT_Y + y * COURT_SCALE,
                          (x - first) * COURT_SCALE, COURT_SCALE, color[pixel]);
            poll_controller();
        }
    }
}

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
    poll_controller();
}

static bool ui_has_court(state_t screen) {
    return screen == ST_PLAYING || screen == ST_PAUSED;
}

static void ui_update(uint64_t now) {
    bool p1_connected = connected(now);

    if (state != ui_state) {
        //Play and pause share a screen. Keep the frozen frame on the LCD.
        if (!(ui_has_court(state) && ui_has_court(ui_state))) {
            if (ui_state != (state_t)-1) {
                for (int y = 0; y < TFT_H; y += 16) {
                    tft_fill_rect(0, y, TFT_W, 16, TFT_BLACK);
                    poll_controller();
                }
            }
            memset(ui_cache, 0, sizeof ui_cache);
            memset(court_shown, 0, sizeof court_shown);
            if (ui_has_court(state)) ui_court_border();
        }
        ui_state = state;
    }

    switch (state) {
        case ST_MENU:
            ui_line(0, 40, 10, 4, TFT_WHITE, 10, "PLAYER TWO");
            ui_line(1, 16, 56, 2, TFT_YELLOW, 23, "HOLD %d DEG TILT", START_TILT_CDEG / 100);
            ui_line(2, 16, 88, 2, TFT_RED, 22, "P1 %s", p1_connected ? "READY" : "NOT CONNECTED");
            ui_line(3, 16, 112, 2, TFT_CYAN, 22, "CPU OPPONENT");
            ui_line(4, 16, 152, 2, TFT_GREY, 22, "GAMES PLAYED  %lu",
                    (unsigned long)stats.games);
            ui_line(5, 16, 182, 1, TFT_GREY, 22, "P1 WINS %lu CPU WINS %lu",
                    (unsigned long)stats.p1_wins, (unsigned long)stats.cpu_wins);
            ui_line(6, 16, 204, 2, TFT_GREY, 22, "BEST RALLY    %lu",
                    (unsigned long)stats.best_rally);
            break;

        case ST_PLAYING:
        case ST_PAUSED:
            ui_line(0, 124, 18, 4, TFT_WHITE, 3, "%d-%d", score[0], score[1]);
            ui_line(1, 58, 28, 2, TFT_RED, 2, "P1");
            ui_line(2, 226, 28, 2, TFT_CYAN, 3, "CPU");
            ui_line(3, 16, 71, 2, TFT_YELLOW, 10, "RALLY %lu", (unsigned long)rally);
            ui_line(4, 214, 74, 1, TFT_WHITE, 10, "HITS %lu", (unsigned long)hits_game);
            if (state == ST_PAUSED) {
                const char *status = "PAUSED - RECONNECT P1";
                if (p1_connected) {
                    status = pause_reason == PAUSE_STATIONARY ?
                             "PAUSED - TILT TO RESUME" : "PAUSED - RESUMING";
                }
                ui_line(5, 16, 98, 2, TFT_YELLOW, 23, "%s", status);
            } else {
                ui_line(5, 16, 98, 2, TFT_GREY, 23, "BEST %lu", (unsigned long)best_rally_game);
            }
            ui_court(now);
            break;

        case ST_GAMEOVER:
            ui_line(0, winner == 0 ? 76 : 64, 24, 4, winner == 0 ? TFT_RED : TFT_CYAN,
                    8, "%s WINS", winner == 0 ? "P1" : "CPU");
            ui_line(1, 124, 86, 4, TFT_WHITE, 3, "%d-%d", score[0], score[1]);
            ui_line(2, 16, 156, 1, TFT_GREY, 22, "HITS %lu  BEST RALLY %lu",
                    (unsigned long)hits_game, (unsigned long)best_rally_game);
            ui_line(3, 16, 204, 2, TFT_YELLOW, 22, "HOLD TILT FOR MENU");
            break;
    }
}

//main
int main(void) {
    hub75_init();
    multicore_launch_core1(hub75_core1_entry);

    tft_init();
    uart_setup();

    srand((unsigned)time_us_32());

    uint64_t next_tick = time_us_64();
    uint8_t beat = 0;

    while (true) {
        poll_controller();//keep the UART FIFO drained between ticks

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
            send_frame(PP_PING, 0);//~20 Hz heartbeat
        }

        ui_update(now);
    }
}
