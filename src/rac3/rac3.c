/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (c) 2026 the OpenRAC contributors
 * Copyright (c) 2026 Henning Berge
 *
 * The stadia-icons mod (README.md): Up Your Arsenal, PAL and NTSC-U.
 *
 * How the fonts are kept is OpenRAC's finding, for its own key prompts
 * (port/game/rac3/keyboard_mouse/key_icons.hpp, port/game/rac3-pal/host/ui_adapter.c). The game
 * has two fonts. A table has their headers (+0, +4) and their glyph tables (+8, +0xC). A header:
 *
 *   +0x00  its palettes, +0x01 its images
 *   +0x10  16 pages of two bytes: an image and a palette
 *   +0x30  a byte a palette and +0x40 a byte an image: 0x14 for 4 bits a texel, else 8
 *   +0x50  each image's log2 width and height (int16)
 *   +0x90  each palette's offset from the header, +0xD0 each image's
 *
 * and a glyph is two words: its page (bits 0-3) and u (16-24), then its v (0-8), height (17-22) and
 * width (23-28).
 *
 * The buttons are the bytes 0x10 to 0x19, in Ratchet & Clank's order. Each has a page, and so a
 * palette, of its own: what is painted here no other glyph is drawn with. The face buttons
 * (16 x 16) and the sticks (32 x 16) are in an image of 8 bits, the shoulders (32 x 16, the tab the
 * 24 columns from 4) in the letters' of 4 bits.
 *
 * OpenRAC draws its keys, while the keyboard is in use, on the blank tab (0x1A) with L1's palette
 * and the greys of L1's letters. So the shoulders keep every entry the blank tab and their own
 * letters use, and take only the free ones: the keys look the same with the mod and without.
 *
 * The single-player programs (the title, the front end, every level) share one pair of fonts, loaded
 * at the start and never again; multiplayer loads its own. Read from the running game on both
 * discs, in the title, a level and multiplayer's menus: the buttons are the same everywhere.
 */
#include "rac3.h"

#include <stdio.h>
#include <string.h>

#include "sharp.h"
#include "stadia_icons.h"

const stadia_icons_rac3_disc stadia_icons_rac3_discs[2] = {
    {"pal", {0x001D55D0u, 0x00241458u}},
    {"ntsc", {0x001D55D0u, 0x002415D8u}},
};

/* The game's own buttons (stadia_icons_rac3_hash): both fonts', on both discs, in the single-player
 * programs and in multiplayer. A font the mod does not know is left as it is. */
static const uint32_t k_fonts[] = {0x335111E3u};

#define FIRST_GLYPH 0x10u
#define BLANK_GLYPH 0x1Au
#define HEADER_BYTES 0x110u
#define CELL_H 16

static uint32_t u32(const uint8_t* m, uint32_t a) {
    uint32_t v;
    memcpy(&v, m + a, 4);
    return v;
}
static int log2_of(const uint8_t* m, uint32_t a) {
    int16_t v;
    memcpy(&v, m + a, 2);
    return v;
}

/* A palette entry's bytes: 256 colours are in CSM1 order. */
static uint32_t entry_at(const stadia_icons_rac3_icon* icon, unsigned i) {
    return icon->colours == 256 ? ((i & ~0x18u) | ((i & 8u) << 1) | ((i & 0x10u) >> 1)) * 4u : i * 4u;
}
static unsigned get_texel(const uint8_t* m, const stadia_icons_rac3_icon* icon, int x, int y) {
    const uint32_t at = (uint32_t)((icon->y + y) * icon->width + icon->x + x);
    return icon->bits == 8 ? m[icon->texels + at] : (m[icon->texels + at / 2] >> (4 * (at & 1))) & 15u;
}
static void set_texel(uint8_t* m, const stadia_icons_rac3_icon* icon, int x, int y, unsigned v) {
    const uint32_t at = (uint32_t)((icon->y + y) * icon->width + icon->x + x);
    if (icon->bits == 8) {
        m[icon->texels + at] = (uint8_t)v;
    } else {
        uint8_t* b = &m[icon->texels + at / 2];
        *b = (uint8_t)((at & 1) != 0 ? (*b & 0x0Fu) | (v << 4) : (*b & 0xF0u) | v);
    }
}

