#include <stdio.h>
#include <string.h>
#include "robozzle.h"
#include "puzzle_bank_meta.h"

typedef enum { MODE_MENU, MODE_EDIT, MODE_RUN, MODE_RESULT } Mode;

#define PAGE_SIZE 14

static Mode mode = MODE_MENU;

static unsigned int menuPageTop = 0;
static unsigned char menuCursor = 0;

static unsigned int curSeq = 0;
static unsigned char curFunc = 0, curInstr = 0;
static unsigned char runTimer = 0;
static GameEnd lastEnd = END_NONE;

static void redrawMenu(void);

static unsigned int lastPageCount(void) {
    unsigned int pages = (TOTAL_PUZZLES + PAGE_SIZE - 1) / PAGE_SIZE;
    return (pages - 1) * PAGE_SIZE;
}

static unsigned char comboBackFired = 0;

static unsigned char checkBackToMenuCombo(unsigned int keys) {
    if ((keys & (PORT_A_KEY_1 | PORT_A_KEY_2)) == (PORT_A_KEY_1 | PORT_A_KEY_2)) {
        if (!comboBackFired) {
            comboBackFired = 1;
            return 1;
        }
    } else {
        comboBackFired = 0;
    }
    return 0;
}

static void backToMenu(void) {
    mode = MODE_MENU;
    SMS_displayOff();
    SMS_VRAMmemsetW(0x3800, 0x0000, 32*24*2);
    redrawMenu();
    SMS_displayOn();
}

/* cycles of action available for a given function/allowed-paint set */
static unsigned char nextAction(unsigned char act) {
    unsigned char allowed = g_allowed;
    for (;;) {
        act++;
        if (act >= ACT_COUNT) act = ACT_EMPTY;

        if (act == ACT_PAINT_R && !(allowed & ALLOW_R)) continue;
        if (act == ACT_PAINT_G && !(allowed & ALLOW_G)) continue;
        if (act == ACT_PAINT_B && !(allowed & ALLOW_B)) continue;

        if (act >= ACT_CALL1 && act <= ACT_CALL5) {
            unsigned char target = act - ACT_CALL1;
            if (g_funcLen[target] == 0) continue;
        }
        return act;
    }
}

static void drawEditScreen(void) {
    SMS_initSprites();
    ui_drawGrid();
    ui_drawRobotSprite();
    ui_drawStarSprites();
    ui_drawEditor(curFunc, curInstr, 1);
    SMS_copySpritestoSAT();
}

static void enterEdit(unsigned int seq) {
    curSeq = seq;
    SMS_displayOff();
    SMS_VRAMmemsetW(0x3800, 0x0000, 32*24*2);
    pb_loadPuzzle(curSeq);
    engine_clearProgram();
    engine_resetRun();
    curFunc = 0; curInstr = 0;
    mode = MODE_EDIT;
    drawEditScreen();
    ui_clearMessage();
    SMS_displayOn();
}

/* returns nonzero if the editor state visibly changed and needs a redraw */
static unsigned char doEditInput(unsigned int keys, unsigned int newKeys) {
    unsigned char len = g_funcLen[curFunc];
    unsigned char changed = 0;

    if (newKeys & PORT_A_KEY_UP) {
        curFunc = (curFunc == 0) ? NUM_FUNCS - 1 : curFunc - 1;
        curInstr = 0;
        changed = 1;
    }
    if (newKeys & PORT_A_KEY_DOWN) {
        curFunc = (curFunc + 1 == NUM_FUNCS) ? 0 : curFunc + 1;
        curInstr = 0;
        changed = 1;
    }
    len = g_funcLen[curFunc];
    if (len == 0) len = 1; /* keep cursor sane even on a locked function */

    if (newKeys & PORT_A_KEY_LEFT) {
        curInstr = (curInstr == 0) ? len - 1 : curInstr - 1;
        changed = 1;
    }
    if (newKeys & PORT_A_KEY_RIGHT) {
        curInstr = (curInstr + 1 >= len) ? 0 : curInstr + 1;
        changed = 1;
    }

    if (g_funcLen[curFunc] > 0) {
        if (newKeys & PORT_A_KEY_1) {
            g_prog[curFunc][curInstr].act = nextAction(g_prog[curFunc][curInstr].act);
            changed = 1;
        }
        if (newKeys & PORT_A_KEY_2) {
            unsigned char c = g_prog[curFunc][curInstr].cond;
            c = (c + 1) & 3;
            g_prog[curFunc][curInstr].cond = c;
            changed = 1;
        }
    }

    if (SMS_queryPauseRequested()) {
        SMS_resetPauseRequest();
        pb_loadPuzzle(curSeq);   /* reset floor/stars/robot, keep g_prog */
        engine_resetRun();
        mode = MODE_RUN;
        runTimer = 0;
        ui_clearMessage();
        ui_drawStatus("RUNNING... PAUSE=STOP");
        changed = 0; /* MODE_RUN will do its own drawing */
    }

    (void)keys;
    return changed;
}

