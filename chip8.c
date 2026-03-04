#include "chip8.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* ── Fontset ─────────────────────────────────────────────────────────────── */

static const uint8_t FONTSET[80] = {
    0xF0, 0x90, 0x90, 0x90, 0xF0, /* 0 */
    0x20, 0x60, 0x20, 0x20, 0x70, /* 1 */
    0xF0, 0x10, 0xF0, 0x80, 0xF0, /* 2 */
    0xF0, 0x10, 0xF0, 0x10, 0xF0, /* 3 */
    0x90, 0x90, 0xF0, 0x10, 0x10, /* 4 */
    0xF0, 0x80, 0xF0, 0x10, 0xF0, /* 5 */
    0xF0, 0x80, 0xF0, 0x90, 0xF0, /* 6 */
    0xF0, 0x10, 0x20, 0x40, 0x40, /* 7 */
    0xF0, 0x90, 0xF0, 0x90, 0xF0, /* 8 */
    0xF0, 0x90, 0xF0, 0x10, 0xF0, /* 9 */
    0xF0, 0x90, 0xF0, 0x90, 0x90, /* A */
    0xE0, 0x90, 0xE0, 0x90, 0xE0, /* B */
    0xF0, 0x80, 0x80, 0x80, 0xF0, /* C */
    0xE0, 0x90, 0x90, 0x90, 0xE0, /* D */
    0xF0, 0x80, 0xF0, 0x80, 0xF0, /* E */
    0xF0, 0x80, 0xF0, 0x80, 0x80  /* F */
};

/* ── Init & ROM loading ──────────────────────────────────────────────────── */

void chip8_init(Chip8 *c) {
    memset(c, 0, sizeof(Chip8));
    c->pc = 0x200;
    memcpy(c->memory, FONTSET, sizeof(FONTSET));
    srand((unsigned int)time(NULL));
}

void chip8_load_rom(Chip8 *c, const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) {
        fprintf(stderr, "Error: cannot open ROM '%s'\n", path);
        exit(1);
    }

    fseek(f, 0, SEEK_END);
    long fsize = ftell(f);
    rewind(f);

    size_t max_size = sizeof(c->memory) - 0x200;

    if (fsize <= 0) {
        fprintf(stderr, "Error: ROM '%s' is empty or unreadable\n", path);
        fclose(f);
        exit(1);
    }

    if ((size_t)fsize > max_size) {
        fprintf(stderr, "Warning: ROM '%s' exceeds available memory and was truncated\n", path);
        fsize = max_size;
    }

    fread(c->memory + 0x200, 1, fsize, f);
    fclose(f);
}

/* ── CPU cycle ───────────────────────────────────────────────────────────── */