static int read_icon(const uint8_t* m, const stadia_icons_rac3_font* f, uint32_t glyph,
                     stadia_icons_rac3_icon* out) {
    const uint32_t w0 = u32(m, f->glyphs + glyph * 8u), w4 = u32(m, f->glyphs + glyph * 8u + 4u);
    const uint32_t h = f->header, page = w0 & 15u;
    const unsigned image = m[h + 0x10u + 2u * page], palette = m[h + 0x11u + 2u * page];
    if (image >= m[h + 1u] || palette >= m[h] || image > 15 || palette > 15) {
        return 1;
    }
    const int lw = log2_of(m, h + 0x50u + 4u * image), lh = log2_of(m, h + 0x52u + 4u * image);
    if (lw < 0 || lw > 10 || lh < 0 || lh > 10) {
        return 1;
    }
    out->bits = m[h + 0x40u + image] == 0x14 ? 4 : 8;
    out->colours = m[h + 0x30u + palette] == 0x14 ? 16 : 256;
    out->width = 1 << lw;
    out->height = 1 << lh;
    out->texels = h + u32(m, h + 0xD0u + 4u * image);
    out->palette = h + u32(m, h + 0x90u + 4u * palette);
    out->x = (int)((w0 >> 16) & 0x1FFu);
    out->y = (int)(w4 & 0x1FFu);
    out->w = (int)((w4 >> 23) & 0x3Fu);
    out->h = (int)((w4 >> 17) & 0x3Fu);
    return (out->bits == 4) != (out->colours == 16) || out->x + out->w > out->width ||
           out->y + out->h > out->height || out->h != CELL_H ||
           out->texels >= STADIA_ICONS_RAM - (1u << 20) || out->palette >= STADIA_ICONS_RAM - 1024u;
}

int stadia_icons_rac3_read(const uint8_t* memory, uint32_t table, int font,
                           stadia_icons_rac3_font* out) {
    out->header = u32(memory, table + 4u * (uint32_t)font);
    out->glyphs = u32(memory, table + 8u + 4u * (uint32_t)font);
    if (out->header < 0x1000u || out->header >= STADIA_ICONS_RAM - HEADER_BYTES ||
        out->glyphs < 0x1000u || out->glyphs >= STADIA_ICONS_RAM - 0x400u ||
        ((out->header | out->glyphs) & 3u) != 0) {
        return 1;
    }
    const int32_t count = (int32_t)u32(memory, out->glyphs - 4u);
    if (count <= 'Z' || count >= 0x400) {
        return 1;
    }
    for (int c = 0; c < STADIA_ICONS_CELLS; ++c) {
        stadia_icons_rac3_icon* icon = &out->icons[c];
        const int face = c < 4, shoulder = c >= 4 && c < 8;
        if (read_icon(memory, out, FIRST_GLYPH + (uint32_t)c, icon) != 0 ||
            icon->w != (face ? 16 : 32) || icon->bits != (shoulder ? 4 : 8)) {
            return 1;
        }
        for (int k = 0; k < c; ++k) {
            if (out->icons[k].palette == icon->palette) {
                return 1; /* a palette of its own each, or painting one changes another */
            }
        }
    }
    return read_icon(memory, out, BLANK_GLYPH, &out->blank) != 0 || out->blank.w != 32 ||
           out->blank.bits != 4;
}

uint32_t stadia_icons_rac3_hash(const uint8_t* memory, const stadia_icons_rac3_font* font) {
    uint32_t h = 2166136261u;
    for (int c = 0; c <= STADIA_ICONS_CELLS; ++c) {
        const stadia_icons_rac3_icon* icon = c < STADIA_ICONS_CELLS ? &font->icons[c] : &font->blank;
        for (int y = 0; y < icon->h; ++y) {
            for (int x = 0; x < icon->w; ++x) {
                h = (h ^ get_texel(memory, icon, x, y)) * 16777619u;
            }
        }
        for (int i = 0; i < icon->colours * 4; ++i) {
            h = (h ^ memory[icon->palette + (uint32_t)i]) * 16777619u;
        }
    }
    return h;
}

int stadia_icons_rac3_known(uint32_t hash) {
    for (size_t i = 0; i < sizeof k_fonts / sizeof k_fonts[0]; ++i) {
        if (hash == k_fonts[i]) {
            return 1;
        }
    }
    return 0;
}

