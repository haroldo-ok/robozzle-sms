#ifndef ROBOZZLE_H
#define ROBOZZLE_H

#include "SMSlib.h"

/* ---- Grid dimensions (matches the original RoboZZle 16x12 board) ---- */
#define GRID_W 16
#define GRID_H 12

/* ---- Directions ---- */
#define DIR_RIGHT 0
#define DIR_DOWN  1
#define DIR_LEFT  2
#define DIR_UP    3

/* ---- Instruction "color condition" ---- */
#define COND_ANY 0
#define COND_R   1
#define COND_G   2
#define COND_B   3

/* ---- Instruction actions ---- */
#define ACT_EMPTY   0
#define ACT_FWD     1
#define ACT_TURNL   2
#define ACT_TURNR   3
#define ACT_PAINT_R 4
#define ACT_PAINT_G 5
#define ACT_PAINT_B 6
#define ACT_CALL1   7
#define ACT_CALL2   8
#define ACT_CALL3   9
#define ACT_CALL4   10
#define ACT_CALL5   11
#define ACT_COUNT   12

/* ---- Floor colors (also reused for painted tiles) ---- */
#define FLOOR_R 1
#define FLOOR_G 2
#define FLOOR_B 3

/* ---- Program limits ---- */
#define NUM_FUNCS   5
#define MAX_INSTR   10     /* real puzzle DB uses function lengths up to 10 */
#define MAX_STEPS   1000   /* matches original MAX_STEPS action budget    */
#define MAX_CALLDEPTH 48   /* reduced from the original's 4096 to fit RAM */

/* ---- Allowed-paint bitmask bits (matches Puzzle.allowedCommands) ---- */
#define ALLOW_R 1
#define ALLOW_G 2
#define ALLOW_B 4

/* One instruction slot: a color condition + an action */
typedef struct {
    unsigned char cond;
    unsigned char act;
} Instr;

/* Game end conditions, mirroring ProgramState.GameEnd */
typedef enum {
    END_NONE = 0,
    END_WIN,
    END_FALL,
    END_PROGENDED,
    END_STACKOVERFLOW,
    END_MAXSTEPS
} GameEnd;

/* ---------------- engine.c ---------------- */
extern unsigned char g_wall[GRID_H][GRID_W];    /* 1 = off-grid/wall, fixed for the puzzle  */
extern unsigned char g_floor[GRID_H][GRID_W];   /* runtime floor colors (mutated by painting) */
extern unsigned char g_starAlive[GRID_H][GRID_W];
extern unsigned int  g_starsRemaining;
extern unsigned char g_robotX, g_robotY, g_robotDir;
extern unsigned char g_robotStartX, g_robotStartY, g_robotStartDir;
extern unsigned char g_ipFunc, g_ipInstr;
extern unsigned int  g_totalSteps, g_actionCount;
extern Instr g_prog[NUM_FUNCS][MAX_INSTR];
extern unsigned char g_funcLen[NUM_FUNCS];
extern unsigned char g_allowed;
extern char g_title[30];

void engine_clearProgram(void);
void engine_resetRun(void);          /* reset robot/floor/stars from current g_wall/g_floor-origin data */
GameEnd engine_step(void);
unsigned char engine_isWall(unsigned char x, unsigned char y);

/* ---------------- puzzle_bank.c ---------------- */
/* Puzzles live compressed in banked ROM (see puzzle_bank_meta.h); this loads
 * puzzle `seq` (0-based) into the g_wall/g_floor/g_starAlive/g_funcLen/etc.
 * globals above (and g_title), ready for engine_resetRun()-style play. */
void pb_loadPuzzle(unsigned int seq);
/* Reads just the title of puzzle `seq` into buf (up to maxlen-1 chars + NUL),
 * without touching gameplay state -- used for menu listing. */
void pb_readTitle(unsigned int seq, char *buf, unsigned char maxlen);

/* ---------------- tiles.c ---------------- */
void tiles_setup(void);
unsigned char tiles_forCond(unsigned char cond);           /* floor/empty tile for a condition color */
unsigned char tiles_forInstr(unsigned char cond, unsigned char act);

#define TILE_FONT_BASE   0
#define TILE_BG_BASE     96
#define TILE_ROBOT_BASE  200   /* 200..203, one per direction */
#define TILE_STAR        204
#define TILE_CURSOR       205

/* BG palette indices */
#define PAL_BLACK 0
#define PAL_WHITE 1
#define PAL_GRAY  2
#define PAL_RED   3
#define PAL_GREEN 4
#define PAL_BLUE  5

/* Sprite palette indices */
#define SPAL_ROBOT_BODY 1
#define SPAL_STAR       2
#define SPAL_CURSOR     3

/* ---------------- ui.c ---------------- */
void ui_drawGrid(void);
void ui_drawRobotSprite(void);
void ui_drawStarSprites(void);
void ui_drawEditor(unsigned char curFunc, unsigned char curInstr, unsigned char showCursor);
void ui_drawStatus(const char *msg);
void ui_clearMessage(void);
void ui_menuDraw(unsigned int pageTop, unsigned char cursor, unsigned char pageSize);

#endif