static void doRunFrame(void) {
    if (SMS_queryPauseRequested()) {
        SMS_resetPauseRequest();
        pb_loadPuzzle(curSeq);
        engine_resetRun();
        mode = MODE_EDIT;
        ui_clearMessage();
        drawEditScreen();
        return;
    }

    runTimer++;
    if (runTimer < 12) {
        return;
    }
    runTimer = 0;

    lastEnd = engine_step();

    SMS_initSprites();
    ui_drawGrid();
    ui_drawRobotSprite();
    ui_drawStarSprites();
    ui_drawEditor(curFunc, curInstr, 0);
    SMS_copySpritestoSAT();

    if (lastEnd != END_NONE) {
        switch (lastEnd) {
            case END_WIN:            ui_drawStatus("YOU WIN!  BTN1=NEXT BTN2=RETRY"); break;
            case END_FALL:           ui_drawStatus("FELL OFF THE GRID!  BTN2=RETRY"); break;
            case END_PROGENDED:      ui_drawStatus("PROGRAM ENDED.  BTN2=RETRY"); break;
            case END_STACKOVERFLOW:  ui_drawStatus("TOO MUCH RECURSION! BTN2=RETRY"); break;
            case END_MAXSTEPS:       ui_drawStatus("TOO MANY STEPS!  BTN2=RETRY"); break;
            default: break;
        }
        mode = MODE_RESULT;
    }
}

static void doResultInput(unsigned int newKeys) {
    if (newKeys & PORT_A_KEY_1 && lastEnd == END_WIN) {
        unsigned int next = curSeq + 1;
        if (next >= TOTAL_PUZZLES) next = 0;
        enterEdit(next);
        return;
    }
    if (newKeys & PORT_A_KEY_2) {
        pb_loadPuzzle(curSeq);
        engine_resetRun();
        mode = MODE_EDIT;
        ui_clearMessage();
        drawEditScreen();
    }
}

static void redrawMenu(void) {
    SMS_initSprites();
    SMS_copySpritestoSAT();
    ui_menuDraw(menuPageTop, menuCursor, PAGE_SIZE);
}

void main(void) {
    unsigned int keys = 0, prevKeys = 0, newKeys;

    SMS_VRAMmemsetW(0, 0x0000, 16384);
    SMS_initSprites();
    tiles_setup();
    SMS_setSpriteMode(SPRITEMODE_NORMAL);
    SMS_displayOn();

    redrawMenu();

    for (;;) {
        SMS_waitForVBlank();
        keys = SMS_getKeysStatus();
        newKeys = keys & ~prevKeys;

        if (mode != MODE_MENU && checkBackToMenuCombo(keys)) {
            backToMenu();
            prevKeys = keys;
            continue;
        }

        switch (mode) {
            case MODE_MENU: {
                unsigned char menuChanged = 0;
                unsigned char big = (keys & PORT_A_KEY_2) ? 1 : 0;

                if (newKeys & PORT_A_KEY_UP) {
                    if (big) {
                        unsigned int jump = PAGE_SIZE * 10;
                        menuPageTop = (menuPageTop > jump) ? menuPageTop - jump : 0;
                    } else if (menuCursor > 0) {
                        menuCursor--;
                    } else if (menuPageTop > 0) {
                        menuPageTop -= PAGE_SIZE;
                        menuCursor = PAGE_SIZE - 1;
                    }
                    menuChanged = 1;
                }
                if (newKeys & PORT_A_KEY_DOWN) {
                    unsigned int last = lastPageCount();
                    if (big) {
                        unsigned int jump = PAGE_SIZE * 10;
                        menuPageTop += jump;
                        if (menuPageTop > last) menuPageTop = last;
                    } else if (menuPageTop + menuCursor + 1 < TOTAL_PUZZLES) {
                        if (menuCursor + 1 < PAGE_SIZE) {
                            menuCursor++;
                        } else {
                            menuPageTop += PAGE_SIZE;
                            menuCursor = 0;
                        }
                    }
                    menuChanged = 1;
                }
                if (newKeys & PORT_A_KEY_LEFT) {
                    menuPageTop = (menuPageTop > PAGE_SIZE) ? menuPageTop - PAGE_SIZE : 0;
                    menuChanged = 1;
                }
                if (newKeys & PORT_A_KEY_RIGHT) {
                    unsigned int last = lastPageCount();
                    menuPageTop += PAGE_SIZE;
                    if (menuPageTop > last) menuPageTop = last;
                    menuChanged = 1;
                }
                if (menuPageTop + menuCursor >= TOTAL_PUZZLES) {
                    unsigned int lastIdx = TOTAL_PUZZLES - 1;
                    menuPageTop = (lastIdx / PAGE_SIZE) * PAGE_SIZE;
                    menuCursor = lastIdx - menuPageTop;
                }
                if (menuChanged) redrawMenu();

                if (newKeys & PORT_A_KEY_1) {
                    enterEdit(menuPageTop + menuCursor);
                }
                break;
            }

            case MODE_EDIT:
                if (doEditInput(keys, newKeys))
                    drawEditScreen();
                break;

            case MODE_RUN:
                doRunFrame();
                break;

            case MODE_RESULT:
                doResultInput(newKeys);
                break;
        }

        prevKeys = keys;
    }
}

SMS_EMBED_SEGA_ROM_HEADER(9999, 0);
SMS_EMBED_SDSC_HEADER_AUTO_DATE(1, 0, "Claude port", "RoboZZle SMS",
    "Original RoboZZle-Droid engine ported to SMS with devkitSMS, full puzzle DB");