/* The mod's cell for a button at texel (x, y) of the game's: 24 wide, the drawing's middle where the
 * game's has its own (the face buttons' at 2, the tabs' at 2 and the sticks' at 8 columns on). */
static int art_at(int c, int x, int y) {
    const int u = c < 4 ? x + 2 : c < 8 ? x - 2 : x - 8;
    return u < 0 || u >= (int)STADIA_ICONS_CELL_W ? 0 : stadia_icons_art_texel(c, u, y);
}

static int distance(const uint8_t* a, const uint8_t* b) {
    /* Coverage counts double, and a texel's grey only as far as it covers. */
    const int cover = a[3] > b[3] ? a[3] : b[3];
    int d = 4 * (a[3] - b[3]) * (a[3] - b[3]);
    for (int k = 0; k < 3; ++k) {
        d += (a[k] - b[k]) * (a[k] - b[k]) * cover / 128;
    }
    return d;
}

/* Which of an icon's palette entries may be written: of 256, the ones the game's button uses least;
 * of a tab's 16, those neither the blank tab nor the tab's own letters use. */
static int free_entries(const uint8_t* m, const stadia_icons_rac3_font* f, int c, uint8_t out[256]) {
    const stadia_icons_rac3_icon* icon = &f->icons[c];
    int used[256] = {0}, count = 0;
    for (int y = 0; y < CELL_H; ++y) {
        for (int x = 0; x < icon->w; ++x) {
            ++used[get_texel(m, icon, x, y)];
            if (icon->bits == 4) {
                ++used[get_texel(m, &f->blank, x, y)];
            }
        }
    }
    const int most = icon->bits == 4 ? 0 : icon->w * CELL_H;
    for (int n = 0; n <= most; ++n) {
        for (int i = 0; i < icon->colours; ++i) {
            if (used[i] == n) {
                out[count++] = (uint8_t)i;
            }
        }
    }
    return count;
}

void stadia_icons_rac3_plan_paint(const uint8_t* memory, const stadia_icons_rac3_font* font,
                                  stadia_icons_rac3_plan* plan) {
    const int colours = stadia_icons_art_colours();
    for (int c = 0; c < STADIA_ICONS_CELLS; ++c) {
        const stadia_icons_rac3_icon* icon = &font->icons[c];
        uint8_t* const palette = plan->palettes[c];
        uint8_t free_list[256], want[64][4];
        int used[64] = {0}, map[64];
        const int free_count = free_entries(memory, font, c, free_list);
        memcpy(palette, memory + icon->palette, (size_t)icon->colours * 4u);
        for (int k = 0; k < colours; ++k) {
            stadia_icons_art_colour(k, want[k]);
        }
        for (int y = 0; y < CELL_H; ++y) {
            for (int x = 0; x < icon->w; ++x) {
                ++used[art_at(c, x, y)];
            }
        }
        /* An entry the game has stands in for a grey; the free ones go, one by one, to the grey the
         * picture would lose most by. An entry not written yet and free is no stand-in. */
        uint8_t open[256] = {0};
        for (int i = 0; i < free_count; ++i) {
            open[free_list[i]] = 1;
        }
        for (int next = 0;; ++next) {
            long worst = 0;
            int worst_k = -1;
            for (int k = 0; k < colours; ++k) {
                int best = -1, best_d = 0;
                for (int i = 0; i < icon->colours; ++i) {
                    const int d = distance(palette + entry_at(icon, (unsigned)i), want[k]);
                    if (!open[i] && (best < 0 || d < best_d)) {
                        best = i;
                        best_d = d;
                    }
                }
                map[k] = best;
                const long loss = best < 0 ? used[k] * 1000000L : (long)used[k] * best_d;
                if (loss > worst) {
                    worst = loss;
                    worst_k = k;
                }
            }
            if (worst_k < 0 || next >= free_count) {
                break;
            }
            memcpy(palette + entry_at(icon, free_list[next]), want[worst_k], 4);
            open[free_list[next]] = 0;
        }
        for (int y = 0; y < CELL_H; ++y) {
            for (int x = 0; x < icon->w; ++x) {
                const int k = map[art_at(c, x, y)];
                plan->cells[c][y][x] = (uint8_t)(k < 0 ? 0 : k);
            }
        }
    }
}

