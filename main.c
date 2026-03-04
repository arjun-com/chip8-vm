#include <stdio.h>
#include <stdlib.h>
#include <SDL.h>

#include "chip8.h"

/* ── Display constants ───────────────────────────────────────────────────── */

#define SCALE    10
#define WIN_W    (64 * SCALE)   /* 640 */
#define WIN_H    (32 * SCALE)   /* 320 */

/* ── Timing constants ────────────────────────────────────────────────────── */

#define CYCLES_PER_SEC  500
#define TIMER_HZ        60

/* ── Key mapping ─────────────────────────────────────────────────────────── */
/*
 * Physical layout → CHIP-8 keypad:
 *
 *   1 2 3 4      1 2 3 C
 *   Q W E R  →   4 5 6 D
 *   A S D F      7 8 9 E
 *   Z X C V      A 0 B F
 */
static int key_map(SDL_Keycode sym) {
    switch (sym) {
    case SDLK_1: return 0x1; case SDLK_2: return 0x2;
    case SDLK_3: return 0x3; case SDLK_4: return 0xC;
    case SDLK_q: return 0x4; case SDLK_w: return 0x5;
    case SDLK_e: return 0x6; case SDLK_r: return 0xD;
    case SDLK_a: return 0x7; case SDLK_s: return 0x8;
    case SDLK_d: return 0x9; case SDLK_f: return 0xE;
    case SDLK_z: return 0xA; case SDLK_x: return 0x0;
    case SDLK_c: return 0xB; case SDLK_v: return 0xF;
    default:     return -1;
    }
}

/* ── Rendering ───────────────────────────────────────────────────────────── */

static void render(const Chip8 *c, SDL_Renderer *renderer) {
    /* Black background */
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);

    /* White pixels */
    SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
    for (int x = 0; x < 64; x++) {
        for (int y = 0; y < 32; y++) {
            if (c->display[x][y]) {
                SDL_Rect r = { x * SCALE, y * SCALE, SCALE, SCALE };
                SDL_RenderFillRect(renderer, &r);
            }
        }
    }

    SDL_RenderPresent(renderer);
}

/* ── Entry point ─────────────────────────────────────────────────────────── */

int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <rom>\n", argv[0]);
        return 1;
    }

    /* ── SDL2 init ──────────────────────────────────────────────────────── */
    if (SDL_Init(SDL_INIT_VIDEO) < 0) {
        fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }

    SDL_Window *window = SDL_CreateWindow(
        "CHIP-8",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        WIN_W, WIN_H,
        SDL_WINDOW_SHOWN
    );
    if (!window) {
        fprintf(stderr, "SDL_CreateWindow failed: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }

    SDL_Renderer *renderer = SDL_CreateRenderer(
        window, -1,
        SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC
    );
    if (!renderer) {
        fprintf(stderr, "SDL_CreateRenderer failed: %s\n", SDL_GetError());
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    /* ── Emulator init ──────────────────────────────────────────────────── */
    Chip8 chip8;
    chip8_init(&chip8);
    chip8_load_rom(&chip8, argv[1]);

    /* Update window title to include ROM name */
    {
        char title[256];
        snprintf(title, sizeof(title), "CHIP-8 — %s", argv[1]);
        SDL_SetWindowTitle(window, title);
    }

    /* ── Main loop ──────────────────────────────────────────────────────── */
    /*
     * Accumulator-based timing:
     *   cycle_acc  — fractional cycles owed to the CPU
     *   timer_acc  — milliseconds since last 60 Hz timer tick
     *
     * Both accumulators grow with real elapsed time and are drained
     * as work is done, keeping rates stable regardless of host speed.
     */
    int     running    = 1;
    double  cycle_acc  = 0.0;   /* cycles */
    double  timer_acc  = 0.0;   /* ms */
    uint32_t last_tick = SDL_GetTicks();

    while (running) {

        /* ── Events ───────────────────────────────────────────────────── */
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            switch (ev.type) {

            case SDL_QUIT:
                running = 0;
                break;

            case SDL_KEYDOWN:
                if (ev.key.keysym.sym == SDLK_ESCAPE) {
                    running = 0;
                } else {
                    int k = key_map(ev.key.keysym.sym);
                    if (k >= 0) chip8.keypad[k] = 1;
                }
                break;

            case SDL_KEYUP: {
                int k = key_map(ev.key.keysym.sym);
                if (k >= 0) chip8.keypad[k] = 0;
                break;
            }
            }
        }

        /* ── Timing ───────────────────────────────────────────────────── */
        uint32_t now     = SDL_GetTicks();
        double   elapsed = (double)(now - last_tick); /* ms */
        last_tick = now;

        /* CPU cycles at CYCLES_PER_SEC Hz */
        cycle_acc += elapsed * (CYCLES_PER_SEC / 1000.0);
        while (cycle_acc >= 1.0) {
            chip8_cycle(&chip8);
            cycle_acc -= 1.0;
        }

        /* Timers + display at TIMER_HZ Hz */
        timer_acc += elapsed;
        if (timer_acc >= (1000.0 / TIMER_HZ)) {
            chip8_update_timers(&chip8);
            timer_acc -= (1000.0 / TIMER_HZ);

            if (chip8.draw_flag) {
                render(&chip8, renderer);
                chip8.draw_flag = 0;
            }
        }

        /* Yield to the OS so we don't burn a full CPU core */
        SDL_Delay(1);
    }

    /* ── Cleanup ────────────────────────────────────────────────────────── */
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
