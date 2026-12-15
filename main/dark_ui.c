// main/dark_ui.c
// Deep-crimson circular full-color LCD UI for D-ARK -25th COLOR EVOLUTION- (Takato Ver.)
// 240x320 portrait RGB565, R=30 safe corners, pure crimson bezel (no silver outer body),
// 212x212 circular clipped LCD, 32x32->96x96 high-detail sprites, 5-HP Attack Clash!
#include "dark_ui.h"
#include "dark_sprites.h"
#include "lvgl.h"

#include <stdio.h>
#include <string.h>

// Takato Matsuda Deep-Crimson Circular Bezel Palette
#define COL_BG_CRIMSON      0x6E070EU
#define COL_RING_OUTER      0xB8141EU
#define COL_RING_GOLD       0xF2C94CU
#define COL_RING_ALERT      0xFF3B30U
#define COL_INK_LIGHT       0xF8FAFCU
#define COL_INK_GOLD        0xFFD43BU
#define COL_CYAN_SLASH      0x00E5FFU
#define COL_RED_SLASH       0xFF2E63U

#define LCD_DIAM            212
#define LCD_RADIUS          (LCD_DIAM / 2)
#define LCD_X               14
#define LCD_Y               52

#define PET_SCALE           3
#define PET_BMP_SIZE        (DARK_SPRITE_SIZE * PET_SCALE) /* 96x96 = 18.4 KB */
#define SUB_SCALE           2
#define SUB_BMP_SIZE        (DARK_SPRITE_SIZE * SUB_SCALE) /* 64x64 = 8.2 KB */

typedef struct {
    uint32_t sky;
    uint32_t ground;
} area_theme_t;

