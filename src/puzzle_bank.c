#include "robozzle.h"
#include "puzzle_bank_meta.h"

/* After SMS_mapROMBank(n), bank n's data is visible at physical 0x8000-0xBFFF
 * regardless of which bank number it is -- that's the whole point of the
 * SEGA mapper's slot-2 window. The packer script (pack.py) linked every
 * bankN.s at address (n*0x10000 + 0x8000) specifically so this holds. */
#define SLOT2 ((const unsigned char *)0x8000)

static void mapIndexBankFor(unsigned int seq, unsigned int *localOffset) {
    unsigned int byteOff = seq * 3;
    unsigned int bankRel = byteOff / (INDEX_ENTRIES_PER_BANK * 3);
    *localOffset = byteOff - bankRel * (INDEX_ENTRIES_PER_BANK * 3);
    SMS_mapROMBank(INDEX_BANK_START + bankRel);
}

static void getIndexEntry(unsigned int seq, unsigned char *bank, unsigned int *offset) {
    unsigned int localOff;
    mapIndexBankFor(seq, &localOff);
    *bank = SLOT2[localOff];
    *offset = SLOT2[localOff + 1] | ((unsigned int)SLOT2[localOff + 2] << 8);
}

void pb_readTitle(unsigned int seq, char *buf, unsigned char maxlen) {
    unsigned char bank;
    unsigned int offset;
    unsigned char titleLen, i;

    getIndexEntry(seq, &bank, &offset);
    SMS_mapROMBank(bank);

    titleLen = SLOT2[offset];
    if (titleLen > maxlen - 1) titleLen = maxlen - 1;
    for (i = 0; i < titleLen; i++) buf[i] = (char)SLOT2[offset + 1 + i];
    buf[titleLen] = 0;
}

void pb_loadPuzzle(unsigned int seq) {
    unsigned char bank;
    unsigned int offset, p;
    unsigned char titleLen, i;
    unsigned int cellIdx;

    getIndexEntry(seq, &bank, &offset);
    SMS_mapROMBank(bank);

    titleLen = SLOT2[offset];
    for (i = 0; i < titleLen; i++) g_title[i] = (char)SLOT2[offset + 1 + i];
    g_title[titleLen] = 0;
    p = offset + 1 + titleLen;

    g_robotStartX = SLOT2[p++];
    g_robotStartY = SLOT2[p++];
    g_robotStartDir = SLOT2[p++];
    g_allowed = SLOT2[p++];
    for (i = 0; i < NUM_FUNCS; i++) g_funcLen[i] = SLOT2[p++];

    g_starsRemaining = 0;
    cellIdx = 0;
    while (cellIdx < (unsigned int)GRID_W * GRID_H) {
        unsigned char b = SLOT2[p++];
        unsigned char run = (b >> 3) + 1;
        unsigned char sym = b & 7;
        unsigned char k;
        for (k = 0; k < run; k++) {
            unsigned char x = cellIdx % GRID_W;
            unsigned char y = cellIdx / GRID_W;
            if (sym == 0) {
                g_wall[y][x] = 1;
            } else {
                unsigned char color = (sym > 3) ? sym - 3 : sym;
                g_wall[y][x] = 0;
                g_floor[y][x] = color;
                if (sym > 3) {
                    g_starAlive[y][x] = 1;
                    g_starsRemaining++;
                } else {
                    g_starAlive[y][x] = 0;
                }
            }
            cellIdx++;
        }
    }
}
