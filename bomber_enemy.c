/* bomber_enemy.c - Bomberman enemies
 *
 * Enemies wander the map, block the player, and drop a bomb every 4-7
 * seconds. Any blast kills them, so they keep out of danger:
 *   - danger map: every tile on fire or inside a bomb's + shaped blast
 *   - in danger:  breadth-first search for the nearest safe tile, then
 *                 take the first step along that path
 *   - safe:       wander, but never step into a danger tile
 *   - bombing:    only drop a bomb if a safe tile is reachable before
 *                 the fuse runs out
 */
#include "common.h"
#include "bomber_shared.h"
#include <stdlib.h>

#define ESCAPE_STEPS (FUSE_MS / ENEMY_MS - 1)  /* moves before a blast, with a margin */

typedef struct { int x, y, dir, alive, bombT; } Enemy;

static Enemy enemies[NUM_ENEMIES];
static unsigned char danger[ROWS][COLS];       /* 1 = fire now or soon */
static int numLeft;

/*---------------- set-up and queries --------------------------------------*/
void enemies_init(void) {
  static const int ex[NUM_ENEMIES] = { COLS - 2, COLS - 2, 1 };
  static const int ey[NUM_ENEMIES] = { 1, ROWS - 2, ROWS - 2 };
  int i, sx, sy;

  /* start in the three corners away from the player, with a little space */
  for (i = 0; i < NUM_ENEMIES; i++) {
    enemies[i].x = ex[i];
    enemies[i].y = ey[i];
    enemies[i].dir = rand() % 4;
    enemies[i].alive = 1;
    enemies[i].bombT = ENEMY_BOMB_MS + rand() % ENEMY_BOMB_RAND;

    sx = (ex[i] == 1) ? 1 : -1;        /* step towards the middle      */
    sy = (ey[i] == 1) ? 1 : -1;
    map[ey[i]][ex[i]] = EMPTY;
    if (map[ey[i]][ex[i] + sx] == BRICK) map[ey[i]][ex[i] + sx] = EMPTY;
    if (map[ey[i] + sy][ex[i]] == BRICK) map[ey[i] + sy][ex[i]] = EMPTY;
  }
  numLeft = NUM_ENEMIES;
}

int enemy_at(int c, int r) {
  int i;
  for (i = 0; i < NUM_ENEMIES; i++)
    if (enemies[i].alive && enemies[i].x == c && enemies[i].y == r) return 1;
  return 0;
}

int enemies_left(void) {
  return numLeft;
}

/*---------------- danger map ----------------------------------------------*/
/* Mark the tiles a bomb at (bx, by) would hit: the + shape, stopped by
   pillars and bricks (the same rules as the real explosion) */
static void markBlast(int bx, int by) {
  int d, k, c, r;
  danger[by][bx] = 1;
  for (d = 0; d < 4; d++) {
    for (k = 1; k <= RANGE; k++) {
      c = bx + DX[d] * k;
      r = by + DY[d] * k;
      if (map[r][c] == WALL || map[r][c] == BRICK) break;
      danger[r][c] = 1;
    }
  }
}

/* danger[][] = tiles on fire now, or in the blast of any bomb on the map.
   (hx, hy) adds one extra "what if I drop a bomb here" bomb; -1 = none. */
static void computeDanger(int hx, int hy) {
  int r, c, i;
  for (r = 0; r < ROWS; r++)
    for (c = 0; c < COLS; c++)
      danger[r][c] = (fireT[r][c] > 0);
  for (i = 0; i < MAX_BOMBS; i++)
    if (bombs[i].active) markBlast(bombs[i].x, bombs[i].y);
  if (hx >= 0) markBlast(hx, hy);
}

/*---------------- path finding --------------------------------------------*/
/* Can enemy `self` step onto (c, r)? Not walls, bricks, bombs, the
   player or another enemy. */
static int canEnter(int self, int c, int r) {
  int i;
  if (map[r][c] != EMPTY) return 0;
  if (c == player.x && r == player.y && player.lives > 0) return 0;
  for (i = 0; i < NUM_ENEMIES; i++)
    if (i != self && enemies[i].alive && enemies[i].x == c && enemies[i].y == r)
      return 0;
  return 1;
}

