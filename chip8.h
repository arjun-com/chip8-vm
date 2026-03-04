#ifndef CHIP8_H
#define CHIP8_H

#include <stdint.h>

typedef struct {
    uint8_t  memory[4096];
    uint8_t  V[16];           /* registers V0-VF */
    uint16_t I;               /* index register */
    uint16_t pc;              /* program counter */
    uint16_t stack[16];
    uint8_t  sp;              /* stack pointer */
    uint8_t  delay_timer;
    uint8_t  sound_timer;
    uint8_t  display[64][32]; /* display[x][y], x=col 0-63, y=row 0-31 */
    uint8_t  keypad[16];      /* key state: 1=pressed */
    uint8_t  draw_flag;       /* set when display needs redraw */
} Chip8;

void chip8_init(Chip8 *c);
void chip8_load_rom(Chip8 *c, const char *path);
void chip8_cycle(Chip8 *c);
void chip8_update_timers(Chip8 *c);

#endif /* CHIP8_H */
