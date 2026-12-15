// main/dark_ui.c
// Full-color LVGL 9.5 UI for D-ARK -25th COLOR EVOLUTION- (Takato Matsuda Ver.)
// 240x320 portrait RGB565 with R=30 safe margins, Crimson/Pearl-White shell,
// right-side Card Slash rail, area-themed backdrops, and 16-color pixel sprites.
#include "dark_ui.h"
#include "dark_sprites.h"
#include "lvgl.h"

#include <stdio.h>
#include <string.h>

// Takato Matsuda Ver. D-Ark Shell Palette
#define COL_SHELL_RED       0xC4161CU
#define COL_SHELL_DARK_RED  0x7A0C12U
#define COL_SHELL_WHITE     0xF2F4F8U
#define COL_SHELL_GOLD      0xF4C542U
#define COL_RAIL_BG         0x181E2AU
#define COL_RAIL_IDLE       0x3A475EU
#define COL_RAIL_SLASH      0x00E5FFU
#define COL_TAB_BG          0x2A0E12U
#define COL_TAB_ACTIVE      0xF4C542U
#define COL_INK_DARK        0x161B26U
#define COL_INK_LIGHT       0xF7F9FCU

#define PET_SCALE           4
#define PET_BMP_SIZE        (DARK_SPRITE_SIZE * PET_SCALE)   /* 64x64 */
#define SUB_SCALE           3
#define SUB_BMP_SIZE        (DARK_SPRITE_SIZE * SUB_SCALE)   /* 48x48 */

typedef struct {
    uint32_t sky;
    uint32_t ground;
    uint32_t accent;
} area_theme_t;

static const area_theme_t k_area_themes[DARK_AREA_COUNT] = {
    [0] = { 0x2B6CB0U, 0x276749U, 0x68D391U }, // Shinjuku Park
    [1] = { 0x10203AU, 0x1E3A5FU, 0x38BDF8U }, // Hypnos Tower
    [2] = { 0x9C4221U, 0xC05621U, 0xF6AD55U }, // Digital Desert
    [3] = { 0x26174DU, 0x44337AU, 0xF4C542U }, // Sovereign Zone
    [4] = { 0x3B0712U, 0x6B0F1AU, 0xF87171U }, // D-Reaper Void
};

static uint16_t s_pet_buf[PET_BMP_SIZE * PET_BMP_SIZE];
static uint16_t s_sub_buf[SUB_BMP_SIZE * SUB_BMP_SIZE];

static lv_image_dsc_t s_pet_dsc = {
    .header = {
        .magic = LV_IMAGE_HEADER_MAGIC,
        .cf = LV_COLOR_FORMAT_RGB565,
        .flags = 0,
        .w = PET_BMP_SIZE,
        .h = PET_BMP_SIZE,
        .stride = PET_BMP_SIZE * 2,
    },
    .data_size = sizeof(s_pet_buf),
    .data = (const uint8_t *)s_pet_buf,
};

static lv_image_dsc_t s_sub_dsc = {
    .header = {
        .magic = LV_IMAGE_HEADER_MAGIC,
        .cf = LV_COLOR_FORMAT_RGB565,
        .flags = 0,
        .w = SUB_BMP_SIZE,
        .h = SUB_BMP_SIZE,
        .stride = SUB_BMP_SIZE * 2,
    },
    .data_size = sizeof(s_sub_buf),
    .data = (const uint8_t *)s_sub_buf,
};

// UI objects
static lv_obj_t *s_scr;
static lv_obj_t *s_hdr_title;
static lv_obj_t *s_hdr_bat;
static lv_obj_t *s_tabs[DARK_MENU_COUNT];
static lv_obj_t *s_tab_lbls[DARK_MENU_COUNT];
static lv_obj_t *s_rail_led;
static lv_obj_t *s_vp;
static lv_obj_t *s_vp_ground;
static lv_obj_t *s_vp_title;
static lv_obj_t *s_vp_sub;
static lv_obj_t *s_pet_img;
static lv_obj_t *s_sub_img;
static lv_obj_t *s_slash_beam;
static lv_obj_t *s_info_lbl;
static lv_obj_t *s_bar_top;
static lv_obj_t *s_bar_top_lbl;
static lv_obj_t *s_bar_bot;
static lv_obj_t *s_bar_bot_lbl;
static lv_obj_t *s_train_track;
static lv_obj_t *s_train_sweet;
static lv_obj_t *s_train_mark;
static lv_obj_t *s_footer;

static inline uint16_t rgb24_to_565(uint32_t rgb) {
    uint8_t r = (uint8_t)((rgb >> 16) & 0xFFU);
    uint8_t g = (uint8_t)((rgb >> 8) & 0xFFU);
    uint8_t b = (uint8_t)(rgb & 0xFFU);
    return lv_color_to_u16(lv_color_make(r, g, b));
}

static void blit_sprite(uint16_t *dst, int scale, const dark_csprite16_t *sp,
                        uint32_t bg_rgb, bool flip_x) {
    const int dim = DARK_SPRITE_SIZE * scale;
    const uint16_t bg565 = rgb24_to_565(bg_rgb);
    if (!sp) {
        for (int i = 0; i < dim * dim; i++) dst[i] = bg565;
        return;
    }

    for (int sy = 0; sy < DARK_SPRITE_SIZE; sy++) {
        const char *row = sp->rows[sy];
        for (int sx = 0; sx < DARK_SPRITE_SIZE; sx++) {
            int src_x = flip_x ? (DARK_SPRITE_SIZE - 1 - sx) : sx;
            uint32_t rgb = dark_sprite_color_rgb(row[src_x]);
            uint16_t px = (rgb == 0xFFFFFFFFU) ? bg565 : rgb24_to_565(rgb);
            int base_y = sy * scale;
            int base_x = sx * scale;
            for (int dy = 0; dy < scale; dy++) {
                uint16_t *line = dst + (base_y + dy) * dim + base_x;
                for (int dx = 0; dx < scale; dx++) {
                    line[dx] = px;
                }
            }
        }
    }
}