void stadia_icons_rac3_apply(uint8_t* memory, const stadia_icons_rac3_font* font,
                             const stadia_icons_rac3_plan* plan) {
    for (int c = 0; c < STADIA_ICONS_CELLS; ++c) {
        const stadia_icons_rac3_icon* icon = &font->icons[c];
        memcpy(memory + icon->palette, plan->palettes[c], (size_t)icon->colours * 4u);
        for (int y = 0; y < CELL_H; ++y) {
            for (int x = 0; x < icon->w; ++x) {
                set_texel(memory, icon, x, y, plan->cells[c][y][x]);
            }
        }
    }
}

/* ---- The mod ---- */

static const openrac_api* s_api;
static openrac_mod* s_mod;
static const stadia_icons_rac3_disc* s_disc;
static int s_trace;

/* A font as last looked at, and its painting. */
typedef struct seen_font {
    uint32_t header, sample, unknown;
    int painted;
    stadia_icons_rac3_font font;
    stadia_icons_rac3_plan plan;
} seen_font;
static seen_font s_seen[STADIA_ICONS_RAC3_TABLES][STADIA_ICONS_RAC3_FONTS];

/* The port's copy of the sharp cells: one page a button, since each has a palette of its own. */
#define PAGES (STADIA_ICONS_RAC3_FONTS * STADIA_ICONS_CELLS)
#define SCALE STADIA_ICONS_SHARP_SCALE
static uint8_t s_rgb[PAGES][CELL_H * 32 * 3];
static uint8_t s_sharp[PAGES][CELL_H * SCALE * 32 * SCALE * 3];
static openrac_sharp_cell s_cells[PAGES];
static openrac_sharp_page s_pages[PAGES];

static int send_sharp(seen_font* fonts) {
    if (!stadia_icons_has_sharp(s_api)) {
        return STADIA_ICONS_NO_SHARP;
    }
    int count = 0;
    for (int f = 0; f < STADIA_ICONS_RAC3_FONTS; ++f) {
        for (int c = 0; c < STADIA_ICONS_CELLS && fonts[f].painted; ++c, ++count) {
            const stadia_icons_rac3_icon* icon = &fonts[f].font.icons[c];
            const uint8_t* const palette = fonts[f].plan.palettes[c];
            const uint8_t* clear = NULL;
            for (int y = 0; y < CELL_H; ++y) {
                for (int x = 0; x < icon->w; ++x) {
                    const uint8_t* colour = palette + entry_at(icon, fonts[f].plan.cells[c][y][x]);
                    memcpy(s_rgb[count] + (y * icon->w + x) * 3, colour, 3);
                    if (clear == NULL && art_at(c, x, y) == 0) {
                        clear = colour;
                    }
                }
            }
            /* The drawing, 24 cells wide, where the painted one is; clear around it. */
            static uint8_t art[STADIA_ICONS_SHARP_BYTES];
            stadia_icons_art_sharp(c, clear, art);
            const int from = c < 4 ? 2 : c < 8 ? -2 : -8, art_w = (int)STADIA_ICONS_CELL_W * SCALE;
            for (int y = 0; y < CELL_H * SCALE; ++y) {
                for (int x = 0; x < icon->w * SCALE; ++x) {
                    const int u = x + from * SCALE;
                    memcpy(s_sharp[count] + (y * icon->w * SCALE + x) * 3,
                           u < 0 || u >= art_w ? clear : art + (y * art_w + u) * 3, 3);
                }
            }
            memset(&s_cells[count], 0, sizeof s_cells[count]);
            s_cells[count].size = sizeof s_cells[count];
            s_cells[count].x = icon->x;
            s_cells[count].y = icon->y;
            s_cells[count].w = icon->w;
            s_cells[count].h = icon->h;
            s_cells[count].rgb = s_rgb[count];
            s_cells[count].sharp = s_sharp[count];
            memset(&s_pages[count], 0, sizeof s_pages[count]);
            s_pages[count].size = sizeof s_pages[count];
            s_pages[count].width = icon->width;
            s_pages[count].height = icon->height;
            s_pages[count].scale = SCALE;
            s_pages[count].cells = &s_cells[count];
            s_pages[count].count = 1;
        }
    }
    return s_api->sharp_cells(s_mod, s_pages, count);
}

