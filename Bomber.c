/* bomber.c - Bomberman: map, bombs, player, drawing and the game loop
 *
 * Move with the joystick, drop a bomb with SELECT. A bomb explodes after
 * 2 seconds in a + shape, breaking brick blocks and hurting anyone in the
 * blast, enemies included. Players and enemies block each other.
 * Clear all enemies to win. You have 3 lives, shown on the LEDs.
 * INT0 returns to the menu.
 *
 * The enemies live in bomber_enemy.c; bomber_shared.h holds what the two
 * files share. The map is a 13 x 9 grid of 24 px tiles. Only tiles that
 * change are redrawn, so the LCD does not flicker.
 */
#include "common.h"
#include "bomber.h"
#include "bomber_shared.h"
#include "LED.h"
#include "sound.h"
#include <stdio.h>
#include <stdlib.h>

/*---------------- shared data (declared in bomber_shared.h) ----------------*/
unsigned char map[ROWS][COLS];
int           fireT[ROWS][COLS];
Bomb          bombs[MAX_BOMBS];
Player        player;
const int     DX[4] = { 0, 1, 0, -1 };   /* up, right, down, left        */
const int     DY[4] = { -1, 0, 1, 0 };

/*---------------- drawing ------------------------------------------------*/
/* Floor colour: #006400, the same green as the sprite backgrounds.
   RGB565 = R 0, G 100/4 = 25, B 0 -> (25 << 5) = 0x0320 */
#define FLOOR_GREEN  0x0320

static void fillRect(int x, int y, int w, int h, unsigned short color) {
  GLCD_SetTextColor(color);
  GLCD_Bargraph(x, y, w, h, 1024);     /* bargraph at 100% = filled box  */
}

/*---------------- sprites -------------------------------------------------*/
/* 24 x 24 RGB565 images exported from GIMP. They are included here, so do
   NOT add the spr_*.c files to the Keil project. Their background is
   #006400, the same as FLOOR_GREEN, so they blend into the floor. */
#include "spr_wall.c"
#include "spr_brick.c"
#include "spr_bomb.c"
#include "spr_fire.c"
#include "spr_player.c"
#include "spr_enemy.c"

/* One row at a time, same upside-down fix as the gallery */
static void drawSprite(int x, int y, const unsigned char *data) {
  int row;
  for (row = 0; row < TILE; row++)
    GLCD_Bitmap(x, y + row, TILE, 1, (unsigned char *)data + row * TILE * 2);
}

/* Draw one tile. Only the top thing on it is shown:
   player > enemy > bomb > wall / brick > fire > floor */
void bomber_drawTile(int c, int r) {
  int x = GX + c * TILE, y = GY + r * TILE;
  int showPlayer = (c == player.x && r == player.y && player.lives > 0 &&
                    (player.safeT == 0 || ((player.safeT / 100) & 1) == 0));

  if (showPlayer)               drawSprite(x, y, spr_player.pixel_data);
  else if (enemy_at(c, r))      drawSprite(x, y, spr_enemy.pixel_data);
  else if (map[r][c] == BOMB)   drawSprite(x, y, spr_bomb.pixel_data);
  else if (map[r][c] == WALL)   drawSprite(x, y, spr_wall.pixel_data);
  else if (map[r][c] == BRICK)  drawSprite(x, y, spr_brick.pixel_data);
  else if (fireT[r][c] > 0)     drawSprite(x, y, spr_fire.pixel_data);
  else                          fillRect(x, y, TILE, TILE, FLOOR_GREEN);
}

void bomber_drawStatus(void) {
  char buf[21];
  sprintf(buf, " Bomber Lives %d En %d", player.lives, enemies_left());
  GLCD_SetBackColor(Blue);
  GLCD_SetTextColor(Yellow);
  GLCD_DisplayString(0, 0, __FI, (unsigned char *)buf);
}

static void showLives(void) {
  LED_Out((1u << player.lives) - 1);
}

static void drawAll(void) {
  int r, c;
  GLCD_Clear(Black);
  bomber_drawStatus();
  for (r = 0; r < ROWS; r++)
    for (c = 0; c < COLS; c++)
      bomber_drawTile(c, r);
}

