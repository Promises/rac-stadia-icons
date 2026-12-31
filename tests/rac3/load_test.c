/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (c) 2026 the OpenRAC contributors
 * Copyright (c) 2026 Henning Berge
 *
 * Up Your Arsenal: fonts made in the test, laid out as the game's (src/rac3/rac3.c), read, planned
 * and painted: only the ten cells and their palettes change, and in the shoulders' only entries the
 * blank tab does not use. Then the library as the port loads it, on both discs: it takes the tick,
 * and leaves fonts it does not know alone. With OPENRAC_RAC3_MEMORY naming the 32 MB of game memory
 * (and OPENRAC_RAC3_VERSION its disc, "pal" without it) it paints the game's own fonts too.
 */
#include "fake_api.h"

#include "rac3/rac3.h"

#define HEADER 0x00144440u
#define GLYPHS 0x00143E44u

static void put32(uint32_t a, uint32_t v) {
    memcpy(s_memory + a, &v, 4);
}
static void put16(uint32_t a, int v) {
    const int16_t w = (int16_t)v;
    memcpy(s_memory + a, &w, 2);
}

/* A glyph drawn from page `page` at (x, y), w x 16. */
static void glyph(uint32_t table, uint32_t code, uint32_t page, uint32_t x, uint32_t y, uint32_t w) {
    put32(table + code * 8u, page | (x << 16));
    put32(table + code * 8u + 4u, y | (16u << 17) | (w << 23));
}

/* Font `f` of the table at `table`: 12 palettes, a 4-bit image of 256 x 128 and an 8-bit one of
 * 64 x 64, a page a button. */
static void make_font(uint32_t table, uint32_t f) {
    const uint32_t h = HEADER + f * 0x8000u, g = GLYPHS + f * 0x8000u;
    put32(table + 4u * f, h);
    put32(table + 8u + 4u * f, g);
    put32(g - 4u, 190);
    s_memory[h] = 12;
    s_memory[h + 1] = 2;
    uint32_t at = 0x110u;
    for (uint32_t p = 0; p < 12; ++p) {
        const int is_small = p == 0 || (p >= 5 && p <= 8) || p == 11;
        s_memory[h + 0x10u + 2u * p] = is_small ? 0 : 1;
        s_memory[h + 0x11u + 2u * p] = (uint8_t)p;
        s_memory[h + 0x30u + p] = is_small ? 0x14 : 0x13;
        put32(h + 0x90u + 4u * p, at);
        for (uint32_t i = 0; i < (is_small ? 16u : 256u); ++i) {
            const uint8_t v = (uint8_t)(is_small ? i * 12u : i);
            const uint8_t colour[4] = {v, v, v, (uint8_t)(i == 0 ? 0 : 0x80)};
            memcpy(s_memory + h + at + 4u * i, colour, 4);
        }
        at += is_small ? 64u : 1024u;
    }
    s_memory[h + 0x40u] = 0x14;
    s_memory[h + 0x41u] = 0x13;
    put16(h + 0x50u, 8);
    put16(h + 0x52u, 7);
    put16(h + 0x54u, 6);
    put16(h + 0x56u, 6);
    put32(h + 0xD0u, 0x2000u);
    put32(h + 0xD4u, 0x6000u);
    memset(s_memory + h + 0x2000u, 0x32, 256u * 128u / 2u); /* entries 2 and 3: letters, the tabs */
    for (uint32_t i = 0; i < 64u * 64u; ++i) {
        s_memory[h + 0x6000u + i] = (uint8_t)(i * 7u);
    }
    glyph(g, 0x10, 1, 1, 18, 16);
    glyph(g, 0x11, 2, 0, 1, 16);
    glyph(g, 0x12, 3, 17, 1, 16);
    glyph(g, 0x13, 4, 34, 1, 16);
    for (uint32_t k = 0; k < 4; ++k) {
        glyph(g, 0x14 + k, 5 + k, 1 + 33 * k, 90, 32);
    }
    glyph(g, 0x18, 9, 18, 18, 32);
    glyph(g, 0x19, 10, 1, 35, 32);
    glyph(g, 0x1A, 11, 133, 90, 32);
}