void chip8_cycle(Chip8 *c) {
    /* Fetch */
    uint16_t opcode = ((uint16_t)c->memory[c->pc] << 8) | c->memory[c->pc + 1];
    c->pc += 2;

    /* Commonly needed nibbles / bytes */
    uint8_t  x   = (opcode & 0x0F00) >> 8;
    uint8_t  y   = (opcode & 0x00F0) >> 4;
    uint8_t  n   =  opcode & 0x000F;
    uint8_t  nn  =  opcode & 0x00FF;
    uint16_t nnn =  opcode & 0x0FFF;

    /* Decode & execute */
    switch (opcode & 0xF000) {

    /* ── 0x0--- ────────────────────────────────────────────────────────── */
    case 0x0000:
        switch (opcode) {
        case 0x00E0: /* Clear display */
            memset(c->display, 0, sizeof(c->display));
            c->draw_flag = 1;
            break;
        case 0x00EE: /* Return from subroutine */
            c->sp--;
            c->pc = c->stack[c->sp];
            break;
        default:
            /* 0x0NNN — call machine-code routine, not needed for ROMs */
            printf("Unknown opcode: 0x%04X\n", opcode);
            break;
        }
        break;

    /* ── 0x1NNN  Jump ─────────────────────────────────────────────────── */
    case 0x1000:
        c->pc = nnn;
        break;

    /* ── 0x2NNN  Call subroutine ──────────────────────────────────────── */
    case 0x2000:
        c->stack[c->sp] = c->pc;
        c->sp++;
        c->pc = nnn;
        break;

    /* ── 0x3XNN  Skip if VX == NN ─────────────────────────────────────── */
    case 0x3000:
        if (c->V[x] == nn) c->pc += 2;
        break;

    /* ── 0x4XNN  Skip if VX != NN ─────────────────────────────────────── */
    case 0x4000:
        if (c->V[x] != nn) c->pc += 2;
        break;

    /* ── 0x5XY0  Skip if VX == VY ─────────────────────────────────────── */
    case 0x5000:
        if (c->V[x] == c->V[y]) c->pc += 2;
        break;

    /* ── 0x6XNN  VX = NN ──────────────────────────────────────────────── */
    case 0x6000:
        c->V[x] = nn;
        break;

    /* ── 0x7XNN  VX += NN  (no carry flag) ───────────────────────────── */
    case 0x7000:
        c->V[x] += nn;
        break;

    /* ── 0x8---  Register ALU ─────────────────────────────────────────── */
    case 0x8000: {
        uint8_t flag;
        switch (n) {
        case 0x0: /* VX = VY */
            c->V[x] = c->V[y];
            break;
        case 0x1: /* VX |= VY */
            c->V[x] |= c->V[y];
            break;
        case 0x2: /* VX &= VY */
            c->V[x] &= c->V[y];
            break;
        case 0x3: /* VX ^= VY */
            c->V[x] ^= c->V[y];
            break;
        case 0x4: { /* VX += VY, VF = carry */
            uint16_t result = (uint16_t)c->V[x] + c->V[y];
            flag = (result > 0xFF) ? 1 : 0;
            c->V[x] = result & 0xFF;
            c->V[0xF] = flag;
            break;
        }
        case 0x5: /* VX -= VY, VF = NOT borrow (1 if VX >= VY) */
            flag = (c->V[x] >= c->V[y]) ? 1 : 0;
            c->V[x] -= c->V[y];
            c->V[0xF] = flag;
            break;
        case 0x6: /* VX >>= 1, VF = old LSB */
            flag = c->V[x] & 0x1;
            c->V[x] >>= 1;
            c->V[0xF] = flag;
            break;
        case 0x7: /* VX = VY - VX, VF = NOT borrow (1 if VY >= VX) */
            flag = (c->V[y] >= c->V[x]) ? 1 : 0;
            c->V[x] = c->V[y] - c->V[x];
            c->V[0xF] = flag;
            break;
        case 0xE: /* VX <<= 1, VF = old MSB */
            flag = (c->V[x] >> 7) & 0x1;
            c->V[x] <<= 1;
            c->V[0xF] = flag;
            break;
        default:
            printf("Unknown opcode: 0x%04X\n", opcode);
            break;
        }
        break;
    }

    /* ── 0x9XY0  Skip if VX != VY ─────────────────────────────────────── */
    case 0x9000:
        if (c->V[x] != c->V[y]) c->pc += 2;
        break;

    /* ── 0xANNN  I = NNN ──────────────────────────────────────────────── */
    case 0xA000:
        c->I = nnn;
        break;

    /* ── 0xBNNN  Jump to NNN + V0 ─────────────────────────────────────── */
    case 0xB000:
        c->pc = nnn + c->V[0];
        break;

    /* ── 0xCXNN  VX = rand() & NN ─────────────────────────────────────── */
    case 0xC000:
        c->V[x] = (uint8_t)(rand() & 0xFF) & nn;
        break;

    /* ── 0xDXYN  Draw sprite ──────────────────────────────────────────── */
    case 0xD000: {
        /*
         * Draw N-byte sprite from memory[I] at (VX % 64, VY % 32).
         * Pixels are XOR'd; if any lit pixel is turned off, VF = 1.
         * Sprite pixels that go past the screen edge wrap around.
         */
        uint8_t vx = c->V[x] % 64;
        uint8_t vy = c->V[y] % 32;
        uint8_t height = n;
        c->V[0xF] = 0;

        for (int row = 0; row < height; row++) {
            uint8_t sprite_byte = c->memory[c->I + row];
            for (int col = 0; col < 8; col++) {
                if (sprite_byte & (0x80 >> col)) {
                    int px = (vx + col) % 64;
                    int py = (vy + row) % 32;
                    if (c->display[px][py]) {
                        c->V[0xF] = 1; /* collision */
                    }
                    c->display[px][py] ^= 1;
                }
            }
        }
        c->draw_flag = 1;
        break;
    }

    /* ── 0xE---  Keypad skips ─────────────────────────────────────────── */
    case 0xE000:
        switch (nn) {
        case 0x9E: /* Skip if key VX is pressed */
            if (c->keypad[c->V[x]]) c->pc += 2;
            break;
        case 0xA1: /* Skip if key VX is NOT pressed */
            if (!c->keypad[c->V[x]]) c->pc += 2;
            break;
        default:
            printf("Unknown opcode: 0x%04X\n", opcode);
            break;
        }
        break;

    /* ── 0xF---  Misc ─────────────────────────────────────────────────── */
    case 0xF000:
        switch (nn) {
        case 0x07: /* VX = delay_timer */
            c->V[x] = c->delay_timer;
            break;
        case 0x0A: {
            /*
             * Wait for a key press. Stall by rewinding PC so this
             * instruction re-executes next cycle until a key is held.
             */
            int key = -1;
            for (int i = 0; i < 16; i++) {
                if (c->keypad[i]) { key = i; break; }
            }
            if (key == -1) {
                c->pc -= 2; /* re-execute */
            } else {
                c->V[x] = (uint8_t)key;
            }
            break;
        }
        case 0x15: /* delay_timer = VX */
            c->delay_timer = c->V[x];
            break;
        case 0x18: /* sound_timer = VX */
            c->sound_timer = c->V[x];
            break;
        case 0x1E: /* I += VX */
            c->I += c->V[x];
            break;
        case 0x29: /* I = address of font sprite for digit VX (0x0–0xF) */
            c->I = c->V[x] * 5;
            break;
        case 0x33: /* BCD: memory[I..I+2] = hundreds, tens, ones */
            c->memory[c->I]     = c->V[x] / 100;
            c->memory[c->I + 1] = (c->V[x] / 10) % 10;
            c->memory[c->I + 2] = c->V[x] % 10;
            break;
        case 0x55: /* Store V0–VX in memory starting at I */
            for (int i = 0; i <= x; i++) {
                c->memory[c->I + i] = c->V[i];
            }
            break;
        case 0x65: /* Load V0–VX from memory starting at I */
            for (int i = 0; i <= x; i++) {
                c->V[i] = c->memory[c->I + i];
            }
            break;
        default:
            printf("Unknown opcode: 0x%04X\n", opcode);
            break;
        }
        break;

    default:
        printf("Unknown opcode: 0x%04X\n", opcode);
        break;
    }
}

/* ── Timer update (call at 60 Hz) ───────────────────────────────────────── */

void chip8_update_timers(Chip8 *c) {
    if (c->delay_timer > 0) c->delay_timer--;
    if (c->sound_timer > 0) c->sound_timer--;
}
