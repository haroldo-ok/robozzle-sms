#include "robozzle.h"

/* ---------------------------------------------------------------------
 * Icon shapes: each is an 8x8 1-bit-per-pixel bitmap (1 byte per row,
 * bit=1 -> foreground pixel). SMS_load1bppTiles() expands a shape into
 * a real 4bpp tile using whichever two palette indices we pass it, so
 * the same handful of shapes are reused to build every condition-color
 * / action combination.
 * ------------------------------------------------------------------- */

static const unsigned char shape_empty[8] = {
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00
};
static const unsigned char shape_fwd[8] = {
    0x18,0x3C,0x7E,0x18,0x18,0x18,0x18,0x00
};
static const unsigned char shape_turnl[8] = {
    0x08,0x18,0x38,0x7F,0x38,0x18,0x08,0x00
};
static const unsigned char shape_turnr[8] = {
    0x10,0x18,0x1C,0xFE,0x1C,0x18,0x10,0x00
};
static const unsigned char shape_paint[8] = {
    0x00,0x18,0x3C,0x3C,0x3C,0x3C,0x18,0x00
};
static const unsigned char shape_call[5][8] = {
    {0x18,0x38,0x18,0x18,0x18,0x18,0x7E,0x00}, /* '1' */
    {0x3C,0x66,0x06,0x0C,0x18,0x30,0x7E,0x00}, /* '2' */
    {0x3C,0x66,0x06,0x1C,0x06,0x66,0x3C,0x00}, /* '3' */
    {0x0C,0x1C,0x3C,0x6C,0x7E,0x0C,0x0C,0x00}, /* '4' */
    {0x7E,0x60,0x7C,0x06,0x06,0x66,0x3C,0x00}, /* '5' */
};

static const unsigned char shape_star[8] = {
    0x08,0x2A,0x1C,0x77,0x1C,0x2A,0x08,0x00
};
static const unsigned char shape_robot[4][8] = {
    /* RIGHT */ {0x08,0x0C,0x7E,0xFF,0xFF,0x7E,0x0C,0x08},
    /* DOWN  */ {0x18,0x3C,0x3C,0xFF,0xFF,0x7E,0x3C,0x18},
    /* LEFT  */ {0x10,0x30,0x7E,0xFF,0xFF,0x7E,0x30,0x10},
    /* UP    */ {0x18,0x3C,0x7E,0xFF,0xFF,0x3C,0x3C,0x18},
};
static const unsigned char shape_cursor[8] = {
    0xFF,0x81,0x81,0x81,0x81,0x81,0x81,0xFF
};

static const unsigned char condColorPal[4] = { PAL_GRAY, PAL_RED, PAL_GREEN, PAL_BLUE };
static const unsigned char paintColorPal[3] = { PAL_RED, PAL_GREEN, PAL_BLUE };

/* Layout, all offsets relative to TILE_BG_BASE:
 *   +0..3   : empty/floor tile, one per condition color (0=any,1=R,2=G,3=B)
 *   +4..7   : forward arrow, one per condition color
 *   +8..11  : turn-left arrow, one per condition color
 *   +12..15 : turn-right arrow, one per condition color
 *   +16..27 : paint icon, cond(4) * targetColor(3)
 *   +28..47 : call icon,  call(5) * cond(4)
 */
#define OFF_EMPTY  0
#define OFF_FWD    4
#define OFF_TURNL  8
#define OFF_TURNR  12
#define OFF_PAINT  16
#define OFF_CALL   28

unsigned char tiles_forCond(unsigned char cond) {
    return TILE_BG_BASE + OFF_EMPTY + cond;
}

unsigned char tiles_forInstr(unsigned char cond, unsigned char act) {
    switch (act) {
        case ACT_EMPTY:   return TILE_BG_BASE + OFF_EMPTY + cond;
        case ACT_FWD:     return TILE_BG_BASE + OFF_FWD   + cond;
        case ACT_TURNL:   return TILE_BG_BASE + OFF_TURNL + cond;
        case ACT_TURNR:   return TILE_BG_BASE + OFF_TURNR + cond;
        case ACT_PAINT_R: return TILE_BG_BASE + OFF_PAINT + cond*3 + 0;
        case ACT_PAINT_G: return TILE_BG_BASE + OFF_PAINT + cond*3 + 1;
        case ACT_PAINT_B: return TILE_BG_BASE + OFF_PAINT + cond*3 + 2;
        default: /* ACT_CALL1..5 */
            return TILE_BG_BASE + OFF_CALL + (act - ACT_CALL1)*4 + cond;
    }
}

void tiles_setup(void) {
    unsigned char c, k;

    /* Load the built-in font into tiles 0-95, sets BG palette 0=black,1=white */
    SMS_autoSetUpTextRenderer();

    /* Extra BG palette entries for floor/condition colors */
    SMS_setBGPaletteColor(PAL_GRAY,  RGB(2,2,2));
    SMS_setBGPaletteColor(PAL_RED,   RGB(3,0,0));
    SMS_setBGPaletteColor(PAL_GREEN, RGB(0,3,0));
    SMS_setBGPaletteColor(PAL_BLUE,  RGB(0,0,3));

    /* Sprite palette: 0 is hardware-transparent, rest are ours */
    SMS_setSpritePaletteColor(SPAL_ROBOT_BODY, RGB(3,3,0));
    SMS_setSpritePaletteColor(SPAL_STAR,       RGB(3,3,0));
    SMS_setSpritePaletteColor(SPAL_CURSOR,     RGB(3,3,3));

    /* By default the SMS VDP reads sprite tile patterns starting at VRAM
     * 0x2000 (i.e. tile indices 256-511), not from tile 0. Our sprite tiles
     * (robot/star/cursor) live at TILE_ROBOT_BASE..TILE_CURSOR (200-205),
     * which is in the *lower* half -- so without this call the hardware
     * would look for their graphics in totally unwritten VRAM and every
     * sprite would render as fully transparent. */
    SMS_useFirstHalfTilesforSprites(1);

    for (c = 0; c < 4; c++) {
        unsigned char bg = condColorPal[c];
        SMS_load1bppTiles(shape_empty, TILE_BG_BASE + OFF_EMPTY + c, 8, bg, bg);
        SMS_load1bppTiles(shape_fwd,   TILE_BG_BASE + OFF_FWD   + c, 8, bg, PAL_BLACK);
        SMS_load1bppTiles(shape_turnl, TILE_BG_BASE + OFF_TURNL + c, 8, bg, PAL_BLACK);
        SMS_load1bppTiles(shape_turnr, TILE_BG_BASE + OFF_TURNR + c, 8, bg, PAL_BLACK);

        for (k = 0; k < 3; k++)
            SMS_load1bppTiles(shape_paint, TILE_BG_BASE + OFF_PAINT + c*3 + k, 8, bg, paintColorPal[k]);

        for (k = 0; k < 5; k++)
            SMS_load1bppTiles(shape_call[k], TILE_BG_BASE + OFF_CALL + k*4 + c, 8, bg, PAL_BLACK);
    }

    for (k = 0; k < 4; k++)
        SMS_load1bppTiles(shape_robot[k], TILE_ROBOT_BASE + k, 8, 0, SPAL_ROBOT_BODY);

    SMS_load1bppTiles(shape_star,   TILE_STAR,   8, 0, SPAL_STAR);
    SMS_load1bppTiles(shape_cursor, TILE_CURSOR, 8, 0, SPAL_CURSOR);
}
