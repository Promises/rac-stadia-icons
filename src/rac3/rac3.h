/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (c) 2026 the OpenRAC contributors
 * Copyright (c) 2026 Henning Berge
 *
 * The stadia-icons mod (README.md): Up Your Arsenal's fonts, which are not Ratchet & Clank's (src/rac3/rac3.c).
 */
#ifndef STADIA_ICONS_RAC3_H
#define STADIA_ICONS_RAC3_H

#include <stdint.h>

#include "openrac/openrac_mod.h"

#include "paint.h"

#define STADIA_ICONS_RAC3_FONTS 2
#define STADIA_ICONS_RAC3_TABLES 2 /* the single-player programs', multiplayer's */

/* Where a disc's programs keep the font table: +0 the two fonts' headers, +8 their glyph tables. */
typedef struct stadia_icons_rac3_disc {
    const char* version;
    uint32_t tables[STADIA_ICONS_RAC3_TABLES];
} stadia_icons_rac3_disc;

extern const stadia_icons_rac3_disc stadia_icons_rac3_discs[2];

/* One button of a font: its cell in its image, and the palette that only it is drawn with. */
typedef struct stadia_icons_rac3_icon {
    uint32_t texels, palette;    /* addresses */
    int width, height, bits;     /* the image's, 4 or 8 bits a texel */
    int x, y, w, h;              /* the cell */
    int colours;                 /* the palette's, 16 or 256 (CSM1 order) */
} stadia_icons_rac3_icon;

typedef struct stadia_icons_rac3_font {
    uint32_t header, glyphs;
    stadia_icons_rac3_icon icons[STADIA_ICONS_CELLS]; /* bytes 0x10 to 0x19 */
    stadia_icons_rac3_icon blank;                     /* 0x1A, the tab with no letters */
} stadia_icons_rac3_font;

/* Reads font `font` of the table at `table`. 0 when it is there and laid out as the game's, else 1. */
int stadia_icons_rac3_read(const uint8_t* memory, uint32_t table, int font,
                           stadia_icons_rac3_font* out);

/* FNV-1a over the ten buttons and the blank tab: their cells and palettes. The same number for the
 * game's own buttons wherever the font is loaded. */
uint32_t stadia_icons_rac3_hash(const uint8_t* memory, const stadia_icons_rac3_font* font);

/* 1 when `hash` is the game's own fonts'. */
int stadia_icons_rac3_known(uint32_t hash);

/* What painting a font writes. */
typedef struct stadia_icons_rac3_plan {
    uint8_t cells[STADIA_ICONS_CELLS][STADIA_ICONS_CELL_H][32]; /* palette entries */
    uint8_t palettes[STADIA_ICONS_CELLS][1024];
} stadia_icons_rac3_plan;
void stadia_icons_rac3_plan_paint(const uint8_t* memory, const stadia_icons_rac3_font* font,
                                  stadia_icons_rac3_plan* plan);
void stadia_icons_rac3_apply(uint8_t* memory, const stadia_icons_rac3_font* font,
                             const stadia_icons_rac3_plan* plan);

/* The mod's load for this game: takes the tick. 0, or 1 with the reason given to api->fail. */
int stadia_icons_rac3_load(const openrac_api* api, openrac_mod* mod);

#endif /* STADIA_ICONS_RAC3_H */
