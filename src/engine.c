#include "robozzle.h"

unsigned char g_wall[GRID_H][GRID_W];
unsigned char g_floor[GRID_H][GRID_W];
unsigned char g_starAlive[GRID_H][GRID_W];
unsigned int  g_starsRemaining;
unsigned char g_robotX, g_robotY, g_robotDir;
unsigned char g_robotStartX, g_robotStartY, g_robotStartDir;
unsigned char g_ipFunc, g_ipInstr;
unsigned int  g_totalSteps, g_actionCount;
Instr g_prog[NUM_FUNCS][MAX_INSTR];
unsigned char g_funcLen[NUM_FUNCS];
unsigned char g_allowed;
char g_title[30];

/* small fixed-size call stack, replaces java.util.Stack<IP> */
static unsigned char stackFunc[MAX_CALLDEPTH];
static unsigned char stackInstr[MAX_CALLDEPTH];
static unsigned char stackPtr;

unsigned char engine_isWall(unsigned char x, unsigned char y) {
    if (x >= GRID_W || y >= GRID_H) return 1;
    return g_wall[y][x];
}

static unsigned char funcLen(unsigned char f) {
    return g_funcLen[f];
}

static unsigned char isFunctionEnded(void) {
    return funcLen(g_ipFunc) <= g_ipInstr;
}

static unsigned char isProgramEnded(void) {
    return isFunctionEnded() && stackPtr == 0;
}

void engine_clearProgram(void) {
    unsigned char f, i;
    for (f = 0; f < NUM_FUNCS; f++)
        for (i = 0; i < MAX_INSTR; i++) {
            g_prog[f][i].cond = COND_ANY;
            g_prog[f][i].act = ACT_EMPTY;
        }
}

/* resets robot position, the call stack and step counters; g_wall/g_floor/
 * g_starAlive/g_robotStart* are (re)populated by pb_loadPuzzle(), which the
 * caller should invoke first (both on first entry and on retry) */
void engine_resetRun(void) {
    g_robotX = g_robotStartX;
    g_robotY = g_robotStartY;
    g_robotDir = g_robotStartDir;
    g_ipFunc = 0;
    g_ipInstr = 0;
    stackPtr = 0;
    g_totalSteps = 0;
    g_actionCount = 0;
}

GameEnd engine_step(void) {
    Instr cur;
    unsigned char floorHere;

    if (g_actionCount >= MAX_STEPS) return END_MAXSTEPS;

    for (;;) {
        if (g_starsRemaining == 0) return END_WIN;

        if (engine_isWall(g_robotX, g_robotY) || isProgramEnded())
            return engine_isWall(g_robotX, g_robotY) ? END_FALL : END_PROGENDED;

        while (isFunctionEnded()) {
            if (stackPtr == 0) return END_PROGENDED;
            stackPtr--;
            g_ipFunc = stackFunc[stackPtr];
            g_ipInstr = stackInstr[stackPtr];
            if (isProgramEnded()) return END_PROGENDED;
        }

        cur = g_prog[g_ipFunc][g_ipInstr];

        if (cur.act == ACT_EMPTY) {
            g_ipInstr++; g_totalSteps++;
            if (isProgramEnded()) return END_PROGENDED;
            continue;
        }

        floorHere = g_floor[g_robotY][g_robotX];
        if (cur.cond != COND_ANY && cur.cond != floorHere) {
            g_totalSteps++; g_ipInstr++;
            if (isProgramEnded()) return END_PROGENDED;
            continue;
        }

        break;
    }

    g_totalSteps++; g_actionCount++;
    cur = g_prog[g_ipFunc][g_ipInstr];

    switch (cur.act) {
        case ACT_PAINT_R: g_floor[g_robotY][g_robotX] = FLOOR_R; break;
        case ACT_PAINT_G: g_floor[g_robotY][g_robotX] = FLOOR_G; break;
        case ACT_PAINT_B: g_floor[g_robotY][g_robotX] = FLOOR_B; break;

        case ACT_TURNL: g_robotDir = (g_robotDir + 3) & 3; break;
        case ACT_TURNR: g_robotDir = (g_robotDir + 1) & 3; break;

        case ACT_FWD:
            switch (g_robotDir) {
                case DIR_RIGHT: g_robotX++; break;
                case DIR_LEFT:  g_robotX--; break;
                case DIR_UP:    g_robotY--; break;
                case DIR_DOWN:  g_robotY++; break;
            }
            if (!engine_isWall(g_robotX, g_robotY) && g_starAlive[g_robotY][g_robotX]) {
                g_starAlive[g_robotY][g_robotX] = 0;
                g_starsRemaining--;
                if (g_starsRemaining == 0) return END_WIN;
            }
            if (engine_isWall(g_robotX, g_robotY)) return END_FALL;
            break;

        default: { /* ACT_CALL1..ACT_CALL5 */
            unsigned char func = cur.act - ACT_CALL1;
            g_ipInstr++;
            if (funcLen(func) > 0) {
                if (stackPtr >= MAX_CALLDEPTH) return END_STACKOVERFLOW;
                stackFunc[stackPtr] = g_ipFunc;
                stackInstr[stackPtr] = g_ipInstr;
                stackPtr++;
                g_ipFunc = func;
                g_ipInstr = 0;
            }
            g_actionCount--;  /* calling a function is not itself an "action" */
            return END_NONE;
        }
    }

    g_ipInstr++;
    while (isFunctionEnded()) {
        if (stackPtr == 0) return END_PROGENDED;
        stackPtr--;
        g_ipFunc = stackFunc[stackPtr];
        g_ipInstr = stackInstr[stackPtr];
    }
    return END_NONE;
}