static const area_theme_t k_area_themes[DARK_AREA_COUNT] = {
    [0] = { 0x3B82C4U, 0x2F855AU }, // Shinjuku Park (Sky Blue + Lush Grass)
    [1] = { 0x10203AU, 0x1E3A5FU }, // Hypnos Tower (Cyber Navy)
    [2] = { 0xC05621U, 0x9C4221U }, // Digital Desert (Sunset Amber)
    [3] = { 0x2B1B54U, 0x4C2A85U }, // Sovereign Zone (Royal Indigo)
    [4] = { 0x3B0712U, 0x6B0F1AU }, // D-Reaper Void (Chaos Crimson)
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

static lv_obj_t *s_scr;
static lv_obj_t *s_hdr_left;
static lv_obj_t *s_hdr_bat;
static lv_obj_t *s_ring;
static lv_obj_t *s_lcd;
static lv_obj_t *s_lcd_ground;
static lv_obj_t *s_top_lbl;
static lv_obj_t *s_sub_lbl;
static lv_obj_t *s_bot_lbl;
static lv_obj_t *s_pet_img;
static lv_obj_t *s_sub_img;
static lv_obj_t *s_info_lbl;
static lv_obj_t *s_slash_beam;
static lv_obj_t *s_p_hp[DARK_BATTLE_MAX_HP];
static lv_obj_t *s_e_hp[DARK_BATTLE_MAX_HP];
static lv_obj_t *s_beam_p;
static lv_obj_t *s_beam_e;
static lv_obj_t *s_footer;

static inline uint16_t rgb24_to_565(uint32_t rgb) {
    uint8_t r = (uint8_t)((rgb >> 16) & 0xFFU);
    uint8_t g = (uint8_t)((rgb >> 8) & 0xFFU);
    uint8_t b = (uint8_t)(rgb & 0xFFU);
    return lv_color_to_u16(lv_color_make(r, g, b));
}

static void blit_sprite(uint16_t *dst, int scale, const dark_csprite32_t *sp,
                        uint32_t sky_rgb, uint32_t ground_rgb, int ground_rel_y,
                        bool flip_x, bool zoom_closeup) {
    const int dim = DARK_SPRITE_SIZE * scale;
    const uint16_t sky565 = rgb24_to_565(sky_rgb);
    const uint16_t grd565 = rgb24_to_565(ground_rgb);

    if (!sp) {
        for (int i = 0; i < dim * dim; i++) dst[i] = sky565;
        return;
    }

    if (zoom_closeup) {
        // Zoom into upper-center 24x24 of the 32x32 sprite -> 96x96 close-up portrait!
        for (int py = 0; py < dim; py++) {
            int sy = 2 + (py * 22) / dim;
            if (sy >= DARK_SPRITE_SIZE) sy = DARK_SPRITE_SIZE - 1;
            const char *row = sp->rows[sy];
            uint16_t bg565 = (py >= ground_rel_y) ? grd565 : sky565;
            uint16_t *line = dst + py * dim;
            for (int px = 0; px < dim; px++) {
                int sx = 4 + (px * 24) / dim;
                if (sx >= DARK_SPRITE_SIZE) sx = DARK_SPRITE_SIZE - 1;
                if (flip_x) sx = DARK_SPRITE_SIZE - 1 - sx;
                uint32_t rgb = dark_sprite_color_rgb(row[sx]);
                line[px] = (rgb == 0xFFFFFFFFU) ? bg565 : rgb24_to_565(rgb);
            }
        }
        return;
    }

    for (int sy = 0; sy < DARK_SPRITE_SIZE; sy++) {
        const char *row = sp->rows[sy];
        for (int sx = 0; sx < DARK_SPRITE_SIZE; sx++) {
            int src_x = flip_x ? (DARK_SPRITE_SIZE - 1 - sx) : sx;
            uint32_t rgb = dark_sprite_color_rgb(row[src_x]);
            bool is_trans = (rgb == 0xFFFFFFFFU);
            uint16_t c565 = is_trans ? 0 : rgb24_to_565(rgb);
            int base_y = sy * scale;
            int base_x = sx * scale;
            for (int dy = 0; dy < scale; dy++) {
                int py = base_y + dy;
                uint16_t px_col = is_trans ? ((py >= ground_rel_y) ? grd565 : sky565) : c565;
                uint16_t *line = dst + py * dim + base_x;
                for (int dx = 0; dx < scale; dx++) {
                    line[dx] = px_col;
                }
            }
        }
    }
}

static void style_box(lv_obj_t *obj, uint32_t bg_hex, int radius) {
    lv_obj_set_style_bg_color(obj, lv_color_hex(bg_hex), 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(obj, 0, 0);
    lv_obj_set_style_radius(obj, radius, 0);
    lv_obj_set_style_pad_all(obj, 0, 0);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
}

static dark_form_t nth_unlocked_form_ui(const dark_model_t *m, uint8_t idx, uint8_t *out_cnt) {
    uint8_t c = 0;
    dark_form_t res = DARK_FORM_GUILMON;
    for (int i = 0; i < DARK_FORM_COUNT; i++) {
        if (m->unlocked_forms_mask & (1U << i)) {
            if (c == idx) res = (dark_form_t)i;
            c++;
        }
    }
    if (out_cnt) *out_cnt = c;
    return res;
}

static dark_card_t nth_unlocked_card_ui(const dark_model_t *m, uint8_t idx, uint8_t *out_cnt) {
    uint8_t c = 0;
    dark_card_t res = DARK_CARD_NONE;
    for (int i = 1; i < DARK_CARD_COUNT; i++) {
        if (m->unlocked_cards_mask & (1U << i)) {
            if (c == idx) res = (dark_card_t)i;
            c++;
        }
    }
    if (out_cnt) *out_cnt = c;
    return res;
}

void dark_ui_init(const dark_model_t *m, int battery_soc) {
    s_scr = lv_obj_create(NULL);
    style_box(s_scr, COL_BG_CRIMSON, 0);

    // Top bar (inside R=30 safe margins: x=24..216, y=10)
    s_hdr_left = lv_label_create(s_scr);
    lv_obj_set_pos(s_hdr_left, 24, 12);
    lv_obj_set_style_text_font(s_hdr_left, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(s_hdr_left, lv_color_hex(COL_INK_GOLD), 0);
    lv_label_set_text(s_hdr_left, "D-ARK 25TH");

    s_hdr_bat = lv_label_create(s_scr);
    lv_obj_set_pos(s_hdr_bat, 148, 12);
    lv_obj_set_width(s_hdr_bat, 68);
    lv_obj_set_style_text_font(s_hdr_bat, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(s_hdr_bat, lv_color_hex(COL_INK_LIGHT), 0);
    lv_obj_set_style_text_align(s_hdr_bat, LV_TEXT_ALIGN_RIGHT, 0);
    lv_label_set_text(s_hdr_bat, "");

    // Deep-Crimson Circular D-Ark Bezel Ring (NO silver outer body!)
    s_ring = lv_obj_create(s_scr);
    lv_obj_set_pos(s_ring, LCD_X - 8, LCD_Y - 8);
    lv_obj_set_size(s_ring, LCD_DIAM + 16, LCD_DIAM + 16);
    style_box(s_ring, COL_RING_OUTER, (LCD_DIAM + 16) / 2);
    lv_obj_set_style_border_color(s_ring, lv_color_hex(COL_RING_GOLD), 0);
    lv_obj_set_style_border_width(s_ring, 2, 0);

    // Circular Clipped Full-Color LCD (212x212)
    s_lcd = lv_obj_create(s_scr);
    lv_obj_set_pos(s_lcd, LCD_X, LCD_Y);
    lv_obj_set_size(s_lcd, LCD_DIAM, LCD_DIAM);
    style_box(s_lcd, 0x3B82C4U, LCD_RADIUS);
    lv_obj_set_style_clip_corner(s_lcd, true, 0);
    lv_obj_set_style_border_color(s_lcd, lv_color_hex(0x280408U), 0);
    lv_obj_set_style_border_width(s_lcd, 3, 0);

    // Ground strip inside circular LCD
    s_lcd_ground = lv_obj_create(s_lcd);
    lv_obj_set_pos(s_lcd_ground, 0, 142);
    lv_obj_set_size(s_lcd_ground, LCD_DIAM, 70);
    style_box(s_lcd_ground, 0x2F855AU, 0);

    // Top, subtitle, and bottom labels inside circle
    s_top_lbl = lv_label_create(s_lcd);
    lv_obj_set_pos(s_top_lbl, 26, 16);
    lv_obj_set_width(s_top_lbl, 154);
    lv_obj_set_style_text_font(s_top_lbl, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(s_top_lbl, lv_color_hex(COL_INK_GOLD), 0);
    lv_obj_set_style_text_align(s_top_lbl, LV_TEXT_ALIGN_CENTER, 0);

    s_sub_lbl = lv_label_create(s_lcd);
    lv_obj_set_pos(s_sub_lbl, 18, 34);
    lv_obj_set_width(s_sub_lbl, 170);
    lv_obj_set_style_text_font(s_sub_lbl, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(s_sub_lbl, lv_color_hex(COL_INK_LIGHT), 0);
    lv_obj_set_style_text_align(s_sub_lbl, LV_TEXT_ALIGN_CENTER, 0);

    s_bot_lbl = lv_label_create(s_lcd);
    lv_obj_set_pos(s_bot_lbl, 26, 176);
    lv_obj_set_width(s_bot_lbl, 154);
    lv_obj_set_style_text_font(s_bot_lbl, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(s_bot_lbl, lv_color_hex(COL_INK_LIGHT), 0);
    lv_obj_set_style_text_align(s_bot_lbl, LV_TEXT_ALIGN_CENTER, 0);

    // Primary 96x96 Partner Sprite
    s_pet_img = lv_image_create(s_lcd);
    lv_image_set_src(s_pet_img, &s_pet_dsc);
    lv_obj_set_pos(s_pet_img, 55, 62);

    // Secondary 64x64 Enemy / Prop Sprite
    s_sub_img = lv_image_create(s_lcd);
    lv_image_set_src(s_sub_img, &s_sub_dsc);
    lv_obj_set_pos(s_sub_img, 128, 76);

    // Multi-line info / menu label centered inside circle
    s_info_lbl = lv_label_create(s_lcd);
    lv_obj_set_pos(s_info_lbl, 22, 54);
    lv_obj_set_width(s_info_lbl, 162);
    lv_obj_set_style_text_font(s_info_lbl, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(s_info_lbl, lv_color_hex(COL_INK_LIGHT), 0);
    lv_label_set_long_mode(s_info_lbl, LV_LABEL_LONG_WRAP);

    // Neon Card Slash sweep bar
    s_slash_beam = lv_obj_create(s_lcd);
    lv_obj_set_pos(s_slash_beam, 0, 96);
    lv_obj_set_size(s_slash_beam, LCD_DIAM, 14);
    style_box(s_slash_beam, COL_CYAN_SLASH, 4);

    // 5-HP Battle Pips (Partner left, Enemy right)
    for (int i = 0; i < DARK_BATTLE_MAX_HP; i++) {
        s_p_hp[i] = lv_obj_create(s_lcd);
        lv_obj_set_pos(s_p_hp[i], 28 + i * 13, 56);
        lv_obj_set_size(s_p_hp[i], 10, 8);
        style_box(s_p_hp[i], 0x2ECC71U, 2);

        s_e_hp[i] = lv_obj_create(s_lcd);
        lv_obj_set_pos(s_e_hp[i], 116 + i * 13, 56);
        lv_obj_set_size(s_e_hp[i], 10, 8);
        style_box(s_e_hp[i], 0xEF4444U, 2);
    }

    // Dual Attack Clash Beams
    s_beam_p = lv_obj_create(s_lcd);
    lv_obj_set_pos(s_beam_p, 74, 102);
    lv_obj_set_size(s_beam_p, 30, 12);
    style_box(s_beam_p, 0xFF7A1AU, 4);

    s_beam_e = lv_obj_create(s_lcd);
    lv_obj_set_pos(s_beam_e, 104, 102);
    lv_obj_set_size(s_beam_e, 30, 12);
    style_box(s_beam_e, 0x8B5CF6U, 4);

    // Bottom button hint (inside R=30 bottom safe margin)
    s_footer = lv_label_create(s_scr);
    lv_obj_set_pos(s_footer, 20, 290);
    lv_obj_set_width(s_footer, 200);
    lv_obj_set_style_text_font(s_footer, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(s_footer, lv_color_hex(COL_INK_LIGHT), 0);
    lv_obj_set_style_text_align(s_footer, LV_TEXT_ALIGN_CENTER, 0);

    dark_ui_render(m, battery_soc);
    lv_screen_load(s_scr);
}

static void hide_all_lcd_items(void) {
    lv_obj_add_flag(s_pet_img, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(s_sub_img, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(s_info_lbl, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(s_slash_beam, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(s_beam_p, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(s_beam_e, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(s_bot_lbl, LV_OBJ_FLAG_HIDDEN);
    for (int i = 0; i < DARK_BATTLE_MAX_HP; i++) {
        lv_obj_add_flag(s_p_hp[i], LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(s_e_hp[i], LV_OBJ_FLAG_HIDDEN);
    }
}

static const char *arrow_name(uint8_t code) {
    if (code == 0U) return "UP";
    if (code == 1U) return "DN";
    return "OK";
}

void dark_ui_render(const dark_model_t *m, int battery_soc) {
    if (!m || !s_scr) return;

    // Top battery + mute badge
    if (battery_soc >= 0 && battery_soc <= 100) {
        lv_label_set_text_fmt(s_hdr_bat, "%s%d%%", (m->volume_level == 0U) ? "M " : "", battery_soc);
    } else {
        lv_label_set_text(s_hdr_bat, (m->volume_level == 0U) ? "MUTE" : "");
    }

    uint8_t area = (m->current_area < DARK_AREA_COUNT) ? m->current_area : 0U;
    uint32_t sky_col = k_area_themes[area].sky;
    uint32_t grd_col = k_area_themes[area].ground;
    uint32_t ring_col = COL_RING_OUTER;

    if (m->screen == DARK_SCREEN_ENCOUNTER) {
        ring_col = ((m->anim_tick & 2U) == 0U) ? COL_RING_ALERT : COL_RING_GOLD;
        sky_col = 0x3B0712U;
        grd_col = 0x5A0A14U;
    } else if (m->screen == DARK_SCREEN_CARD_SLASH) {
        sky_col = (m->slashed_card == DARK_CARD_RED_CARD) ? 0x5A0A14U : 0x0B2545U;
        grd_col = sky_col;
        ring_col = (m->slashed_card == DARK_CARD_RED_CARD) ? COL_RED_SLASH : COL_CYAN_SLASH;
    } else if (m->screen == DARK_SCREEN_EVO_UNLOCK) {
        sky_col = ((m->anim_tick & 2U) == 0U) ? 0x3B0A45U : 0x0B2545U;
        grd_col = sky_col;
        ring_col = COL_RING_GOLD;
    } else if (m->screen == DARK_SCREEN_MENU || m->screen == DARK_SCREEN_SETTING ||
               m->screen == DARK_SCREEN_RESET_CONFIRM || m->screen == DARK_SCREEN_MAP ||
               m->screen == DARK_SCREEN_SEARCH) {
        sky_col = 0x161D2DU;
        grd_col = 0x161D2DU;
    }

    lv_obj_set_style_bg_color(s_ring, lv_color_hex(ring_col), 0);
    lv_obj_set_style_bg_color(s_lcd, lv_color_hex(sky_col), 0);
    lv_obj_set_style_bg_color(s_lcd_ground, lv_color_hex(grd_col), 0);

    hide_all_lcd_items();

    const uint8_t frame = (uint8_t)((m->anim_tick / 3U) & 1U);
    const dark_form_info_t *pfi = dark_form_info(m->partner_form);
    const dark_form_info_t *bfi = dark_form_info(m->battle_form);
    const dark_enemy_info_t *ei = dark_enemy_info(m->enemy);
    char buf[256];

    switch (m->screen) {
        case DARK_SCREEN_HOME: {
            if (m->injured) {
                lv_label_set_text(s_top_lbl, "INJURED!");
                lv_label_set_text(s_sub_lbl, "USE RECOVER");
            } else if (!m->auto_walk_enabled) {
                lv_label_set_text_fmt(s_top_lbl, "STEP %u", (unsigned)m->steps_remaining);
                lv_label_set_text(s_sub_lbl, "AUTO PAUSED");
            } else {
                lv_label_set_text_fmt(s_top_lbl, "STEP %u", (unsigned)m->steps_remaining);
                lv_label_set_text(s_sub_lbl, pfi->name);
            }

            int pet_y = 66;
            blit_sprite(s_pet_buf, PET_SCALE, dark_form_sprite(m->partner_form, frame),
                        sky_col, grd_col, 142 - pet_y, m->pet_dir < 0, false);
            lv_obj_set_pos(s_pet_img, 55 + m->pet_x, pet_y);
            lv_obj_remove_flag(s_pet_img, LV_OBJ_FLAG_HIDDEN);
            lv_obj_invalidate(s_pet_img);

            lv_label_set_text(s_bot_lbl, dark_area_name(area));
            lv_obj_remove_flag(s_bot_lbl, LV_OBJ_FLAG_HIDDEN);
            lv_label_set_text(s_footer, "UP:STEP+ OK:CAMP DN:MENU");
            break;
        }

        case DARK_SCREEN_ENCOUNTER: {
            lv_label_set_text(s_top_lbl, m->is_boss_battle ? "BOSS ALERT!!" : "WARNING!!");
            lv_label_set_text(s_sub_lbl, ei->name);

            int ey = 74;
            blit_sprite(s_sub_buf, SUB_SCALE, dark_enemy_sprite(m->enemy, frame),
                        sky_col, grd_col, 142 - ey, false, false);
            lv_obj_set_pos(s_sub_img, 71, ey);
            lv_obj_remove_flag(s_sub_img, LV_OBJ_FLAG_HIDDEN);
            lv_obj_invalidate(s_sub_img);

            lv_label_set_text(s_bot_lbl, "PRESS OK TO FIGHT");
            lv_obj_remove_flag(s_bot_lbl, LV_OBJ_FLAG_HIDDEN);
            lv_label_set_text(s_footer, "OK:BATTLE  DN:LATER");
            break;
        }

        case DARK_SCREEN_MENU: {
            lv_label_set_text(s_top_lbl, "D-ARK MENU");
            lv_label_set_text_fmt(s_sub_lbl, "CARDS:%u  PTS:%u",
                                  (unsigned)dark_hand_count(m), (unsigned)m->train_points);
            // Show 5-item window centered around menu_cursor
            int start = (int)m->menu_cursor - 2;
            if (start < 0) start = 0;
            if (start > DARK_MENU_COUNT - 5) start = DARK_MENU_COUNT - 5;
            buf[0] = '\0';
            for (int i = start; i < start + 5; i++) {
                char line[32];
                snprintf(line, sizeof(line), "%c %s\n",
                         (i == (int)m->menu_cursor) ? '>' : ' ',
                         dark_menu_label((dark_menu_t)i));
                strncat(buf, line, sizeof(buf) - strlen(buf) - 1);
            }
            lv_label_set_text(s_info_lbl, buf);
            lv_obj_set_pos(s_info_lbl, 38, 60);
            lv_obj_remove_flag(s_info_lbl, LV_OBJ_FLAG_HIDDEN);
            lv_label_set_text(s_footer, "UP/DN:SEL OK:GO HOLD:HM");
            break;
        }

        case DARK_SCREEN_MAP: {
            const dark_enemy_info_t *ab = dark_enemy_info((dark_enemy_t)area);
            uint8_t bit = (uint8_t)(area * DARK_ROUNDS_PER_AREA + 1U);
            lv_label_set_text_fmt(s_top_lbl, "AREA %u / %u",
                                  (unsigned)(area + 1U), (unsigned)DARK_AREA_COUNT);
            lv_label_set_text(s_sub_lbl, dark_area_name(area));
            snprintf(buf, sizeof(buf),
                     "BOSS: %s\n"
                     "STATE: %s\n"
                     "STEPS: %u\n"
                     "FLAG: %s",
                     ab->name,
                     (m->cleared_rounds_mask & (1U << bit)) ? "CLEARED" : "NEW",
                     (unsigned)m->steps_remaining,
                     m->has_tamers_flag ? "READY!" : "NONE");
            lv_label_set_text(s_info_lbl, buf);
            lv_obj_set_pos(s_info_lbl, 24, 62);
            lv_obj_remove_flag(s_info_lbl, LV_OBJ_FLAG_HIDDEN);
            lv_label_set_text(s_footer, "UP:AREA OK:GO DN:BACK");
            break;
        }

        case DARK_SCREEN_CARD_LIST: {
            uint8_t cnt = 0;
            dark_card_t c = nth_unlocked_card_ui(m, m->sub_cursor, &cnt);
            const dark_card_info_t *ci = dark_card_info(c);
            lv_label_set_text_fmt(s_top_lbl, "CARD %u/%u",
                                  cnt ? (unsigned)((m->sub_cursor % cnt) + 1U) : 0U, (unsigned)cnt);
            lv_label_set_text(s_sub_lbl, ci->name);

            dark_prop_t prop = (c == DARK_CARD_RED_CARD) ? DARK_PROP_RED_CARD : DARK_PROP_BLUE_CARD;
            blit_sprite(s_sub_buf, SUB_SCALE, dark_prop_sprite(prop),
                        sky_col, grd_col, 142 - 64, false, false);
            lv_obj_set_pos(s_sub_img, 71, 64);
            lv_obj_remove_flag(s_sub_img, LV_OBJ_FLAG_HIDDEN);
            lv_obj_invalidate(s_sub_img);

            lv_label_set_text(s_bot_lbl, ci->effect_desc);
            lv_obj_remove_flag(s_bot_lbl, LV_OBJ_FLAG_HIDDEN);
            lv_label_set_text(s_footer, "UP:NEXT OK:SLASH DN:BK");
            break;
        }

        case DARK_SCREEN_CARD_SLASH: {
            const dark_card_info_t *ci = dark_card_info(m->slashed_card);
            lv_label_set_text(s_top_lbl, "CARD SLASH!!");
            lv_label_set_text(s_sub_lbl, ci->name);

            dark_prop_t prop = (m->slashed_card == DARK_CARD_RED_CARD)
                             ? DARK_PROP_RED_CARD : DARK_PROP_BLUE_CARD;
            blit_sprite(s_sub_buf, SUB_SCALE, dark_prop_sprite(prop),
                        sky_col, sky_col, 212, false, false);
            lv_obj_set_pos(s_sub_img, 71, 64);
            lv_obj_remove_flag(s_sub_img, LV_OBJ_FLAG_HIDDEN);
            lv_obj_invalidate(s_sub_img);

            int sy = 44 + (int)((m->anim_tick * 16U) % 120U);
            lv_obj_set_pos(s_slash_beam, 0, sy);
            lv_obj_set_style_bg_color(s_slash_beam,
                lv_color_hex((m->slashed_card == DARK_CARD_RED_CARD) ? COL_RED_SLASH : COL_CYAN_SLASH), 0);
            lv_obj_remove_flag(s_slash_beam, LV_OBJ_FLAG_HIDDEN);

            lv_label_set_text(s_bot_lbl, ci->effect_desc);
            lv_obj_remove_flag(s_bot_lbl, LV_OBJ_FLAG_HIDDEN);
            lv_label_set_text(s_footer, "SLASH!! ACTIVATING");
            break;
        }

        case DARK_SCREEN_DIGIMON: {
            uint8_t cnt = 0;
            dark_form_t f = nth_unlocked_form_ui(m, m->sub_cursor, &cnt);
            const dark_form_info_t *fi = dark_form_info(f);
            lv_label_set_text_fmt(s_top_lbl, "%s", fi->name);
            lv_label_set_text_fmt(s_sub_lbl, "BOND %u/%u  WIN %u%%",
                                  (unsigned)m->bond_memory, (unsigned)DARK_BOND_PER_STAGE,
                                  (unsigned)dark_win_rate(m));

            int py = 58;
            blit_sprite(s_pet_buf, PET_SCALE, dark_form_sprite(f, frame),
                        sky_col, grd_col, 142 - py, false, false);
            lv_obj_set_pos(s_pet_img, 55, py);
            lv_obj_remove_flag(s_pet_img, LV_OBJ_FLAG_HIDDEN);
            lv_obj_invalidate(s_pet_img);

            lv_label_set_text(s_bot_lbl, (f == m->partner_form) ? "* ACTIVE PARTNER *" : "OK: SET PARTNER");
            lv_obj_remove_flag(s_bot_lbl, LV_OBJ_FLAG_HIDDEN);
            lv_label_set_text(s_footer, "UP:NEXT OK:SET DN:BACK");
            break;
        }

        case DARK_SCREEN_TRAINING: {
            lv_label_set_text(s_top_lbl, "TRAINING!");
            lv_label_set_text_fmt(s_sub_lbl, "POWER %u%%", (unsigned)m->train_score);

            int py = 58;
            blit_sprite(s_pet_buf, PET_SCALE, dark_form_sprite(m->partner_form, frame),
                        sky_col, grd_col, 142 - py, false, false);
            lv_obj_set_pos(s_pet_img, 55, py);
            lv_obj_remove_flag(s_pet_img, LV_OBJ_FLAG_HIDDEN);
            lv_obj_invalidate(s_pet_img);

            lv_label_set_text(s_bot_lbl, "MASH OK FAST!");
            lv_obj_remove_flag(s_bot_lbl, LV_OBJ_FLAG_HIDDEN);
            lv_label_set_text(s_footer, "MASH OK TO CHARGE!");
            break;
        }

        case DARK_SCREEN_TRAIN_RESULT: {
            lv_label_set_text(s_top_lbl, m->train_passed ? "GREAT!!" : "TRY AGAIN");
            lv_label_set_text_fmt(s_sub_lbl, "PTS: %u / %u",
                                  (unsigned)m->train_points, (unsigned)DARK_MAX_TRAIN_PTS);
            lv_label_set_text(s_info_lbl,
                m->train_passed ? "GAINED +10 PTS!\nUSE SEARCH MENU\nTO FIND CARDS!"
                                : "NEED 60%+ POWER\nTO EARN POINTS.");
            lv_obj_set_pos(s_info_lbl, 28, 74);
            lv_obj_remove_flag(s_info_lbl, LV_OBJ_FLAG_HIDDEN);
            lv_label_set_text(s_footer, "OK:CONTINUE");
            break;
        }

        case DARK_SCREEN_SEARCH: {
            lv_label_set_text(s_top_lbl, "CARD SEARCH");
            lv_label_set_text_fmt(s_sub_lbl, "PTS %u (COST 10)", (unsigned)m->train_points);
            if (m->search_card != DARK_CARD_NONE && m->search_outcome == 0U) {
                snprintf(buf, sizeof(buf), "FOUND CARD:\n%s!\nADDED TO HAND (%u/3)",
                         dark_card_info(m->search_card)->name, (unsigned)dark_hand_count(m));
            } else if (m->search_outcome == 1U) {
                snprintf(buf, sizeof(buf), "FOUND TAMERS FLAG!\nNEXT AREA STEPS = 0!");
            } else {
                snprintf(buf, sizeof(buf), "SPEND 10 TRAIN PTS\nTO SEARCH FOR CARDS\nOR TAMERS FLAG!");
            }
            lv_label_set_text(s_info_lbl, buf);
            lv_obj_set_pos(s_info_lbl, 24, 68);
            lv_obj_remove_flag(s_info_lbl, LV_OBJ_FLAG_HIDDEN);
            lv_label_set_text(s_footer, "OK:SEARCH  DN:BACK");
            break;
        }

        case DARK_SCREEN_RECOVER: {
            lv_label_set_text(s_top_lbl, "RECOVERED!");
            lv_label_set_text(s_sub_lbl, "READY TO FIGHT!");
            int py = 62;
            blit_sprite(s_pet_buf, PET_SCALE, dark_form_sprite(m->partner_form, frame),
                        sky_col, grd_col, 142 - py, false, false);
            lv_obj_set_pos(s_pet_img, 55, py);
            lv_obj_remove_flag(s_pet_img, LV_OBJ_FLAG_HIDDEN);
            lv_obj_invalidate(s_pet_img);
            lv_label_set_text(s_footer, "OK:HOME");
            break;
        }

        case DARK_SCREEN_CAMP: {
            const char *mode_lbl = "GUILMON BREAD";
            if (m->camp_mode == DARK_CAMP_PLAY) mode_lbl = "CAMP PLAY";
            else if (m->camp_mode == DARK_CAMP_SLEEP) mode_lbl = "SLEEPING ZZZ";
            else if (m->camp_mode == DARK_CAMP_CLOSEUP) mode_lbl = "CLOSE-UP!";

            lv_label_set_text(s_top_lbl, "CAMP");
            lv_label_set_text(s_sub_lbl, mode_lbl);

            int py = 60;
            bool closeup = (m->camp_mode == DARK_CAMP_CLOSEUP);
            blit_sprite(s_pet_buf, PET_SCALE, dark_form_sprite(m->partner_form, frame),
                        sky_col, grd_col, 142 - py, false, closeup);
            lv_obj_set_pos(s_pet_img, closeup ? 55 : 22, py);
            lv_obj_remove_flag(s_pet_img, LV_OBJ_FLAG_HIDDEN);
            lv_obj_invalidate(s_pet_img);

            if (m->camp_mode == DARK_CAMP_EAT || m->camp_mode == DARK_CAMP_PLAY) {
                dark_prop_t pr = (m->camp_mode == DARK_CAMP_EAT) ? DARK_PROP_BREAD : DARK_PROP_BALL;
                int sy = 88;
                blit_sprite(s_sub_buf, SUB_SCALE, dark_prop_sprite(pr),
                            sky_col, grd_col, 142 - sy, false, false);
                lv_obj_set_pos(s_sub_img, 124, sy);
                lv_obj_remove_flag(s_sub_img, LV_OBJ_FLAG_HIDDEN);
                lv_obj_invalidate(s_sub_img);
            }
            lv_label_set_text(s_footer, "OK:NEXT UP:ZOOM DN:BK");
            break;
        }

        case DARK_SCREEN_SETTING: {
            lv_label_set_text(s_top_lbl, "SETTINGS");
            lv_label_set_text(s_sub_lbl, "D-ARK 25TH");
            snprintf(buf, sizeof(buf),
                     "%c BRIGHT: %u%%\n"
                     "%c VOLUME: %s%u%s\n"
                     "%c AUTO STEP: %s\n"
                     "%c RESET ALL",
                     (m->sub_cursor == 0U) ? '>' : ' ',
                     (unsigned)dark_brightness_pct(m->brightness_level),
                     (m->sub_cursor == 1U) ? '>' : ' ',
                     (m->volume_level == 0U) ? "MUTE" : "",
                     (unsigned)((m->volume_level == 0U) ? 0U : dark_volume_pct(m->volume_level)),
                     (m->volume_level == 0U) ? "" : "%",
                     (m->sub_cursor == 2U) ? '>' : ' ',
                     m->auto_walk_enabled ? "ON" : "PAUSED",
                     (m->sub_cursor == 3U) ? '>' : ' ');
            // Clean up "MUTE0" -> "MUTE"
            if (m->volume_level == 0U) {
                snprintf(buf, sizeof(buf),
                         "%c BRIGHT: %u%%\n"
                         "%c VOLUME: MUTE\n"
                         "%c AUTO STEP: %s\n"
                         "%c RESET ALL",
                         (m->sub_cursor == 0U) ? '>' : ' ',
                         (unsigned)dark_brightness_pct(m->brightness_level),
                         (m->sub_cursor == 1U) ? '>' : ' ',
                         (m->sub_cursor == 2U) ? '>' : ' ',
                         m->auto_walk_enabled ? "ON" : "PAUSED",
                         (m->sub_cursor == 3U) ? '>' : ' ');
            }
            lv_label_set_text(s_info_lbl, buf);
            lv_obj_set_pos(s_info_lbl, 22, 62);
            lv_obj_remove_flag(s_info_lbl, LV_OBJ_FLAG_HIDDEN);
            lv_label_set_text(s_footer, "UP/DN:SEL OK:CHG HOLD:HM");
            break;
        }

        case DARK_SCREEN_RESET_CONFIRM: {
            lv_label_set_text(s_top_lbl, "RESET ALL?");
            lv_label_set_text(s_sub_lbl, "CLEAR SAVE DATA");
            snprintf(buf, sizeof(buf), "%c NO (CANCEL)\n%c YES (RESET)",
                     (m->sub_cursor == 0U) ? '>' : ' ',
                     (m->sub_cursor == 1U) ? '>' : ' ');
            lv_label_set_text(s_info_lbl, buf);
            lv_obj_set_pos(s_info_lbl, 34, 76);
            lv_obj_remove_flag(s_info_lbl, LV_OBJ_FLAG_HIDDEN);
            lv_label_set_text(s_footer, "UP:SEL OK:CONFIRM DN:BK");
            break;
        }

        case DARK_SCREEN_BATTLE_RULE: {
            lv_label_set_text(s_top_lbl, "BATTLE RULE");
            lv_label_set_text(s_sub_lbl, ei->name);
            snprintf(buf, sizeof(buf),
                     m->battle_rule == DARK_RULE_MASH
                         ? "RULE: MASH!\nTAP OK FAST DURING\nATTACK CLASH!"
                         : "RULE: FOLLOW!\nPRESS SHOWN ARROWS\n(UP/DN/OK) IN 2s!");
            lv_label_set_text(s_info_lbl, buf);
            lv_obj_set_pos(s_info_lbl, 22, 70);
            lv_obj_remove_flag(s_info_lbl, LV_OBJ_FLAG_HIDDEN);
            lv_label_set_text(s_footer, "OK:START BATTLE");
            break;
        }

        case DARK_SCREEN_BATTLE_EVO: {
            uint8_t cnt = 0;
            dark_form_t f = nth_unlocked_form_ui(m, m->sub_cursor, &cnt);
            const dark_form_info_t *fi = dark_form_info(f);
            lv_label_set_text(s_top_lbl, "EVOLVE?");
            lv_label_set_text_fmt(s_sub_lbl, "%s (PWR %u)", fi->name, (unsigned)fi->power);

            int py = 58;
            blit_sprite(s_pet_buf, PET_SCALE, dark_form_sprite(f, frame),
                        sky_col, grd_col, 142 - py, false, false);
            lv_obj_set_pos(s_pet_img, 55, py);
            lv_obj_remove_flag(s_pet_img, LV_OBJ_FLAG_HIDDEN);
            lv_obj_invalidate(s_pet_img);

            lv_label_set_text(s_bot_lbl, (fi->power + 2U < ei->power) ? "! STRONG ENEMY !" : fi->stage);
            lv_obj_remove_flag(s_bot_lbl, LV_OBJ_FLAG_HIDDEN);
            lv_label_set_text(s_footer, "UP:FORM  OK:CHOOSE");
            break;
        }

        case DARK_SCREEN_BATTLE_CARD: {
            uint8_t hc = dark_hand_count(m);
            lv_label_set_text(s_top_lbl, "CARD SLASH?");
            if (m->sub_cursor == 0U || hc == 0U) {
                lv_label_set_text(s_sub_lbl, "NO CARD (FIGHT)");
                lv_label_set_text(s_info_lbl, "> FIGHT DIRECTLY\n\nPRESS UP TO PICK\nA HELD CARD.");
            } else {
                dark_card_t c = m->hand_cards[m->sub_cursor - 1U];
                const dark_card_info_t *ci = dark_card_info(c);
                lv_label_set_text(s_sub_lbl, ci->name);
                snprintf(buf, sizeof(buf), "> SLASH CARD!\n%s\n(CONSUMED ON USE)", ci->effect_desc);
                lv_label_set_text(s_info_lbl, buf);
            }
            lv_obj_set_pos(s_info_lbl, 24, 68);
            lv_obj_remove_flag(s_info_lbl, LV_OBJ_FLAG_HIDDEN);
            lv_label_set_text(s_footer, "UP:CARD  OK:CONFIRM");
            break;
        }

        case DARK_SCREEN_BATTLE_CLASH:
        case DARK_SCREEN_BATTLE_HIT: {
            lv_label_set_text(s_top_lbl, (m->screen == DARK_SCREEN_BATTLE_CLASH)
                                         ? "ATTACK CLASH!" : (m->last_clash_won ? "DIRECT HIT!!" : "ENEMY HIT!"));
            if (m->screen == DARK_SCREEN_BATTLE_CLASH) {
                if (m->battle_rule == DARK_RULE_MASH) {
                    lv_label_set_text_fmt(s_sub_lbl, "MASH OK! (%u%%)", (unsigned)m->clash_score);
                } else {
                    snprintf(buf, sizeof(buf), "%s %s %s %s",
                             (m->follow_pos > 0) ? "*" : arrow_name(m->follow_seq[0]),
                             (m->follow_pos > 1) ? "*" : arrow_name(m->follow_seq[1]),
                             (m->follow_pos > 2) ? "*" : arrow_name(m->follow_seq[2]),
                             (m->follow_pos > 3) ? "*" : arrow_name(m->follow_seq[3]));
                    lv_label_set_text(s_sub_lbl, buf);
                }
            } else {
                lv_label_set_text(s_sub_lbl, m->support_triggered ? "SUPPORT BONUS!" : bfi->attack_name);
            }

            // 5-HP Pips
            for (int i = 0; i < DARK_BATTLE_MAX_HP; i++) {
                lv_obj_set_style_bg_color(s_p_hp[i],
                    lv_color_hex((i < (int)m->player_hp) ? 0x2ECC71U : 0x2D3748U), 0);
                lv_obj_remove_flag(s_p_hp[i], LV_OBJ_FLAG_HIDDEN);

                lv_obj_set_style_bg_color(s_e_hp[i],
                    lv_color_hex((i < (int)m->enemy_hp) ? 0xEF4444U : 0x2D3748U), 0);
                lv_obj_remove_flag(s_e_hp[i], LV_OBJ_FLAG_HIDDEN);
            }

            // Partner left (96x96) vs Enemy right (64x64) inside circle
            blit_sprite(s_pet_buf, PET_SCALE, dark_form_sprite(m->battle_form, frame),
                        sky_col, grd_col, 142 - 68, false, false);
            lv_obj_set_pos(s_pet_img, 4, 68);
            lv_obj_remove_flag(s_pet_img, LV_OBJ_FLAG_HIDDEN);
            lv_obj_invalidate(s_pet_img);

            blit_sprite(s_sub_buf, SUB_SCALE, dark_enemy_sprite(m->enemy, frame),
                        sky_col, grd_col, 142 - 84, true, false);
            lv_obj_set_pos(s_sub_img, 138, 84);
            lv_obj_remove_flag(s_sub_img, LV_OBJ_FLAG_HIDDEN);
            lv_obj_invalidate(s_sub_img);

            // Animated dual clash beams in center (x=88..140)
            int split = 96 + (int)(((int)m->clash_score - 50) * 26) / 50;
            if (split < 82) split = 82;
            if (split > 134) split = 134;
            lv_obj_set_pos(s_beam_p, 74, 108);
            lv_obj_set_size(s_beam_p, split - 74, 10);
            lv_obj_remove_flag(s_beam_p, LV_OBJ_FLAG_HIDDEN);

            lv_obj_set_pos(s_beam_e, split, 108);
            lv_obj_set_size(s_beam_e, 144 - split, 10);
            lv_obj_remove_flag(s_beam_e, LV_OBJ_FLAG_HIDDEN);

            lv_label_set_text(s_footer,
                (m->battle_rule == DARK_RULE_MASH) ? "MASH OK FAST!!" : "FOLLOW ARROWS!!");
            break;
        }

        case DARK_SCREEN_BATTLE_RESULT: {
            lv_label_set_text(s_top_lbl, m->battle_won ? "VICTORY!!" : "DEFEATED...");
            lv_label_set_text(s_sub_lbl, m->battle_won ? bfi->name : "PARTNER HURT");
            snprintf(buf, sizeof(buf),
                     m->battle_won
                         ? "BOND: %u / %u\nWIN RATE: %u%%\n%s"
                         : "USE RECOVER MENU\nTO HEAL PARTNER!\nWIN RATE: %u%%",
                     m->battle_won ? (unsigned)m->bond_memory : (unsigned)dark_win_rate(m),
                     (unsigned)DARK_BOND_PER_STAGE,
                     (unsigned)dark_win_rate(m),
                     m->is_boss_battle ? "AREA BOSS CLEARED!" : "NEXT: BOSS ROUND!");
            lv_label_set_text(s_info_lbl, buf);
            lv_obj_set_pos(s_info_lbl, 24, 68);
            lv_obj_remove_flag(s_info_lbl, LV_OBJ_FLAG_HIDDEN);
            lv_label_set_text(s_footer, "OK:CONTINUE");
            break;
        }

        case DARK_SCREEN_EVO_UNLOCK: {
            const dark_form_info_t *ef = dark_form_info(m->unlocked_evo_form);
            lv_label_set_text(s_top_lbl, "NEW EVOLUTION!");
            lv_label_set_text(s_sub_lbl, ef->name);
            int py = 62;
            blit_sprite(s_pet_buf, PET_SCALE, dark_form_sprite(m->unlocked_evo_form, frame),
                        sky_col, sky_col, 212, false, false);
            lv_obj_set_pos(s_pet_img, 55, py);
            lv_obj_remove_flag(s_pet_img, LV_OBJ_FLAG_HIDDEN);
            lv_obj_invalidate(s_pet_img);
            lv_label_set_text(s_footer, "EVOLUTION UNLOCKED!");
            break;
        }

        default:
            break;
    }
}
