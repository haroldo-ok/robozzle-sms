#include <string.h>
#include "robozzle.h"
#include "puzzle_bank_meta.h"

#define GRID_ORIGIN_X 0
#define GRID_ORIGIN_Y 1

#define EDIT_ORIGIN_X 19
#define EDIT_LABEL_X  17
#define EDIT_ROW(f)   (1 + (f)*2)

#define STATUS_ROW 14

#define MENU_LIST_ROW 5
#define MENU_HINT_ROW 20
#define MENU_PAGEINFO_ROW 22

static unsigned char floorToCond(unsigned char floorColor) {
    return floorColor; /* FLOOR_R==COND_R etc, values line up by design */
}

void ui_drawGrid(void) {
    unsigned char x, y, tile;

    SMS_printatXY(0, 0, (const unsigned char*)g_title);

    for (y = 0; y < GRID_H; y++) {
        for (x = 0; x < GRID_W; x++) {
            if (engine_isWall(x, y))
                tile = TILE_FONT_BASE; /* blank/black tile */
            else
                tile = tiles_forCond(floorToCond(g_floor[y][x]));
            SMS_setTileatXY(GRID_ORIGIN_X + x, GRID_ORIGIN_Y + y, tile);
        }
    }
}

void ui_drawStarSprites(void) {
    unsigned char x, y;
    for (y = 0; y < GRID_H; y++)
        for (x = 0; x < GRID_W; x++)
            if (g_starAlive[y][x])
                SMS_addSprite((GRID_ORIGIN_X + x) * 8, (GRID_ORIGIN_Y + y) * 8, TILE_STAR);
}

void ui_drawRobotSprite(void) {
    unsigned char tile = TILE_ROBOT_BASE + g_robotDir;
    SMS_addSprite((GRID_ORIGIN_X + g_robotX) * 8, (GRID_ORIGIN_Y + g_robotY) * 8, tile);
}

void ui_drawEditor(unsigned char curFunc, unsigned char curInstr, unsigned char showCursor) {
    unsigned char f, i, tile, len;
    unsigned char lbl[3];

    lbl[0] = 'F'; lbl[2] = 0;

    for (f = 0; f < NUM_FUNCS; f++) {
        lbl[1] = '1' + f;
        len = g_funcLen[f];
        SMS_printatXY(EDIT_LABEL_X, EDIT_ROW(f), lbl);

        for (i = 0; i < MAX_INSTR; i++) {
            if (i >= len)
                tile = TILE_FONT_BASE; /* locked/unavailable slot (blank) */
            else
                tile = tiles_forInstr(g_prog[f][i].cond, g_prog[f][i].act);
            SMS_setTileatXY(EDIT_ORIGIN_X + i, EDIT_ROW(f), tile);
        }
    }

    if (showCursor) {
        unsigned char px = (EDIT_ORIGIN_X + curInstr) * 8;
        unsigned char py = EDIT_ROW(curFunc) * 8;
        SMS_addSprite(px, py, TILE_CURSOR);
    }
}

void ui_drawStatus(const char *msg) {
    unsigned char buf[33];
    unsigned char i;
    for (i = 0; i < 32 && msg[i]; i++) buf[i] = msg[i];
    for (; i < 32; i++) buf[i] = ' ';
    buf[32] = 0;
    SMS_printatXY(0, STATUS_ROW, buf);
}

void ui_clearMessage(void) {
    ui_drawStatus("");
}

/* Paginated puzzle browser: shows puzzles [pageTop .. pageTop+pageSize) with
 * row `cursor` highlighted. Titles are fetched fresh from banked ROM each
 * call via pb_readTitle(), since with 10000+ puzzles nothing is cached. */
void ui_menuDraw(unsigned int pageTop, unsigned char cursor, unsigned char pageSize) {
    unsigned char i;
    char titleBuf[26];
    unsigned char buf[30];
    unsigned char j;
    unsigned int shown = 0;

    SMS_printatXY(2, 1, (const unsigned char*)"ROBOZZLE");
    SMS_printatXY(2, 3, (const unsigned char*)"SELECT A PUZZLE:");

    for (i = 0; i < pageSize; i++) {
        unsigned int seq = pageTop + i;
        if (seq >= TOTAL_PUZZLES) {
            SMS_printatXY(2, MENU_LIST_ROW + i, (const unsigned char*)"                            ");
            continue;
        }
        pb_readTitle(seq, titleBuf, sizeof(titleBuf));
        j = 0;
        buf[j++] = (i == cursor) ? '>' : ' ';
        buf[j++] = ' ';
        {
            const char *t = titleBuf;
            while (*t && j < 28) buf[j++] = *t++;
        }
        while (j < 29) buf[j++] = ' ';
        buf[j] = 0;
        SMS_printatXY(2, MENU_LIST_ROW + i, buf);
        shown++;
    }

    {
        unsigned int selSeq = pageTop + cursor;
        unsigned char pb[30];
        unsigned int n1 = selSeq + 1;
        unsigned char k = 0;
        char tmp[6];
        unsigned char tl = 0;

        /* "PUZZLE N OF TOTAL" -- built manually, no sprintf on this target */
        strcpy((char*)pb, "PUZZLE ");
        k = strlen((char*)pb);
        if (n1 == 0) { tmp[tl++] = '0'; }
        else { unsigned int v = n1; while (v) { tmp[tl++] = '0' + (v % 10); v /= 10; } }
        while (tl) pb[k++] = tmp[--tl];
        pb[k++] = ' '; pb[k++] = 'O'; pb[k++] = 'F'; pb[k++] = ' ';
        { unsigned int v = TOTAL_PUZZLES; tl = 0; while (v) { tmp[tl++] = '0' + (v % 10); v /= 10; } while (tl) pb[k++] = tmp[--tl]; }
        pb[k] = 0;
        SMS_printatXY(2, MENU_PAGEINFO_ROW, pb);
    }

    SMS_printatXY(2, MENU_HINT_ROW, (const unsigned char*)"D-PAD:MOVE L/R:PAGE BTN1:GO");
    SMS_printatXY(2, MENU_HINT_ROW + 1, (const unsigned char*)"HOLD BTN2+U/D: JUMP 10 PAGES");
    (void)shown;
}
