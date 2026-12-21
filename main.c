/*----------------------------------------------------------------------------
 * COE718 Project - main menu + state machine
 * Board: MCB1700 (LPC1768)
 *
 * The menu is one full-screen picture (menu_bg, 320 x 240) with a small
 * cursor sprite (spr_arrow, 24 x 24) next to the selected option. Moving
 * the cursor only redraws two small patches: the background where the
 * cursor was, and the cursor in its new spot.
 *----------------------------------------------------------------------------*/
#include "common.h"
#include "LED.h"
#include "gallery.h"
#include "mp3.h"
#include "game.h"
#include "bomber.h"
#include "sound.h"

/* Images exported from GIMP (RGB565). Included here, so do NOT add these
   two files to the Keil project. */
#include "menu_bg.c"
#include "spr_arrow.c"

#define NUM_ITEMS  4
#define SCREEN_W   320
#define CURSOR     24                  /* cursor sprite is 24 x 24        */

typedef enum { MENU, GALLERY, MP3, GAME, BOMBER } State;

/* Top-left corner of the cursor beside each option, in menu_bg pixels.
   The words start at x = 77, so the cursor (x 48..71) sits just left. */
static const int cursorX = 48;
static const int cursorY[NUM_ITEMS] = { 78, 113, 151, 180 };

/* Menu sounds: {frequency Hz, length ms} pairs, ends with 0, 0 */
static const short selectNotes[] = { 784, 50, 1175, 90, 0, 0 };

/* Draw part of the background picture: a w x h block starting at (x, y).
   One row at a time, the same upside-down fix as the gallery. */
static void drawBg(int x, int y, int w, int h) {
  int row;
  for (row = 0; row < h; row++)
    GLCD_Bitmap(x, y + row, w, 1,
                (unsigned char *)menu_bg.pixel_data + ((y + row) * SCREEN_W + x) * 2);
}

static void drawCursor(int i) {
  int row;
  for (row = 0; row < CURSOR; row++)
    GLCD_Bitmap(cursorX, cursorY[i] + row, CURSOR, 1,
                (unsigned char *)spr_arrow.pixel_data + row * CURSOR * 2);
}

static void eraseCursor(int i) {
  drawBg(cursorX, cursorY[i], CURSOR, CURSOR);   /* put the background back */
}

static State runMenu(void) {
  static int sel = 0;                  /* remembers the last choice       */
  uint32_t k;

  drawBg(0, 0, 320, 240);              /* whole menu picture, once        */
  drawCursor(sel);
  joyReset();

  while (1) {
    k = joyPressed();
    if (k & KBD_UP) {
      eraseCursor(sel);
      sel = (sel + NUM_ITEMS - 1) % NUM_ITEMS;
      drawCursor(sel);
      sound_tone(1500, 15);                          /* tick */
    }
    if (k & KBD_DOWN) {
      eraseCursor(sel);
      sel = (sel + 1) % NUM_ITEMS;
      drawCursor(sel);
      sound_tone(1500, 15);                          /* tick */
    }
    if (k & KBD_SELECT) {
      sound_jingle(selectNotes);                     /* rising "go" */
      return (State)(sel + 1);
    }
    delay_ms(20);
  }
}

int main(void) {
  State state = MENU;

  GLCD_Init();
  KBD_Init();
  LED_Init();
  common_init();
  sound_init();                        /* Timer 1 + DAC for sound effects */

  while (1) {
    switch (state) {
      case MENU:    state = runMenu();            break;
      case GALLERY: gallery_run(); state = MENU;  break;
      case MP3:
        delay_ms(150);                 /* let the select sound finish     */
        sound_stop();                  /* the MP3 player needs the DAC    */
        mp3_run();     state = MENU;  break;
      case GAME:    game_run();    state = MENU;  break;
      case BOMBER:  bomber_run();  state = MENU;  break;
    }
  }
}