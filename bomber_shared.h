/* bomber_shared.h - what bomber.c and bomber_enemy.c share
 *
 * bomber.c owns the map, bombs and player (it defines the variables);
 * bomber_enemy.c owns the enemies. The "extern" lines below let each
 * file use the other's data and functions.
 */
#ifndef BOMBER_SHARED_H
#define BOMBER_SHARED_H

/*---------------- layout --------------------------------------------------*/
#define COLS   13
#define ROWS   9
#define TILE   24
#define GX     4                       /* 13 * 24 = 312, centred in 320   */
#define GY     24                      /* below the title bar             */

/*---------------- timing (ms) ---------------------------------------------*/
#define STEP_MS     20                 /* one game tick                   */
#define MOVE_MS     150                /* player speed when stick is held */
#define ENEMY_MS    450                /* enemy speed                     */
#define FUSE_MS     2000               /* bomb fuse                       */
#define FIRE_MS     400                /* how long the blast stays        */
#define SAFE_MS     1500               /* invincible after losing a life  */

/*---------------- rules ---------------------------------------------------*/
#define RANGE           2              /* blast length in each direction  */
#define NUM_ENEMIES     3
#define PLAYER_BOMBS    2              /* player bombs at once            */
#define MAX_BOMBS       (PLAYER_BOMBS + NUM_ENEMIES)  /* + one per enemy  */
#define ENEMY_BOMB_MS   4000           /* enemy waits at least this long  */
#define ENEMY_BOMB_RAND 3000           /*   plus up to this much more     */
#define START_LIVES     3
#define PLAYER          (-1)           /* bomb owner: the player          */

enum { EMPTY, WALL, BRICK, BOMB };     /* what a map tile holds           */

typedef struct { int x, y, timer, active, owner; } Bomb;  /* owner: PLAYER or enemy no. */
typedef struct { int x, y, lives, safeT; } Player;        /* safeT: ms of invincibility */

/*---------------- data owned by bomber.c ----------------------------------*/
extern unsigned char map[ROWS][COLS];
extern int           fireT[ROWS][COLS];   /* ms of fire left on each tile */
extern Bomb          bombs[MAX_BOMBS];
extern Player        player;
extern const int     DX[4], DY[4];        /* up, right, down, left        */

/*---------------- functions in bomber.c -----------------------------------*/
void bomber_drawTile(int c, int r);
void bomber_drawStatus(void);
void bomber_dropBomb(int x, int y, int owner);

/*---------------- functions in bomber_enemy.c -----------------------------*/
void enemies_init(void);               /* place enemies, clear their corners */
int  enemy_at(int c, int r);           /* 1 if a live enemy is on (c, r)  */
int  enemies_left(void);
void enemies_move(void);               /* called every ENEMY_MS           */
void enemies_bomb(void);               /* called every tick               */
void enemies_checkDeaths(void);        /* called every tick               */

#endif