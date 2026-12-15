// tests/test_dark_model.c
// Host-side C11 unit tests for D-ARK -25th COLOR EVOLUTION- (Takato Matsuda Ver.)
#include "dark_model.h"
#include "dark_sprites.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static void test_init_and_starter_deck(void) {
    dark_model_t m;
    dark_init(&m, 12345U);

    assert(m.base_form == DARK_FORM_GUILMON);
    assert(m.active_form == DARK_FORM_GUILMON);
    assert(m.level == 1U);
    assert(m.dp == DARK_MAX_DP);
    assert(m.bond == 30U);
    assert(m.card_counts[DARK_CARD_HIGH_SPEED] == 2U);
    assert(m.card_counts[DARK_CARD_POWER_PLUGIN] == 2U);
    assert(m.card_counts[DARK_CARD_WHITE_WINGS] == 1U);
    assert(m.card_counts[DARK_CARD_BLUE_CARD] == 1U);
    assert(dark_total_cards(&m) == 6U);
    assert(m.screen == DARK_SCREEN_HOME);
}

static void test_card_slash_and_matrix_evolution(void) {
    dark_model_t m;
    dark_init(&m, 42U);

    // Enter battle directly via BTL menu
    m.selected_menu = DARK_MENU_BATTLE;
    dark_handle_input(&m, DARK_INPUT_OK);
    assert(m.screen == DARK_SCREEN_BATTLE_PRE);

    // Owned cards in starter deck: 0=FIGHT, 1=HIGH_SPEED, 2=POWER, 3=WHITE_WINGS, 4=BLUE_CARD
    for (int i = 0; i < 4; i++) {
        dark_handle_input(&m, DARK_INPUT_UP);
    }
    dark_handle_input(&m, DARK_INPUT_OK);
    assert(m.screen == DARK_SCREEN_CARD_SLASH_ANIM);
    assert(m.slashed_card == DARK_CARD_BLUE_CARD);
    assert(m.active_form == DARK_FORM_WARGROWLMON);
    assert(m.card_counts[DARK_CARD_BLUE_CARD] == 0U);
    assert((m.unlocked_forms_mask & (1U << DARK_FORM_WARGROWLMON)) != 0U);
    assert(dark_take_sfx(&m) == DARK_SFX_EVO_MATRIX);

    // Advance slash anim -> enters battle charge
    dark_tick(&m, 2000U);
    assert(m.screen == DARK_SCREEN_BATTLE_CHARGE);

    // Test Red Card -> Dukemon Crimson Mode
    m.card_counts[DARK_CARD_RED_CARD] = 1U;
    m.screen = DARK_SCREEN_BATTLE_PRE;
    m.cursor = 4; // HIGH_SPEED(1), POWER(2), WHITE_WINGS(3), RED_CARD(4)
    dark_handle_input(&m, DARK_INPUT_OK);
    assert(m.active_form == DARK_FORM_DUKEMON_CM);
    assert(m.battle_red_card_active);
    assert((m.unlocked_forms_mask & (1U << DARK_FORM_DUKEMON_CM)) != 0U);
}

static void test_radar_search_and_boss_unlock(void) {
    dark_model_t m;
    dark_init(&m, 999U);

    m.selected_menu = DARK_MENU_MAP;
    dark_handle_input(&m, DARK_INPUT_OK);
    assert(m.screen == DARK_SCREEN_MAP);

    // Advance radar steps to trigger Area 0 Boss (Impmon)
    m.area_progress = DARK_STEPS_PER_AREA - 1U;
    dark_handle_input(&m, DARK_INPUT_OK);
    assert(m.screen == DARK_SCREEN_SEARCH_ANIM);
    assert(m.search_found_boss);

    dark_tick(&m, 2000U);
    assert(m.screen == DARK_SCREEN_BATTLE_PRE);
    assert(m.is_boss_battle);
    assert(m.enemy == DARK_ENEMY_IMPMON);

    // Fight & mash charge to beat Impmon
    m.level = 10U;
    m.base_form = DARK_FORM_GROWLMON;
    m.active_form = DARK_FORM_GROWLMON;
    dark_handle_input(&m, DARK_INPUT_OK); // Fight directly
    assert(m.screen == DARK_SCREEN_BATTLE_CHARGE);
    for (int i = 0; i < 8; i++) {
        dark_handle_input(&m, DARK_INPUT_OK);
    }
    assert(m.charge_power == 100U);

    // Run battle to completion
    for (int i = 0; i < 120 && m.screen != DARK_SCREEN_BATTLE_RESULT &&
                    m.screen != DARK_SCREEN_EVO_ANIM; i++) {
        dark_tick(&m, 100U);
    }
    assert(m.battle_won);
    assert((m.defeated_boss_mask & (1U << DARK_ENEMY_IMPMON)) != 0U);
    assert(m.highest_area == 1U);
    assert(m.current_area == 1U);
}

static void test_training_and_camp(void) {
    dark_model_t m;
    dark_init(&m, 777U);

    // Training: hit 5 times inside sweet spot
    m.selected_menu = DARK_MENU_TRAIN;
    dark_handle_input(&m, DARK_INPUT_OK);
    assert(m.screen == DARK_SCREEN_TRAIN);
    for (int r = 0; r < 5; r++) {
        m.train_cursor = (uint8_t)((m.train_sweet_min + m.train_sweet_max) / 2U);
        dark_handle_input(&m, DARK_INPUT_OK);
    }
    assert(m.train_success);
    assert(m.bond == 35U);
    assert(m.exp == 20U);

    // Return home & enter Camp -> Guilmon Bread
    m.screen = DARK_SCREEN_HOME;
    m.selected_menu = DARK_MENU_CAMP;
    dark_handle_input(&m, DARK_INPUT_OK);
    assert(m.screen == DARK_SCREEN_CAMP);
    dark_handle_input(&m, DARK_INPUT_OK); // cursor 0 = Guilmon Bread
    assert(m.screen == DARK_SCREEN_CAMP_ANIM);
    assert(m.bond == 43U);
    assert(dark_take_sfx(&m) == DARK_SFX_BREAD);

    // Camp -> Heal & Rest
    m.screen = DARK_SCREEN_CAMP;
    m.hp = 10U;
    m.injured = true;
    m.cursor = 1U;
    dark_handle_input(&m, DARK_INPUT_OK);
    assert(m.hp == m.max_hp);
    assert(!m.injured);
    assert(dark_take_sfx(&m) == DARK_SFX_HEAL);
}