static void say(const char* text) {
    if (s_trace) {
        s_api->log(s_mod, OPENRAC_LOG_INFO, text);
    }
}

/* A row of each button and what its palette begins with: enough to see that a font is still the one
 * looked at last, without reading it all every tick. */
static uint32_t sample(const uint8_t* m, const stadia_icons_rac3_font* f) {
    uint32_t h = 2166136261u;
    for (int c = 0; c < STADIA_ICONS_CELLS; ++c) {
        for (int x = 0; x < f->icons[c].w; ++x) {
            h = (h ^ get_texel(m, &f->icons[c], x, 7)) * 16777619u;
        }
        for (uint32_t i = 0; i < 16; ++i) {
            h = (h ^ u32(m, f->icons[c].palette + 4u * i)) * 16777619u;
        }
    }
    return h;
}

static void tick(void* user) {
    (void)user;
    uint8_t* const m = s_api->memory;
    for (int t = 0; t < STADIA_ICONS_RAC3_TABLES; ++t) {
        seen_font* const fonts = s_seen[t];
        int fresh[STADIA_ICONS_RAC3_FONTS] = {0}, any = 0;
        for (int f = 0; f < STADIA_ICONS_RAC3_FONTS; ++f) {
            stadia_icons_rac3_font now;
            if (stadia_icons_rac3_read(m, s_disc->tables[t], f, &now) != 0) {
                fonts[f].header = 0; /* not loaded, or the keys are on it */
                fonts[f].painted = 0;
                continue;
            }
            const uint32_t s = sample(m, &now);
            if (now.header == fonts[f].header && s == fonts[f].sample) {
                continue;
            }
            fonts[f].header = now.header;
            fonts[f].sample = s;
            const uint32_t hash = stadia_icons_rac3_hash(m, &now);
            if (!stadia_icons_rac3_known(hash)) {
                if (hash != fonts[f].unknown) {
                    fonts[f].unknown = hash;
                    char line[96];
                    snprintf(line, sizeof line, "font %d %08x at 0x%08x: not the game's, left as it is",
                             f, (unsigned)hash, (unsigned)now.header);
                    say(line);
                }
                continue;
            }
            fonts[f].font = now;
            stadia_icons_rac3_plan_paint(m, &now, &fonts[f].plan);
            fonts[f].painted = fresh[f] = any = 1;
        }
        if (!any) {
            continue;
        }
        /* The sharp cells first: the port is to know them before it sees the painted texels. */
        const int sharp = send_sharp(fonts);
        for (int f = 0; f < STADIA_ICONS_RAC3_FONTS; ++f) {
            if (fresh[f]) {
                stadia_icons_rac3_apply(m, &fonts[f].font, &fonts[f].plan);
                fonts[f].sample = sample(m, &fonts[f].font);
                fonts[f].unknown = stadia_icons_rac3_hash(m, &fonts[f].font); /* painted: no word */
                char line[128];
                snprintf(line, sizeof line, "painted font %d at 0x%08x; sharp cells: %s", f,
                         (unsigned)fonts[f].header,
                         sharp == STADIA_ICONS_NO_SHARP ? "not in this port"
                         : sharp == OPENRAC_OK          ? "sent"
                                                        : "refused");
                say(line);
            }
        }
    }
}

int stadia_icons_rac3_load(const openrac_api* api, openrac_mod* mod) {
    s_api = api;
    s_mod = mod;
    s_disc = NULL;
    memset(s_seen, 0, sizeof s_seen);
    for (size_t i = 0; i < sizeof stadia_icons_rac3_discs / sizeof stadia_icons_rac3_discs[0]; ++i) {
        if (strcmp(api->version, stadia_icons_rac3_discs[i].version) == 0) {
            s_disc = &stadia_icons_rac3_discs[i];
        }
    }
    if (s_disc == NULL) {
        char reason[128];
        snprintf(reason, sizeof reason,
                 "stadia-icons knows Up Your Arsenal's PAL and NTSC-U discs, not %s", api->version);
        api->fail(mod, reason);
        return 1;
    }
    s_trace = api->setting_bool(mod, "trace");
    if (api->on_frame(mod, tick, NULL) != 0) {
        api->fail(mod, "no tick callback in this OpenRAC");
        return 1;
    }
    return 0;
}
