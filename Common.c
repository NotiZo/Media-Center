/* common.c - helpers shared by every mode */
#include "common.h"

static uint32_t prevJoy = 0;

void common_init(void) {
  LPC_GPIO2->FIODIR &= ~(1 << 10);  /* INT0 = P2.10 as input */
}

void delay_ms(int ms) {             /* rough busy-wait */
  volatile int i;
  while (ms--) for (i = 0; i < 10000; i++);
}

uint32_t joyPressed(void) {
  uint32_t now  = get_button();
  uint32_t edge = now & ~prevJoy;
  prevJoy = now;
  return edge;
}

void joyReset(void) {
  prevJoy = get_button();
}

static int int0Pressed(void) {      /* active low */
  return (LPC_GPIO2->FIOPIN & (1 << 10)) == 0;
}

int backToMenu(void) {
  if (int0Pressed()) {
    while (int0Pressed());          /* wait for release */
    delay_ms(20);                   /* debounce */
    return 1;
  }
  return 0;
}

void drawTitle(const char *title) {
  GLCD_Clear(BG_COLOR);
  GLCD_SetBackColor(Blue);
  GLCD_SetTextColor(Yellow);
  GLCD_DisplayString(0, 0, __FI, (unsigned char *)title);
  GLCD_SetBackColor(BG_COLOR);
  GLCD_SetTextColor(Black);
}