static void test_permanent_evolution_branching(void) {
    // High bond -> Dukemon
    dark_model_t a;
    dark_init(&a, 10U);
    a.base_form = DARK_FORM_WARGROWLMON;
    a.active_form = DARK_FORM_WARGROWLMON;
    a.level = 19U;
    a.exp = 310U; // need = 30 + 19*15 = 315
    a.bond = 60U;
    a.selected_menu = DARK_MENU_TRAIN;
    dark_handle_input(&a, DARK_INPUT_OK);
    for (int r = 0; r < 5; r++) {
        a.train_cursor = (uint8_t)((a.train_sweet_min + a.train_sweet_max) / 2U);
        dark_handle_input(&a, DARK_INPUT_OK);
    }
    assert(a.base_form == DARK_FORM_DUKEMON);
    assert(a.screen == DARK_SCREEN_EVO_ANIM);

    // Low bond -> Megidramon
    dark_model_t b;
    dark_init(&b, 10U);
    b.base_form = DARK_FORM_WARGROWLMON;
    b.active_form = DARK_FORM_WARGROWLMON;
    b.level = 19U;
    b.exp = 310U;
    b.bond = 20U;
    b.selected_menu = DARK_MENU_TRAIN;
    dark_handle_input(&b, DARK_INPUT_OK);
    for (int r = 0; r < 5; r++) {
        b.train_cursor = (uint8_t)((b.train_sweet_min + b.train_sweet_max) / 2U);
        dark_handle_input(&b, DARK_INPUT_OK);
    }
    assert(b.base_form == DARK_FORM_MEGIDRAMON);
    assert(b.screen == DARK_SCREEN_EVO_ANIM);
}

static void test_serialization_and_corruption(void) {
    dark_model_t m;
    dark_init(&m, 555U);
    m.base_form = DARK_FORM_DUKEMON;
    m.active_form = DARK_FORM_DUKEMON;
    m.level = 24U;
    m.exp = 88U;
    m.bond = 92U;
    m.highest_area = 3U;
    m.current_area = 2U;
    m.battles_total = 15U;
    m.battles_won = 13U;
    m.card_counts[DARK_CARD_RED_CARD] = 2U;
    m.sound_enabled = false;

    uint8_t blob[DARK_SAVE_BLOB_SIZE];
    assert(dark_serialize(&m, blob, sizeof(blob)) == DARK_SAVE_BLOB_SIZE);

    dark_model_t loaded;
    assert(dark_deserialize(&loaded, blob, sizeof(blob)));
    assert(loaded.base_form == DARK_FORM_DUKEMON);
    assert(loaded.level == 24U);
    assert(loaded.exp == 88U);
    assert(loaded.bond == 92U);
    assert(loaded.highest_area == 3U);
    assert(loaded.current_area == 2U);
    assert(loaded.battles_total == 15U);
    assert(loaded.battles_won == 13U);
    assert(loaded.card_counts[DARK_CARD_RED_CARD] == 2U);
    assert(!loaded.sound_enabled);

    // Flip a bit -> CRC32 must reject
    blob[12] ^= 0xFFU;
    assert(!dark_deserialize(&loaded, blob, sizeof(blob)));
}

static void test_color_sprites_integrity(void) {
    for (int f = 0; f < DARK_FORM_COUNT; f++) {
        for (uint8_t fr = 0; fr < 2; fr++) {
            const dark_csprite16_t *sp = dark_form_sprite((dark_form_t)f, fr);
            assert(sp != NULL);
            for (int r = 0; r < DARK_SPRITE_SIZE; r++) {
                assert(strlen(sp->rows[r]) == DARK_SPRITE_SIZE);
            }
        }
    }
    for (int e = 0; e < DARK_ENEMY_COUNT; e++) {
        for (uint8_t fr = 0; fr < 2; fr++) {
            const dark_csprite16_t *sp = dark_enemy_sprite((dark_enemy_t)e, fr);
            assert(sp != NULL);
            for (int r = 0; r < DARK_SPRITE_SIZE; r++) {
                assert(strlen(sp->rows[r]) == DARK_SPRITE_SIZE);
            }
        }
    }
    for (int p = 0; p < DARK_PROP_COUNT; p++) {
        const dark_csprite16_t *sp = dark_prop_sprite((dark_prop_t)p);
        assert(sp != NULL);
        for (int r = 0; r < DARK_SPRITE_SIZE; r++) {
            assert(strlen(sp->rows[r]) == DARK_SPRITE_SIZE);
        }
    }
    assert(dark_sprite_color_rgb('.') == 0xFFFFFFFFU);
    assert(dark_sprite_color_rgb('R') != 0xFFFFFFFFU);
}

int main(void) {
    test_init_and_starter_deck();
    test_card_slash_and_matrix_evolution();
    test_radar_search_and_boss_unlock();
    test_training_and_camp();
    test_permanent_evolution_branching();
    test_serialization_and_corruption();
    test_color_sprites_integrity();
    printf("test_dark_model: PASS\n");
    return 0;
}