/*---------------- map setup ----------------------------------------------*/
static int isStartArea(int c, int r) {
  return (c <= 2 && r <= 2);           /* keep room to place a bomb      */
}

static void buildMap(void) {
  int r, c, i;

  for (r = 0; r < ROWS; r++) {
    for (c = 0; c < COLS; c++) {
      fireT[r][c] = 0;
      if (r == 0 || c == 0 || r == ROWS - 1 || c == COLS - 1)
        map[r][c] = WALL;                              /* border         */
      else if ((r % 2 == 0) && (c % 2 == 0))
        map[r][c] = WALL;                              /* pillars        */
      else if (!isStartArea(c, r) && (rand() % 100) < 45)
        map[r][c] = BRICK;
      else
        map[r][c] = EMPTY;
    }
  }

  for (i = 0; i < MAX_BOMBS; i++) bombs[i].active = 0;
  player.x = 1;
  player.y = 1;
  player.safeT = 0;
  enemies_init();
}

/*---------------- bombs and fire -----------------------------------------*/
static void setFire(int c, int r) {
  fireT[r][c] = FIRE_MS;
  bomber_drawTile(c, r);
}

static void explode(Bomb *b) {
  int d, k, c, r, i;

  b->active = 0;
  map[b->y][b->x] = EMPTY;
  setFire(b->x, b->y);
  sound_explosion();

  for (d = 0; d < 4; d++) {
    for (k = 1; k <= RANGE; k++) {
      c = b->x + DX[d] * k;
      r = b->y + DY[d] * k;
      if (map[r][c] == WALL) break;               /* walls stop the blast */
      if (map[r][c] == BRICK) {                   /* bricks break, stop   */
        map[r][c] = EMPTY;
        setFire(c, r);
        break;
      }
      if (map[r][c] == BOMB) {                    /* chain reaction       */
        for (i = 0; i < MAX_BOMBS; i++)
          if (bombs[i].active && bombs[i].x == c && bombs[i].y == r)
            bombs[i].timer = 0;
      }
      setFire(c, r);
    }
  }
}

/* How many bombs does this owner have on the map right now? */
static int bombsOwnedBy(int owner) {
  int i, n = 0;
  for (i = 0; i < MAX_BOMBS; i++)
    if (bombs[i].active && bombs[i].owner == owner) n++;
  return n;
}

/* Place a bomb at (x, y) for the player (PLAYER) or enemy number owner */
void bomber_dropBomb(int x, int y, int owner) {
  int i;
  if (map[y][x] != EMPTY) return;
  if (owner == PLAYER && bombsOwnedBy(PLAYER) >= PLAYER_BOMBS) return;
  if (owner != PLAYER && bombsOwnedBy(owner) >= 1) return;
  for (i = 0; i < MAX_BOMBS; i++) {
    if (!bombs[i].active) {
      bombs[i].active = 1;
      bombs[i].x = x;
      bombs[i].y = y;
      bombs[i].timer = FUSE_MS;
      bombs[i].owner = owner;
      map[y][x] = BOMB;
      bomber_drawTile(x, y);
      if (owner == PLAYER) sound_tone(220, 40);     /* click          */
      return;
    }
  }
}

static void updateBombsAndFire(void) {
  int i, r, c;

  for (i = 0; i < MAX_BOMBS; i++) {
    if (!bombs[i].active) continue;
    bombs[i].timer -= STEP_MS;
    if (bombs[i].timer <= 0) explode(&bombs[i]);
  }

  for (r = 1; r < ROWS - 1; r++) {
    for (c = 1; c < COLS - 1; c++) {
      if (fireT[r][c] > 0) {
        fireT[r][c] -= STEP_MS;
        if (fireT[r][c] <= 0) {
          fireT[r][c] = 0;
          bomber_drawTile(c, r);
        }
      }
    }
  }
}

/*---------------- player -------------------------------------------------*/
static void movePlayer(int d) {
  int nc = player.x + DX[d], nr = player.y + DY[d];
  int oc = player.x, orow = player.y;
  if (map[nr][nc] != EMPTY || enemy_at(nc, nr)) return;  /* blocked */
  player.x = nc;
  player.y = nr;
  bomber_drawTile(oc, orow);           /* redraw where we were (may be a bomb) */
  bomber_drawTile(player.x, player.y);
}