/* 1 when the byte at `a` is one of the font's ten cells' or their palettes'. */
static int of_a_button(const stadia_icons_rac3_font* f, uint32_t a) {
    for (int c = 0; c < STADIA_ICONS_CELLS; ++c) {
        const stadia_icons_rac3_icon* i = &f->icons[c];
        if (a >= i->palette && a < i->palette + (uint32_t)i->colours * 4u) {
            return 1;
        }
        if (a < i->texels || a >= i->texels + (uint32_t)(i->width * i->height * i->bits / 8)) {
            continue;
        }
        const int first = (int)(a - i->texels) * 8 / i->bits;
        for (int t = first; t < first + 8 / i->bits; ++t) {
            const int x = t % i->width, y = t / i->width;
            if (x >= i->x && x < i->x + i->w && y >= i->y && y < i->y + i->h) {
                return 1;
            }
        }
    }
    return 0;
}

static void test_paint(uint32_t table) {
    static stadia_icons_rac3_plan plan;
    static uint8_t before[STADIA_ICONS_RAM];
    memcpy(before, s_memory, STADIA_ICONS_RAM);
    for (int f = 0; f < STADIA_ICONS_RAC3_FONTS; ++f) {
        stadia_icons_rac3_font font, again;
        CHECK(stadia_icons_rac3_read(s_memory, table, f, &font) == 0);
        const uint32_t hash = stadia_icons_rac3_hash(s_memory, &font);
        stadia_icons_rac3_plan_paint(s_memory, &font, &plan);
        CHECK(stadia_icons_rac3_hash(s_memory, &font) == hash); /* a plan writes nothing */
        stadia_icons_rac3_apply(s_memory, &font, &plan);
        CHECK(stadia_icons_rac3_read(s_memory, table, f, &again) == 0);
        CHECK(memcmp(&font, &again, sizeof font) == 0);
        CHECK(stadia_icons_rac3_hash(s_memory, &font) != hash);
        CHECK(!stadia_icons_rac3_known(stadia_icons_rac3_hash(s_memory, &font)));
        for (uint32_t a = font.header; a < font.header + 0x7000u; ++a) {
            CHECK(before[a] == s_memory[a] || of_a_button(&font, a));
        }
        /* The blank tab in L1's palette, as the keys are drawn, looks as it did. */
        const stadia_icons_rac3_icon* tab = &font.blank;
        for (int c = 4; c < 8; ++c) {
            for (int y = 0; y < tab->h; ++y) {
                for (int x = 0; x < tab->w; ++x) {
                    const uint32_t at = (uint32_t)((tab->y + y) * tab->width + tab->x + x);
                    const uint32_t e = (s_memory[tab->texels + at / 2] >> (4 * (at & 1))) & 15u;
                    CHECK(memcmp(before + font.icons[c].palette + 4 * e,
                                 s_memory + font.icons[c].palette + 4 * e, 4) == 0);
                }
            }
        }
    }
    memcpy(s_memory, before, STADIA_ICONS_RAM);
}