/* Breadth-first search from the enemy to the nearest tile outside danger,
   at most maxSteps moves away. Returns the first direction to walk (0-3),
   4 if it is already safe, or -1 if no safe tile can be reached in time. */
static int escapeDir(int self, int maxSteps) {
  static unsigned char seen[ROWS][COLS];
  static unsigned char qx[ROWS * COLS], qy[ROWS * COLS];
  static signed char firstDir[ROWS][COLS], dist[ROWS][COLS];
  int head = 0, tail = 0, d, c, r, nc, nr;
  int sx = enemies[self].x, sy = enemies[self].y;

  if (!danger[sy][sx]) return 4;

  for (r = 0; r < ROWS; r++)
    for (c = 0; c < COLS; c++)
      seen[r][c] = 0;
  seen[sy][sx] = 1;
  dist[sy][sx] = 0;
  qx[tail] = (unsigned char)sx; qy[tail] = (unsigned char)sy; tail++;

  while (head < tail) {
    c = qx[head]; r = qy[head]; head++;
    if (dist[r][c] >= maxSteps) continue;
    for (d = 0; d < 4; d++) {
      nc = c + DX[d];
      nr = r + DY[d];
      if (seen[nr][nc] || !canEnter(self, nc, nr)) continue;
      seen[nr][nc] = 1;
      dist[nr][nc] = (signed char)(dist[r][c] + 1);
      firstDir[nr][nc] = (signed char)((c == sx && r == sy) ? d : firstDir[r][c]);
      if (!danger[nr][nc]) return firstDir[nr][nc];   /* nearest safe tile */
      qx[tail] = (unsigned char)nc; qy[tail] = (unsigned char)nr; tail++;
    }
  }
  return -1;
}

/*---------------- behaviour, called from the game loop --------------------*/
void enemies_move(void) {
  int i, tries, d, nc, nr, oc, orow;

  for (i = 0; i < NUM_ENEMIES; i++) {
    if (!enemies[i].alive) continue;
    computeDanger(-1, -1);

    if (danger[enemies[i].y][enemies[i].x]) {
      /* in a blast zone: take the shortest way out */
      d = escapeDir(i, ROWS * COLS);
      if (d < 0 || d > 3) continue;    /* trapped: nothing to do         */
      nc = enemies[i].x + DX[d];
      nr = enemies[i].y + DY[d];
    } else {
      /* safe: wander, but never step into a blast zone. Keep going
         straight; at a wall or now and then, pick a new way */
      d = enemies[i].dir;
      for (tries = 0; tries < 8; tries++) {
        nc = enemies[i].x + DX[d];
        nr = enemies[i].y + DY[d];
        if (canEnter(i, nc, nr) && !danger[nr][nc] &&
            (tries > 0 || rand() % 4)) break;
        d = rand() % 4;
      }
      if (tries == 8) continue;        /* boxed in or all unsafe: wait   */
    }

    oc = enemies[i].x;
    orow = enemies[i].y;
    enemies[i].x = nc;
    enemies[i].y = nr;
    enemies[i].dir = d;
    bomber_drawTile(oc, orow);
    bomber_drawTile(nc, nr);
  }
}

/* Each enemy drops a bomb every 4-7 seconds, but only if it can still
   reach a safe tile before the bomb goes off */
void enemies_bomb(void) {
  int i, d;
  for (i = 0; i < NUM_ENEMIES; i++) {
    if (!enemies[i].alive) continue;
    enemies[i].bombT -= STEP_MS;
    if (enemies[i].bombT > 0) continue;

    computeDanger(enemies[i].x, enemies[i].y);       /* "what if I drop here?" */
    d = escapeDir(i, ESCAPE_STEPS);
    if (d >= 0 && d < 4) {
      bomber_dropBomb(enemies[i].x, enemies[i].y, i);
      enemies[i].bombT = ENEMY_BOMB_MS + rand() % ENEMY_BOMB_RAND;
    } else {
      enemies[i].bombT = 500;                        /* no way out: try again soon */
    }
  }
}

void enemies_checkDeaths(void) {
  int i;
  for (i = 0; i < NUM_ENEMIES; i++) {
    if (enemies[i].alive && fireT[enemies[i].y][enemies[i].x] > 0) {
      enemies[i].alive = 0;
      numLeft--;
      bomber_drawTile(enemies[i].x, enemies[i].y);
      bomber_drawStatus();
    }
  }
}