/* Sound effects: {frequency Hz, length ms} pairs, 0 Hz = rest, ends 0, 0 */
static const short hitNotes[]  = { 300, 80, 0, 40, 200, 140, 0, 0 };
static const short winNotes[]  = { 523, 120, 659, 120, 784, 120, 1047, 320, 0, 0 };
static const short loseNotes[] = { 392, 160, 330, 160, 262, 420, 0, 0 };

/* Fire costs a life; respawn in the start corner and blink for a while */
static void checkPlayerDeath(void) {
  int oc, orow;
  if (player.safeT > 0) return;
  if (fireT[player.y][player.x] == 0) return;

  player.lives--;
  sound_jingle(hitNotes);
  showLives();
  bomber_drawStatus();
  oc = player.x;
  orow = player.y;
  player.x = 1;
  player.y = 1;
  player.safeT = SAFE_MS;
  bomber_drawTile(oc, orow);
  bomber_drawTile(player.x, player.y);
}

static void updatePlayer(int *moveT) {
  uint32_t held;
  int d = -1;

  if (joyPressed() & KBD_SELECT) bomber_dropBomb(player.x, player.y, PLAYER);

  /* hold the stick to keep walking */
  *moveT -= STEP_MS;
  if (*moveT > 0) return;
  held = get_button();
  if      (held & KBD_UP)    d = 0;
  else if (held & KBD_RIGHT) d = 1;
  else if (held & KBD_DOWN)  d = 2;
  else if (held & KBD_LEFT)  d = 3;
  if (d >= 0) {
    movePlayer(d);
    *moveT = MOVE_MS;
  }
}

/*---------------- one game -----------------------------------------------*/
/* Returns 1 = won, 0 = lost, -1 = INT0 */
static int playOnce(void) {
  int moveT = 0, enemyT = 0;

  buildMap();
  drawAll();
  showLives();
  joyReset();

  while (1) {
    if (backToMenu()) return -1;

    updatePlayer(&moveT);

    enemyT -= STEP_MS;
    if (enemyT <= 0) {
      enemies_move();
      enemyT = ENEMY_MS;
    }

    enemies_bomb();
    updateBombsAndFire();
    enemies_checkDeaths();
    checkPlayerDeath();

    if (player.safeT > 0) {
      player.safeT -= STEP_MS;
      if (player.safeT < 0) player.safeT = 0;
      bomber_drawTile(player.x, player.y);   /* blink                    */
    }

    if (player.lives == 0)  return 0;
    if (enemies_left() == 0) return 1;

    delay_ms(STEP_MS);
  }
}

/*---------------- screens -------------------------------------------------*/
/* Waits for SELECT; the time it takes seeds the random map */
static int startScreen(void) {
  unsigned int seed = 0;

  drawTitle("     Bomberman      ");
  GLCD_DisplayString(2, 0, __FI, (unsigned char *)" Stick  = move      ");
  GLCD_DisplayString(3, 0, __FI, (unsigned char *)" SELECT = bomb      ");
  GLCD_DisplayString(4, 0, __FI, (unsigned char *)" INT0   = menu      ");
  GLCD_DisplayString(6, 0, __FI, (unsigned char *)" Clear all enemies! ");
  GLCD_DisplayString(8, 0, __FI, (unsigned char *)" SELECT to start    ");

  joyReset();
  while (1) {
    seed++;
    if (backToMenu()) return 0;
    if (joyPressed() & KBD_SELECT) {
      srand(seed);
      return 1;
    }
    delay_ms(5);
  }
}

/* Returns 1 = play again, 0 = back to menu */
static int endScreen(int won) {
  sound_jingle(won ? winNotes : loseNotes);
  GLCD_SetBackColor(won ? DarkGreen : Red);
  GLCD_SetTextColor(White);
  GLCD_DisplayString(3, 0, __FI, (unsigned char *)
                     (won ? "      YOU WIN!      " : "     GAME OVER      "));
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
void bomber_run(void) {
  int result;

  if (startScreen()) {
    while (1) {
      player.lives = START_LIVES;
      result = playOnce();
      if (result < 0) break;
      if (!endScreen(result)) break;
    }
  }

  sound_stop();
  LED_Out(0);
}