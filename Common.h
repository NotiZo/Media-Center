/* common.h - helpers shared by every mode */
#ifndef COMMON_H
#define COMMON_H

#include "LPC17xx.h"
#include "GLCD.h"
#include "KBD.h"

/* Screen background: #5DC687 -> RGB565 (11 << 11) | (49 << 5) | 16 = 0x5E30
   (the same green as the menu picture) */
#define BG_COLOR  0x5E30

#define __FI  1                     /* big font: 20 cols x 10 lines */

void     delay_ms(int ms);
uint32_t joyPressed(void);          /* directions JUST pressed (edge)   */
void     joyReset(void);            /* ignore whatever is held right now */
int      backToMenu(void);          /* 1 if INT0 was pressed            */
void     drawTitle(const char *title);
void     common_init(void);

#endif