static dark_card_t nth_owned_card_ui(const dark_model_t *m, uint8_t idx, uint8_t *out_count) {
    uint8_t total = 0;
    dark_card_t found = DARK_CARD_NONE;
    for (int c = 1; c < DARK_CARD_COUNT; c++) {
        if (m->card_counts[c] > 0U) {
            if (total == idx) found = (dark_card_t)c;
            total++;
        }
    }
    if (out_count) *out_count = total;
    return found;
}

static void style_clean_box(lv_obj_t *obj, uint32_t bg_hex, int radius) {
    lv_obj_set_style_bg_color(obj, lv_color_hex(bg_hex), 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(obj, 0, 0);
    lv_obj_set_style_radius(obj, radius, 0);
    lv_obj_set_style_pad_all(obj, 0, 0);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
}

static lv_obj_t *make_bar(lv_obj_t *parent, int x, int y, int w, int h,
                          uint32_t bg_hex, uint32_t ind_hex) {
    lv_obj_t *b = lv_bar_create(parent);
    lv_obj_set_pos(b, x, y);
    lv_obj_set_size(b, w, h);
    lv_bar_set_range(b, 0, 100);
    lv_obj_set_style_bg_color(b, lv_color_hex(bg_hex), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_radius(b, 4, LV_PART_MAIN);
    lv_obj_set_style_bg_color(b, lv_color_hex(ind_hex), LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_obj_set_style_radius(b, 4, LV_PART_INDICATOR);
    return b;
}

void dark_ui_init(const dark_model_t *m, int battery_soc) {
    s_scr = lv_obj_create(NULL);
    style_clean_box(s_scr, COL_SHELL_RED, 0);

    // Pearl-white curved D-Ark inner bezel frame
    lv_obj_t *arc_frame = lv_obj_create(s_scr);
    lv_obj_set_pos(arc_frame, 6, 30);
    lv_obj_set_size(arc_frame, 228, 258);
    style_clean_box(arc_frame, COL_SHELL_WHITE, 18);
    lv_obj_set_style_border_color(arc_frame, lv_color_hex(COL_SHELL_DARK_RED), 0);
    lv_obj_set_style_border_width(arc_frame, 2, 0);

    // Header (inside R=30 top safe margin)
    s_hdr_title = lv_label_create(s_scr);
    lv_obj_set_pos(s_hdr_title, 24, 9);
    lv_obj_set_style_text_font(s_hdr_title, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(s_hdr_title, lv_color_hex(COL_SHELL_GOLD), 0);
    lv_label_set_text(s_hdr_title, "D-ARK 25TH");

    s_hdr_bat = lv_label_create(s_scr);
    lv_obj_set_pos(s_hdr_bat, 148, 9);
    lv_obj_set_width(s_hdr_bat, 68);
    lv_obj_set_style_text_font(s_hdr_bat, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(s_hdr_bat, lv_color_hex(COL_INK_LIGHT), 0);
    lv_obj_set_style_text_align(s_hdr_bat, LV_TEXT_ALIGN_RIGHT, 0);
    lv_label_set_text(s_hdr_bat, "");

    // Top 3 menu tabs (MAP, CARD, BTL) + Bottom 3 menu tabs (TRN, CAMP, DATA)
    for (int i = 0; i < DARK_MENU_COUNT; i++) {
        int col = i % 3;
        int y = (i < 3) ? 35 : 261;
        int x = 14 + col * 72;
        s_tabs[i] = lv_obj_create(s_scr);
        lv_obj_set_pos(s_tabs[i], x, y);
        lv_obj_set_size(s_tabs[i], 68, 21);
        style_clean_box(s_tabs[i], COL_TAB_BG, 6);

        s_tab_lbls[i] = lv_label_create(s_tabs[i]);
        lv_obj_set_style_text_font(s_tab_lbls[i], &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(s_tab_lbls[i], lv_color_hex(COL_INK_LIGHT), 0);
        lv_label_set_text(s_tab_lbls[i], dark_menu_label((dark_menu_t)i));
        lv_obj_center(s_tab_lbls[i]);
    }

    // Right-side Card Slash Rail (iconic D-Ark side card slot!)
    lv_obj_t *rail = lv_obj_create(s_scr);
    lv_obj_set_pos(rail, 222, 62);
    lv_obj_set_size(rail, 9, 194);
    style_clean_box(rail, COL_RAIL_BG, 4);

    s_rail_led = lv_obj_create(rail);
    lv_obj_set_pos(s_rail_led, 2, 10);
    lv_obj_set_size(s_rail_led, 5, 174);
    style_clean_box(s_rail_led, COL_RAIL_IDLE, 2);

    // Full-Color LCD Viewport (204x196)
    s_vp = lv_obj_create(s_scr);
    lv_obj_set_pos(s_vp, 14, 60);
    lv_obj_set_size(s_vp, 204, 196);
    style_clean_box(s_vp, 0x2B6CB0U, 10);
    lv_obj_set_style_border_color(s_vp, lv_color_hex(COL_INK_DARK), 0);
    lv_obj_set_style_border_width(s_vp, 2, 0);

    // Area ground band at bottom of viewport
    s_vp_ground = lv_obj_create(s_vp);
    lv_obj_set_pos(s_vp_ground, 0, 146);
    lv_obj_set_size(s_vp_ground, 200, 48);
    style_clean_box(s_vp_ground, 0x276749U, 0);

    // Viewport title & subtitle
    s_vp_title = lv_label_create(s_vp);
    lv_obj_set_pos(s_vp_title, 6, 4);
    lv_obj_set_width(s_vp_title, 188);
    lv_obj_set_style_text_font(s_vp_title, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(s_vp_title, lv_color_hex(COL_SHELL_GOLD), 0);
    lv_obj_set_style_text_align(s_vp_title, LV_TEXT_ALIGN_CENTER, 0);

    s_vp_sub = lv_label_create(s_vp);
    lv_obj_set_pos(s_vp_sub, 6, 22);
    lv_obj_set_width(s_vp_sub, 188);
    lv_obj_set_style_text_font(s_vp_sub, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(s_vp_sub, lv_color_hex(COL_INK_LIGHT), 0);
    lv_obj_set_style_text_align(s_vp_sub, LV_TEXT_ALIGN_CENTER, 0);

    // Full-color 64x64 Partner sprite
    s_pet_img = lv_image_create(s_vp);
    lv_image_set_src(s_pet_img, &s_pet_dsc);
    lv_obj_set_pos(s_pet_img, 68, 62);

    // Full-color 48x48 Enemy/Prop sprite
    s_sub_img = lv_image_create(s_vp);
    lv_image_set_src(s_sub_img, &s_sub_dsc);
    lv_obj_set_pos(s_sub_img, 142, 68);
    lv_obj_add_flag(s_sub_img, LV_OBJ_FLAG_HIDDEN);

    // Neon Card Slash / Matrix Evo beam overlay
    s_slash_beam = lv_obj_create(s_vp);
    lv_obj_set_pos(s_slash_beam, 0, 88);
    lv_obj_set_size(s_slash_beam, 200, 14);
    style_clean_box(s_slash_beam, COL_RAIL_SLASH, 4);
    lv_obj_add_flag(s_slash_beam, LV_OBJ_FLAG_HIDDEN);

    // Multi-line info / list label
    s_info_lbl = lv_label_create(s_vp);
    lv_obj_set_pos(s_info_lbl, 8, 42);
    lv_obj_set_width(s_info_lbl, 184);
    lv_obj_set_style_text_font(s_info_lbl, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(s_info_lbl, lv_color_hex(COL_INK_LIGHT), 0);
    lv_label_set_long_mode(s_info_lbl, LV_LABEL_LONG_WRAP);

    // Progress bars + labels (HP / Enemy HP / Charge / Bond)
    s_bar_top_lbl = lv_label_create(s_vp);
    lv_obj_set_pos(s_bar_top_lbl, 8, 134);
    lv_obj_set_width(s_bar_top_lbl, 184);
    lv_obj_set_style_text_font(s_bar_top_lbl, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(s_bar_top_lbl, lv_color_hex(COL_INK_LIGHT), 0);

    s_bar_top = make_bar(s_vp, 8, 151, 184, 10, 0x1A202CU, 0x48BB78U);

    s_bar_bot_lbl = lv_label_create(s_vp);
    lv_obj_set_pos(s_bar_bot_lbl, 8, 163);
    lv_obj_set_width(s_bar_bot_lbl, 184);
    lv_obj_set_style_text_font(s_bar_bot_lbl, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(s_bar_bot_lbl, lv_color_hex(COL_SHELL_GOLD), 0);

    s_bar_bot = make_bar(s_vp, 8, 180, 184, 8, 0x1A202CU, 0xF56565U);

    // Training sweet-spot bar
    s_train_track = lv_obj_create(s_vp);
    lv_obj_set_pos(s_train_track, 10, 146);
    lv_obj_set_size(s_train_track, 180, 22);
    style_clean_box(s_train_track, 0x1A202CU, 6);
    lv_obj_add_flag(s_train_track, LV_OBJ_FLAG_HIDDEN);

    s_train_sweet = lv_obj_create(s_train_track);
    lv_obj_set_pos(s_train_sweet, 68, 2);
    lv_obj_set_size(s_train_sweet, 44, 18);
    style_clean_box(s_train_sweet, 0x48BB78U, 4);

    s_train_mark = lv_obj_create(s_train_track);
    lv_obj_set_pos(s_train_mark, 10, 0);
    lv_obj_set_size(s_train_mark, 8, 22);
    style_clean_box(s_train_mark, COL_SHELL_GOLD, 2);

    // Footer hint (inside R=30 bottom safe margin)
    s_footer = lv_label_create(s_scr);
    lv_obj_set_pos(s_footer, 22, 293);
    lv_obj_set_width(s_footer, 196);
    lv_obj_set_style_text_font(s_footer, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(s_footer, lv_color_hex(COL_INK_LIGHT), 0);
    lv_obj_set_style_text_align(s_footer, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_text(s_footer, "UP/DN:NAV  OK:GO");

    dark_ui_render(m, battery_soc);
    lv_screen_load(s_scr);
}

static void hide_all_vp_extras(void) {
    lv_obj_add_flag(s_pet_img, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(s_sub_img, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(s_slash_beam, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(s_info_lbl, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(s_bar_top, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(s_bar_top_lbl, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(s_bar_bot, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(s_bar_bot_lbl, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(s_train_track, LV_OBJ_FLAG_HIDDEN);
}

void dark_ui_render(const dark_model_t *m, int battery_soc) {
    if (!m || !s_scr) return;

    // Header battery + mute indicator
    if (battery_soc >= 0 && battery_soc <= 100) {
        lv_label_set_text_fmt(s_hdr_bat, "%s%d%%", m->sound_enabled ? "" : "M ", battery_soc);
    } else {
        lv_label_set_text(s_hdr_bat, m->sound_enabled ? "" : "MUTE");
    }

    // Highlight active menu tab
    for (int i = 0; i < DARK_MENU_COUNT; i++) {
        bool sel = (m->screen == DARK_SCREEN_HOME) && ((int)m->selected_menu == i);
        lv_obj_set_style_bg_color(s_tabs[i],
            lv_color_hex(sel ? COL_TAB_ACTIVE : COL_TAB_BG), 0);
        lv_obj_set_style_text_color(s_tab_lbls[i],
            lv_color_hex(sel ? COL_INK_DARK : COL_INK_LIGHT), 0);
    }

    // Area color theme
    uint8_t area = (m->current_area < DARK_AREA_COUNT) ? m->current_area : 0U;
    const area_theme_t *th = &k_area_themes[area];
    uint32_t vp_bg = th->sky;
    uint32_t grd_bg = th->ground;
    uint32_t rail_col = COL_RAIL_IDLE;

    if (m->screen == DARK_SCREEN_CARD_SLASH_ANIM) {
        vp_bg = (m->slashed_card == DARK_CARD_RED_CARD) ? 0x5A0A14U : 0x0B2545U;
        grd_bg = vp_bg;
        rail_col = (m->slashed_card == DARK_CARD_RED_CARD) ? 0xFF4D6DU : COL_RAIL_SLASH;
    } else if (m->screen == DARK_SCREEN_EVO_ANIM) {
        vp_bg = ((m->anim_tick & 1U) == 0U) ? 0x3B0A45U : 0x0B2545U;
        grd_bg = vp_bg;
        rail_col = COL_SHELL_GOLD;
    } else if (m->screen == DARK_SCREEN_SYSTEM || m->screen == DARK_SCREEN_RESET_CONFIRM ||
               m->screen == DARK_SCREEN_STATUS || m->screen == DARK_SCREEN_COLLECTION) {
        vp_bg = 0x161D2DU;
        grd_bg = 0x161D2DU;
    }

    lv_obj_set_style_bg_color(s_vp, lv_color_hex(vp_bg), 0);
    lv_obj_set_style_bg_color(s_vp_ground, lv_color_hex(grd_bg), 0);
    lv_obj_set_style_bg_color(s_rail_led, lv_color_hex(rail_col), 0);

    hide_all_vp_extras();

    const dark_form_info_t *fi = dark_form_info(m->active_form);
    const dark_enemy_info_t *ei = dark_enemy_info(m->enemy);
    const uint8_t frame = (uint8_t)((m->anim_tick / 3U) & 1U);
    char buf[256];

    switch (m->screen) {
        case DARK_SCREEN_HOME: {
            lv_label_set_text_fmt(s_vp_title, "%s  LV.%u", fi->name, (unsigned)m->level);
            lv_label_set_text_fmt(s_vp_sub, "%s", m->injured ? "PARTNER HURT!" : dark_area_name(area));

            blit_sprite(s_pet_buf, PET_SCALE, dark_form_sprite(m->active_form, frame),
                        vp_bg, m->pet_dir < 0);
            lv_obj_set_pos(s_pet_img, 68 + m->pet_x, 58);
            lv_obj_remove_flag(s_pet_img, LV_OBJ_FLAG_HIDDEN);
            lv_obj_invalidate(s_pet_img);

            int hp_pct = m->max_hp ? (int)((m->hp * 100U) / m->max_hp) : 0;
            lv_label_set_text_fmt(s_bar_top_lbl, "HP %u/%u  DP %u",
                                  (unsigned)m->hp, (unsigned)m->max_hp, (unsigned)m->dp);
            lv_bar_set_value(s_bar_top, hp_pct, LV_ANIM_OFF);
            lv_obj_set_style_bg_color(s_bar_top, lv_color_hex(0x48BB78U), LV_PART_INDICATOR);
            lv_obj_remove_flag(s_bar_top_lbl, LV_OBJ_FLAG_HIDDEN);
            lv_obj_remove_flag(s_bar_top, LV_OBJ_FLAG_HIDDEN);

            lv_label_set_text_fmt(s_bar_bot_lbl, "BOND %u%%  CARDS %u",
                                  (unsigned)m->bond, (unsigned)dark_total_cards(m));
            lv_bar_set_value(s_bar_bot, m->bond, LV_ANIM_OFF);
            lv_obj_set_style_bg_color(s_bar_bot, lv_color_hex(COL_SHELL_GOLD), LV_PART_INDICATOR);
            lv_obj_remove_flag(s_bar_bot_lbl, LV_OBJ_FLAG_HIDDEN);
            lv_obj_remove_flag(s_bar_bot, LV_OBJ_FLAG_HIDDEN);

            lv_label_set_text(s_footer, "UP/DN:MENU  OK:ENTER");
            break;
        }

        case DARK_SCREEN_MAP: {
            const dark_enemy_info_t *area_boss = dark_enemy_info((dark_enemy_t)area);
            lv_label_set_text(s_vp_title, "DIGIMON SEARCH");
            lv_label_set_text_fmt(s_vp_sub, "AREA %u: %s", (unsigned)(area + 1U), dark_area_name(area));

            snprintf(buf, sizeof(buf),
                     "BOSS: %s\n"
                     "STATUS: %s\n"
                     "RADAR: %u / %u\n"
                     "UNLOCKED: %u / %u\n\n"
                     "PRESS OK TO SCAN!",
                     area_boss->name,
                     (m->defeated_boss_mask & (1U << area)) ? "CLEARED" : "ACTIVE",
                     (unsigned)m->area_progress, (unsigned)DARK_STEPS_PER_AREA,
                     (unsigned)(m->highest_area + 1U), (unsigned)DARK_AREA_COUNT);
            lv_label_set_text(s_info_lbl, buf);
            lv_obj_set_pos(s_info_lbl, 8, 44);
            lv_obj_remove_flag(s_info_lbl, LV_OBJ_FLAG_HIDDEN);

            lv_label_set_text(s_footer, "UP:AREA OK:SCAN DN:BK");
            break;
        }

        case DARK_SCREEN_SEARCH_ANIM: {
            lv_label_set_text(s_vp_title, "RADAR SCANNING...");
            if (m->search_found_boss) {
                lv_label_set_text(s_vp_sub, "WARNING! BOSS SIGNAL!");
            } else if (m->search_found_card) {
                lv_label_set_text_fmt(s_vp_sub, "GOT: %s!",
                                      dark_card_info(m->last_found_card)->name);
                dark_prop_t prop = (m->last_found_card == DARK_CARD_RED_CARD)
                                 ? DARK_PROP_RED_CARD : DARK_PROP_BLUE_CARD;
                blit_sprite(s_sub_buf, SUB_SCALE, dark_prop_sprite(prop), vp_bg, false);
                lv_obj_set_pos(s_sub_img, 76, 68);
                lv_obj_remove_flag(s_sub_img, LV_OBJ_FLAG_HIDDEN);
                lv_obj_invalidate(s_sub_img);
            } else {
                lv_label_set_text(s_vp_sub, "WILD DIGIMON DETECTED!");
            }
            lv_label_set_text(s_footer, "D-ARK RADAR ACTIVE");
            break;
        }

        case DARK_SCREEN_CARD_DECK: {
            uint8_t owned = 0;
            (void)nth_owned_card_ui(m, 0, &owned);
            lv_label_set_text_fmt(s_vp_title, "CARD SLASH (%u)", (unsigned)dark_total_cards(m));
            if (owned == 0U) {
                lv_label_set_text(s_vp_sub, "DECK EMPTY");
                lv_label_set_text(s_info_lbl, "USE MAP RADAR TO\nFIND MODIFIER CARDS!");
                lv_obj_set_pos(s_info_lbl, 8, 56);
                lv_obj_remove_flag(s_info_lbl, LV_OBJ_FLAG_HIDDEN);
            } else {
                dark_card_t sel_c = nth_owned_card_ui(m, m->cursor % owned, NULL);
                const dark_card_info_t *ci = dark_card_info(sel_c);
                lv_label_set_text_fmt(s_vp_sub, "%s  x%u", ci->name, (unsigned)m->card_counts[sel_c]);

                dark_prop_t prop = (sel_c == DARK_CARD_RED_CARD)
                                 ? DARK_PROP_RED_CARD : DARK_PROP_BLUE_CARD;
                blit_sprite(s_sub_buf, SUB_SCALE, dark_prop_sprite(prop), vp_bg, false);
                lv_obj_set_pos(s_sub_img, 76, 54);
                lv_obj_remove_flag(s_sub_img, LV_OBJ_FLAG_HIDDEN);
                lv_obj_invalidate(s_sub_img);

                snprintf(buf, sizeof(buf), "%s\nCARD %u / %u\nOK TO SLASH!",
                         ci->effect_desc, (unsigned)((m->cursor % owned) + 1U), (unsigned)owned);
                lv_label_set_text(s_info_lbl, buf);
                lv_obj_set_pos(s_info_lbl, 8, 114);
                lv_obj_remove_flag(s_info_lbl, LV_OBJ_FLAG_HIDDEN);
            }
            lv_label_set_text(s_footer, "UP:NEXT OK:SLASH DN:BK");
            break;
        }

        case DARK_SCREEN_CARD_SLASH_ANIM: {
            const dark_card_info_t *ci = dark_card_info(m->slashed_card);
            lv_label_set_text(s_vp_title, "CARD SLASH!!");
            lv_label_set_text(s_vp_sub, ci->name);

            dark_prop_t prop = (m->slashed_card == DARK_CARD_RED_CARD)
                             ? DARK_PROP_RED_CARD : DARK_PROP_BLUE_CARD;
            blit_sprite(s_sub_buf, SUB_SCALE, dark_prop_sprite(prop), vp_bg, false);
            lv_obj_set_pos(s_sub_img, 76, 48);
            lv_obj_remove_flag(s_sub_img, LV_OBJ_FLAG_HIDDEN);
            lv_obj_invalidate(s_sub_img);

            // Animated horizontal slash beam sweep
            int sweep_y = 46 + (int)((m->anim_tick * 12U) % 110U);
            lv_obj_set_size(s_slash_beam, 200, 14);
            lv_obj_set_pos(s_slash_beam, 0, sweep_y);
            lv_obj_set_style_bg_color(s_slash_beam,
                lv_color_hex((m->slashed_card == DARK_CARD_RED_CARD) ? 0xFF4D6DU : COL_RAIL_SLASH), 0);
            lv_obj_remove_flag(s_slash_beam, LV_OBJ_FLAG_HIDDEN);

            lv_label_set_text(s_info_lbl, ci->effect_desc);
            lv_obj_set_pos(s_info_lbl, 8, 120);
            lv_obj_remove_flag(s_info_lbl, LV_OBJ_FLAG_HIDDEN);

            lv_label_set_text(s_footer, "SLASH!! ACTIVATING...");
            break;
        }

        case DARK_SCREEN_BATTLE_PRE: {
            uint8_t owned = 0;
            (void)nth_owned_card_ui(m, 0, &owned);
            lv_label_set_text_fmt(s_vp_title, "%s %s",
                                  m->is_boss_battle ? "BOSS:" : "VS", ei->name);
            lv_label_set_text_fmt(s_vp_sub, "ENEMY HP %u", (unsigned)m->enemy_hp);

            blit_sprite(s_sub_buf, SUB_SCALE, dark_enemy_sprite(m->enemy, frame), vp_bg, false);
            lv_obj_set_pos(s_sub_img, 76, 44);
            lv_obj_remove_flag(s_sub_img, LV_OBJ_FLAG_HIDDEN);
            lv_obj_invalidate(s_sub_img);

            if (m->cursor == 0U || owned == 0U) {
                snprintf(buf, sizeof(buf), "> FIGHT DIRECTLY\n  (PRESS UP FOR CARDS)");
            } else {
                dark_card_t c = nth_owned_card_ui(m, (uint8_t)(m->cursor - 1U), NULL);
                const dark_card_info_t *ci = dark_card_info(c);
                snprintf(buf, sizeof(buf), "> SLASH: %s (x%u)\n  %s",
                         ci->name, (unsigned)m->card_counts[c], ci->effect_desc);
            }
            lv_label_set_text(s_info_lbl, buf);
            lv_obj_set_pos(s_info_lbl, 8, 108);
            lv_obj_remove_flag(s_info_lbl, LV_OBJ_FLAG_HIDDEN);
            lv_label_set_text(s_footer, "UP:CARD  OK:GO  DN:RUN");
            break;
        }

        case DARK_SCREEN_BATTLE_CHARGE:
        case DARK_SCREEN_BATTLE_CLASH: {
            lv_label_set_text_fmt(s_vp_title, "VS %s", ei->name);
            if (m->screen == DARK_SCREEN_BATTLE_CHARGE) {
                lv_label_set_text(s_vp_sub, "MASH OK: CHARGE!");
            } else {
                lv_label_set_text(s_vp_sub, fi->attack_name);
            }

            blit_sprite(s_pet_buf, PET_SCALE, dark_form_sprite(m->active_form, frame), vp_bg, false);
            lv_obj_set_pos(s_pet_img, 12, 48);
            lv_obj_remove_flag(s_pet_img, LV_OBJ_FLAG_HIDDEN);
            lv_obj_invalidate(s_pet_img);

            blit_sprite(s_sub_buf, SUB_SCALE, dark_enemy_sprite(m->enemy, frame), vp_bg, true);
            lv_obj_set_pos(s_sub_img, 140, 56);
            lv_obj_remove_flag(s_sub_img, LV_OBJ_FLAG_HIDDEN);
            lv_obj_invalidate(s_sub_img);

            if (m->screen == DARK_SCREEN_BATTLE_CLASH) {
                int beam_x = 76 + (int)((m->anim_tick * 10U) % 56U);
                lv_obj_set_pos(s_slash_beam, beam_x, 76);
                lv_obj_set_size(s_slash_beam, 36, 10);
                lv_obj_set_style_bg_color(s_slash_beam,
                    lv_color_hex((m->active_form >= DARK_FORM_DUKEMON) ? COL_SHELL_GOLD : 0xFF6B2BU), 0);
                lv_obj_remove_flag(s_slash_beam, LV_OBJ_FLAG_HIDDEN);
            } else {
                lv_obj_set_size(s_slash_beam, 200, 14);
            }

            int p_pct = m->max_hp ? (int)((m->hp * 100U) / m->max_hp) : 0;
            int e_pct = m->enemy_max_hp ? (int)((m->enemy_hp * 100U) / m->enemy_max_hp) : 0;
            lv_label_set_text_fmt(s_bar_top_lbl, "YOU %u/%u  PWR %u%%",
                                  (unsigned)m->hp, (unsigned)m->max_hp, (unsigned)m->charge_power);
            lv_bar_set_value(s_bar_top,
                             (m->screen == DARK_SCREEN_BATTLE_CHARGE) ? m->charge_power : p_pct,
                             LV_ANIM_OFF);
            lv_obj_set_style_bg_color(s_bar_top,
                lv_color_hex((m->screen == DARK_SCREEN_BATTLE_CHARGE) ? COL_RAIL_SLASH : 0x48BB78U),
                LV_PART_INDICATOR);
            lv_obj_remove_flag(s_bar_top_lbl, LV_OBJ_FLAG_HIDDEN);
            lv_obj_remove_flag(s_bar_top, LV_OBJ_FLAG_HIDDEN);

            lv_label_set_text_fmt(s_bar_bot_lbl, "ENEMY %u/%u",
                                  (unsigned)m->enemy_hp, (unsigned)m->enemy_max_hp);
            lv_bar_set_value(s_bar_bot, e_pct, LV_ANIM_OFF);
            lv_obj_set_style_bg_color(s_bar_bot, lv_color_hex(0xF56565U), LV_PART_INDICATOR);
            lv_obj_remove_flag(s_bar_bot_lbl, LV_OBJ_FLAG_HIDDEN);
            lv_obj_remove_flag(s_bar_bot, LV_OBJ_FLAG_HIDDEN);

            lv_label_set_text(s_footer,
                (m->screen == DARK_SCREEN_BATTLE_CHARGE) ? "MASH OK / UP!" : "ATTACK CLASH!");
            break;
        }

        case DARK_SCREEN_BATTLE_RESULT: {
            lv_label_set_text(s_vp_title, m->battle_won ? "VICTORY!" : "DEFEATED...");
            lv_label_set_text_fmt(s_vp_sub, "%s", fi->name);
            if (m->battle_won) {
                snprintf(buf, sizeof(buf),
                         "EXP GAINED: +%u\n"
                         "BOND: %u%%\n"
                         "WIN RATE: %u%%\n%s",
                         (unsigned)m->battle_exp_gained,
                         (unsigned)m->bond,
                         (unsigned)dark_win_rate(m),
                         m->is_boss_battle ? "BOSS CLEARED + CARD!" : "");
            } else {
                snprintf(buf, sizeof(buf),
                         "PARTNER IS HURT!\n"
                         "REST AT CAMP TO HEAL.\n"
                         "WIN RATE: %u%%",
                         (unsigned)dark_win_rate(m));
            }
            lv_label_set_text(s_info_lbl, buf);
            lv_obj_set_pos(s_info_lbl, 8, 52);
            lv_obj_remove_flag(s_info_lbl, LV_OBJ_FLAG_HIDDEN);
            lv_label_set_text(s_footer, "OK:CONTINUE");
            break;
        }

        case DARK_SCREEN_TRAIN: {
            lv_label_set_text(s_vp_title, "TAMER TRAINING");
            lv_label_set_text_fmt(s_vp_sub, "ROUND %u/5  HITS %u",
                                  (unsigned)(m->train_round + 1U), (unsigned)m->train_hits);

            blit_sprite(s_pet_buf, PET_SCALE, dark_form_sprite(m->active_form, frame), vp_bg, false);
            lv_obj_set_pos(s_pet_img, 68, 52);
            lv_obj_remove_flag(s_pet_img, LV_OBJ_FLAG_HIDDEN);
            lv_obj_invalidate(s_pet_img);

            int sx = (int)((m->train_sweet_min * 180U) / 100U);
            int sw = (int)(((m->train_sweet_max - m->train_sweet_min) * 180U) / 100U);
            if (sw < 12) sw = 12;
            int mx = (int)((m->train_cursor * 172U) / 100U);
            lv_obj_set_pos(s_train_sweet, sx, 2);
            lv_obj_set_size(s_train_sweet, sw, 18);
            lv_obj_set_pos(s_train_mark, mx, 0);
            lv_obj_remove_flag(s_train_track, LV_OBJ_FLAG_HIDDEN);

            lv_label_set_text(s_footer, "OK:HIT GREEN  DN:BACK");
            break;
        }

        case DARK_SCREEN_TRAIN_RESULT: {
            lv_label_set_text(s_vp_title, m->train_success ? "TRAINING PASS!" : "KEEP TRYING!");
            lv_label_set_text_fmt(s_vp_sub, "HITS: %u / 5", (unsigned)m->train_hits);
            snprintf(buf, sizeof(buf),
                     m->train_success
                         ? "EXP +20\nBOND +5\nDP +3"
                         : "NEED 3+ HITS TO PASS.\nTRY AGAIN!");
            lv_label_set_text(s_info_lbl, buf);
            lv_obj_set_pos(s_info_lbl, 8, 60);
            lv_obj_remove_flag(s_info_lbl, LV_OBJ_FLAG_HIDDEN);
            lv_label_set_text(s_footer, "OK:CONTINUE");
            break;
        }

        case DARK_SCREEN_CAMP: {
            lv_label_set_text(s_vp_title, "TAKATO'S CAMP");
            lv_label_set_text_fmt(s_vp_sub, "HP %u/%u  BOND %u%%",
                                  (unsigned)m->hp, (unsigned)m->max_hp, (unsigned)m->bond);
            snprintf(buf, sizeof(buf),
                     "%c GUILMON BREAD\n"
                     "%c HEAL & REST\n"
                     "%c PARTNER STATUS\n"
                     "%c SYSTEM & SOUND",
                     (m->cursor == 0U) ? '>' : ' ',
                     (m->cursor == 1U) ? '>' : ' ',
                     (m->cursor == 2U) ? '>' : ' ',
                     (m->cursor == 3U) ? '>' : ' ');
            lv_label_set_text(s_info_lbl, buf);
            lv_obj_set_pos(s_info_lbl, 8, 52);
            lv_obj_remove_flag(s_info_lbl, LV_OBJ_FLAG_HIDDEN);
            lv_label_set_text(s_footer, "UP:SEL  OK:GO  DN:BACK");
            break;
        }

        case DARK_SCREEN_CAMP_ANIM: {
            lv_label_set_text(s_vp_title,
                (m->camp_action == 0U) ? "GUILMON BREAD!" : "FULL RECOVERY!");
            lv_label_set_text(s_vp_sub,
                (m->camp_action == 0U) ? "YUMMY! BOND UP!" : "HP & DP RESTORED!");

            blit_sprite(s_pet_buf, PET_SCALE, dark_form_sprite(m->active_form, frame), vp_bg, false);
            lv_obj_set_pos(s_pet_img, 36, 62);
            lv_obj_remove_flag(s_pet_img, LV_OBJ_FLAG_HIDDEN);
            lv_obj_invalidate(s_pet_img);

            if (m->camp_action == 0U) {
                blit_sprite(s_sub_buf, SUB_SCALE, dark_prop_sprite(DARK_PROP_BREAD), vp_bg, false);
                lv_obj_set_pos(s_sub_img, 120, 74);
                lv_obj_remove_flag(s_sub_img, LV_OBJ_FLAG_HIDDEN);
                lv_obj_invalidate(s_sub_img);
            }
            lv_label_set_text(s_footer, "OK:SKIP");
            break;
        }

        case DARK_SCREEN_STATUS: {
            lv_label_set_text(s_vp_title, "PARTNER STATUS");
            lv_label_set_text_fmt(s_vp_sub, "%s (%s)", fi->name, fi->stage);
            snprintf(buf, sizeof(buf),
                     "LV: %u   EXP: %u\n"
                     "HP: %u / %u\n"
                     "ATK: %u   DP: %u/%u\n"
                     "BOND: %u%%\n"
                     "WINS: %u/%u (%u%%)\n"
                     "CARDS: %u",
                     (unsigned)m->level, (unsigned)m->exp,
                     (unsigned)m->hp, (unsigned)m->max_hp,
                     (unsigned)fi->base_atk, (unsigned)m->dp, (unsigned)DARK_MAX_DP,
                     (unsigned)m->bond,
                     (unsigned)m->battles_won, (unsigned)m->battles_total,
                     (unsigned)dark_win_rate(m),
                     (unsigned)dark_total_cards(m));
            lv_label_set_text(s_info_lbl, buf);
            lv_obj_set_pos(s_info_lbl, 8, 44);
            lv_obj_remove_flag(s_info_lbl, LV_OBJ_FLAG_HIDDEN);
            lv_label_set_text(s_footer, "OK/DN:BACK");
            break;
        }

        case DARK_SCREEN_COLLECTION: {
            dark_form_t f = (dark_form_t)(m->cursor % DARK_FORM_COUNT);
            bool unlocked = (m->unlocked_forms_mask & (1U << f)) != 0U;
            const dark_form_info_t *cf = dark_form_info(f);
            lv_label_set_text_fmt(s_vp_title, "DIGI-DEX %u/%u",
                                  (unsigned)(f + 1U), (unsigned)DARK_FORM_COUNT);
            lv_label_set_text(s_vp_sub, unlocked ? cf->name : "??? (LOCKED)");

            if (unlocked) {
                blit_sprite(s_pet_buf, PET_SCALE, dark_form_sprite(f, frame), vp_bg, false);
                lv_obj_set_pos(s_pet_img, 68, 46);
                lv_obj_remove_flag(s_pet_img, LV_OBJ_FLAG_HIDDEN);
                lv_obj_invalidate(s_pet_img);
                snprintf(buf, sizeof(buf), "%s  ATK:%u\nSKILL: %s",
                         cf->stage, (unsigned)cf->base_atk, cf->attack_name);
            } else {
                snprintf(buf, sizeof(buf), "STAGE: %s\nUNLOCK VIA LEVEL\nOR CARD SLASH!", cf->stage);
            }
            lv_label_set_text(s_info_lbl, buf);
            lv_obj_set_pos(s_info_lbl, 8, 120);
            lv_obj_remove_flag(s_info_lbl, LV_OBJ_FLAG_HIDDEN);
            lv_label_set_text(s_footer, "UP/OK:NEXT  DN:BACK");
            break;
        }

        case DARK_SCREEN_SYSTEM: {
            lv_label_set_text(s_vp_title, "D-ARK SYSTEM");
            lv_label_set_text(s_vp_sub, "TAKATO MATSUDA VER.");
            snprintf(buf, sizeof(buf),
                     "%c SOUND: %s\n"
                     "%c RESET SAVE DATA\n\n"
                     "25TH COLOR EVOLUTION\n"
                     "AUTO-SAVE TO NVS",
                     (m->cursor == 0U) ? '>' : ' ',
                     m->sound_enabled ? "ON" : "OFF",
                     (m->cursor == 1U) ? '>' : ' ');
            lv_label_set_text(s_info_lbl, buf);
            lv_obj_set_pos(s_info_lbl, 8, 52);
            lv_obj_remove_flag(s_info_lbl, LV_OBJ_FLAG_HIDDEN);
            lv_label_set_text(s_footer, "UP:SEL  OK:SET  DN:BACK");
            break;
        }

        case DARK_SCREEN_RESET_CONFIRM: {
            lv_label_set_text(s_vp_title, "RESET PARTNER?");
            lv_label_set_text(s_vp_sub, "ALL DATA WILL CLEAR!");
            snprintf(buf, sizeof(buf),
                     "%c NO (KEEP DATA)\n"
                     "%c YES (NEW GUILMON)",
                     (m->cursor == 0U) ? '>' : ' ',
                     (m->cursor == 1U) ? '>' : ' ');
            lv_label_set_text(s_info_lbl, buf);
            lv_obj_set_pos(s_info_lbl, 8, 60);
            lv_obj_remove_flag(s_info_lbl, LV_OBJ_FLAG_HIDDEN);
            lv_label_set_text(s_footer, "UP:SEL  OK:CONFIRM");
            break;
        }

        case DARK_SCREEN_EVO_ANIM: {
            const dark_form_info_t *ef = dark_form_info(m->evo_to);
            lv_label_set_text(s_vp_title, "MATRIX EVOLUTION!!");
            lv_label_set_text(s_vp_sub, ef->name);

            dark_form_t show_f = ((m->anim_tick & 2U) == 0U) ? m->evo_from : m->evo_to;
            blit_sprite(s_pet_buf, PET_SCALE, dark_form_sprite(show_f, frame), vp_bg, false);
            lv_obj_set_pos(s_pet_img, 68, 54);
            lv_obj_remove_flag(s_pet_img, LV_OBJ_FLAG_HIDDEN);
            lv_obj_invalidate(s_pet_img);

            lv_label_set_text(s_footer, "DIGIVOLVING...");
            break;
        }

        default:
            break;
    }
}
