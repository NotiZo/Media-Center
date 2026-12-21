/* game.c - Stacker
 *
 * A row of blocks slides left and right. Press SELECT to drop it onto the
 * stack. Blocks that don't land on the row below are cut off. Reach the
 * top row to win; lose when no blocks are left. The row gets faster and
 * narrower as you climb. The LEDs show how high you are.
 *
 * Each row is stored as a bitmask: bit i set = column i has a block.
 * That makes the cut-off check a single AND:  landed = cur & rowBelow.
 */
#include "common.h"
#include "game.h"
#include "LED.h"
#include "sound.h"
#include <stdio.h>                     /* sprintf */

/*---------------- board layout -------------------------------------------*/
#define COLS      7                    /* columns across                  */
#define ROWS      12                   /* rows to the top                 */
#define CELL_W    40                   /* 7 * 40 = 280 px wide            */
#define CELL_H    18                   /* 12 * 18 = 216 px tall           */
#define GRID_X    20                   /* left edge, centres the grid     */
#define GRID_Y0   222                  /* y of row 0 (the bottom row)     */

/*---------------- speed --------------------------------------------------*/
#define STEP_MS        10              /* how often input is checked      */
#define START_SPEED_MS 160             /* time between moves on row 0     */
#define MIN_SPEED_MS   40              /* fastest it gets                 */

/*---------------- game state ---------------------------------------------*/
static unsigned int rows[ROWS];        /* placed blocks, one mask per row */
static unsigned int cur;               /* the sliding row                 */
static int level;                      /* row currently being placed      */
static int width, pos, dir;            /* sliding row: size, x, direction */
static int speedMs;
static int best = 0;                   /* best height this session        */

/*---------------- small helpers ------------------------------------------*/
static int countBits(unsigned int m) {
  int n = 0;
  while (m) { n += m & 1; m >>= 1; }
  return n;
}

/* Like the arcade: 3 blocks at the bottom, 2 from row 5, 1 from row 9 */
static int maxWidth(int row) {
  if (row >= 9) return 1;
  if (row >= 5) return 2;
  return 3;
}

static unsigned int makeRow(int w, int p) {
  return ((1u << w) - 1) << p;
}

/* Fill (on = 1) or erase (on = 0) one cell, using the bargraph as a box */
static void drawCell(int col, int row, int on, unsigned short color) {
  GLCD_SetBackColor(BG_COLOR);
  GLCD_SetTextColor(color);
  GLCD_Bargraph(GRID_X + col * CELL_W + 1, GRID_Y0 - row * CELL_H + 1,
                CELL_W - 2, CELL_H - 2, on ? 1024 : 0);
}

/* Redraw only the cells that changed between oldMask and newMask,
   so the moving row doesn't flicker                                  */
static void updateRow(int row, unsigned int oldMask, unsigned int newMask,
                      unsigned short color) {
  int c;
  for (c = 0; c < COLS; c++) {
    unsigned int bit = 1u << c;
    if ((oldMask & bit) && !(newMask & bit)) drawCell(c, row, 0, color);
    if (!(oldMask & bit) && (newMask & bit)) drawCell(c, row, 1, color);
  }
}

static void drawStatus(void) {
  char buf[21];
  sprintf(buf, " Stacker  Row %2d/%d ", level + 1, ROWS);
  GLCD_SetBackColor(Blue);
  GLCD_SetTextColor(Yellow);
  GLCD_DisplayString(0, 0, __FI, (unsigned char *)buf);
}

/* LEDs fill up from 0 to 8 as the tower gets closer to the top */
static void showLevelOnLEDs(void) {
  int lit = (level * 8) / ROWS;
  LED_Out((1u << lit) - 1);
}

/*---------------- one game -----------------------------------------------*/
/* Returns 1 = won, 0 = lost, -1 = user pressed INT0 */
static int playOnce(void) {
  int elapsed = 0;
  int r;
  uint32_t k;
  unsigned int old, landed, cut;

  for (r = 0; r < ROWS; r++) rows[r] = 0;
  level   = 0;
  width   = maxWidth(0);
  pos     = 0;
  dir     = 1;
  speedMs = START_SPEED_MS;
  cur     = makeRow(width, pos);

  GLCD_Clear(BG_COLOR);
  drawStatus();
  showLevelOnLEDs();
  updateRow(level, 0, cur, Red);
  joyReset();

  while (1) {
    if (backToMenu()) return -1;

    k = joyPressed();
    if (k & KBD_SELECT) {
      /* ---- drop the row ---- */
      landed = (level == 0) ? cur : (cur & rows[level - 1]);
      cut    = cur & ~landed;

      updateRow(level, 0, landed, Blue);      /* landed blocks turn blue  */
      if (landed) sound_tone(220, 40);        /* placement "blip"         */
      if (cut) {                               /* flash the cut-off part   */
        delay_ms(150);
        updateRow(level, cut, 0, Red);
      }

      if (landed == 0) return 0;               /* nothing left: lose       */

      rows[level] = landed;
      level++;
      if (level > best) best = level;
      showLevelOnLEDs();
      if (level == ROWS) return 1;             /* reached the top: win     */

      /* ---- next row: same width as what landed, capped by height ---- */
      width = countBits(landed);
      if (width > maxWidth(level)) width = maxWidth(level);
      pos = 0;
      dir = 1;
      cur = makeRow(width, pos);
      speedMs = speedMs * 88 / 100;            /* 12% faster each row      */
      if (speedMs < MIN_SPEED_MS) speedMs = MIN_SPEED_MS;

      drawStatus();
      updateRow(level, 0, cur, Red);
      elapsed = 0;
      continue;
    }

    /* ---- slide the row ---- */
    elapsed += STEP_MS;
    if (elapsed >= speedMs) {
      elapsed = 0;
      if (dir > 0 && pos + width >= COLS) dir = -1;   /* bounce off walls */
      else if (dir < 0 && pos <= 0)       dir = 1;
      pos += dir;
      old = cur;
      cur = makeRow(width, pos);
      updateRow(level, old, cur, Red);
    }
    delay_ms(STEP_MS);
  }
}

/*---------------- end screen ---------------------------------------------*/
/* Returns 1 = play again, 0 = back to menu */
static int endScreen(int result) {
  char buf[21];

  GLCD_SetBackColor(result ? DarkGreen : Red);
  GLCD_SetTextColor(White);
  GLCD_DisplayString(3, 0, __FI, (unsigned char *)
                     (result ? "      YOU WIN!      " : "     GAME OVER      "));
  sprintf(buf, "  Height %2d  Best %2d", level, best);
  GLCD_DisplayString(4, 0, __FI, (unsigned char *)buf);
  GLCD_DisplayString(5, 0, __FI, (unsigned char *)" SELECT = play again");
  GLCD_DisplayString(6, 0, __FI, (unsigned char *)" INT0   = menu      ");

  joyReset();
  while (1) {
    if (backToMenu()) return 0;
    if (joyPressed() & KBD_SELECT) return 1;
    delay_ms(20);
  }
}

/*---------------- mode entry point ---------------------------------------*/
void game_run(void) {
  int result;

  /* 1 + 2. play until the user leaves */
  while (1) {
    result = playOnce();
    if (result < 0) break;               /* INT0 during the game          */
    if (!endScreen(result)) break;       /* INT0 on the end screen        */
  }

  /* 3. clean up */
  LED_Out(0);
}