int main(int argc, char** argv) {
    CHECK(argc == 2);
    /* Shared with the other games' tests, whose fonts are kept otherwise. */
    (void)read_level;
    (void)play_sharp;
    const openrac_mod_load_fn load = open_mod(argv[1]);

    for (int d = 0; d < 2; ++d) {
        const stadia_icons_rac3_disc* disc = &stadia_icons_rac3_discs[d];
        openrac_api api = make_api_sharp("rac3", disc->version);
        s_tick = NULL;
        s_failed[0] = '\0';
        CHECK(load(&api, NULL) == 0 && s_failed[0] == '\0' && s_tick != NULL && s_hooks == 0);
        memset(s_memory, 0, MEMORY_SIZE);
        s_tick(s_tick_user); /* nothing loaded */
        for (int t = 0; t < STADIA_ICONS_RAC3_TABLES; ++t) {
            memset(s_memory, 0, MEMORY_SIZE);
            make_font(disc->tables[t], 0);
            make_font(disc->tables[t], 1);
            test_paint(disc->tables[t]);
            /* Not the game's own: left as they are, and said once. */
            uint8_t* const copy = malloc(MEMORY_SIZE);
            CHECK(copy != NULL);
            memcpy(copy, s_memory, MEMORY_SIZE);
            const int lines = s_lines;
            s_tick(s_tick_user);
            const int said = s_lines - lines;
            s_tick(s_tick_user);
            CHECK(said == 2 && s_lines - lines == 2);
            CHECK(memcmp(copy, s_memory, MEMORY_SIZE) == 0);
            free(copy);
        }
        /* A table that points out of memory. */
        put32(disc->tables[0], 0x01FFFFF0u);
        put32(disc->tables[0] + 4u, 0xFFFFFFF0u);
        s_tick(s_tick_user);
    }
    openrac_api other = make_api("rac3", "ntsc2");
    CHECK(load(&other, NULL) != 0 && strstr(s_failed, "Up Your Arsenal") != NULL);

    const char* path = getenv("OPENRAC_RAC3_MEMORY");
    const char* version = getenv("OPENRAC_RAC3_VERSION");
    if (path != NULL && path[0] != '\0') {
        const stadia_icons_rac3_disc* disc =
            &stadia_icons_rac3_discs[version != NULL && strcmp(version, "ntsc") == 0];
        FILE* file = fopen(path, "rb");
        CHECK(file != NULL && fread(s_memory, 1, MEMORY_SIZE, file) == MEMORY_SIZE);
        fclose(file);
        int found = 0;
        for (int t = 0; t < STADIA_ICONS_RAC3_TABLES; ++t) {
            for (int f = 0; f < STADIA_ICONS_RAC3_FONTS; ++f) {
                stadia_icons_rac3_font font;
                if (stadia_icons_rac3_read(s_memory, disc->tables[t], f, &font) == 0) {
                    const uint32_t hash = stadia_icons_rac3_hash(s_memory, &font);
                    printf("table %d font %d: %08x%s\n", t, f, (unsigned)hash,
                           stadia_icons_rac3_known(hash) ? "" : ", not known");
                    CHECK(getenv("OPENRAC_RAC3_ANY") != NULL || stadia_icons_rac3_known(hash));
                    found |= 1 << t;
                }
            }
            if ((found >> t & 1) != 0) {
                test_paint(disc->tables[t]);
            }
        }
        CHECK(found != 0);
        openrac_api api = make_api_sharp("rac3", disc->version);
        CHECK(load(&api, NULL) == 0);
        s_sharp_calls = 0;
        s_tick(s_tick_user);
        CHECK(s_sharp_calls >= 1 && s_sharp_count == 20); /* a page a button and font */
        for (int p = 0; p < s_sharp_count; ++p) {
            const openrac_sharp_cell* cell = s_sharp_pages[p].cells;
            CHECK(s_sharp_pages[p].count == 1 && cell->h == 16 && (cell->w == 16 || cell->w == 32));
            CHECK(cell->x + cell->w <= s_sharp_pages[p].width);
            CHECK(cell->y + cell->h <= s_sharp_pages[p].height);
        }
        const int sent = s_sharp_calls;
        s_tick(s_tick_user);
        CHECK(s_sharp_calls == sent); /* painted once */
        const char* out = getenv("OPENRAC_RAC3_PAINTED");
        if (out != NULL) {
            file = fopen(out, "wb");
            CHECK(file != NULL && fwrite(s_memory, 1, MEMORY_SIZE, file) == MEMORY_SIZE);
            fclose(file);
        }
    }
    printf("rac3: ok\n");
    return 0;
}
