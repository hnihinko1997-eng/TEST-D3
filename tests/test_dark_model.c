// tests/test_dark_model.c
// Host-side C11 unit tests for D-ARK -25th COLOR EVOLUTION- (Takato Matsuda Ver. v2)
#include "dark_model.h"
#include "dark_sprites.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static void test_init_and_auto_walk(void) {
    dark_model_t m;
    dark_init(&m, 12345U);

    assert(m.partner_form == DARK_FORM_GUILMON);
    assert(m.screen == DARK_SCREEN_HOME);
    assert(dark_hand_count(&m) == 3U);
    assert(m.auto_walk_enabled);
    assert(dark_brightness_pct(m.brightness_level) == 100U);
    assert(dark_volume_pct(m.volume_level) == 75U);

    uint16_t s0 = m.steps_remaining;
    assert(s0 > 5U);

    // 1.2s tick -> auto-walk deducts 1 step
    dark_tick(&m, 1200U);
    assert(m.steps_remaining == s0 - 1U);

    // UP click on Home -> manual +5 step boost
    dark_handle_input(&m, DARK_INPUT_UP);
    assert(m.steps_remaining == s0 - 6U);

    // Pause auto-walk -> 5 seconds tick should NOT deduct steps
    m.auto_walk_enabled = false;
    uint16_t sp = m.steps_remaining;
    dark_tick(&m, 5000U);
    assert(m.steps_remaining == sp);

    // Manual step boost to 0 -> triggers encounter alert!
    m.steps_remaining = 3U;
    dark_handle_input(&m, DARK_INPUT_UP);
    assert(m.steps_remaining == 0U);
    assert(m.screen == DARK_SCREEN_ENCOUNTER);
}

static void test_settings_brightness_volume_autowalk(void) {
    dark_model_t m;
    dark_init(&m, 77U);
    (void)dark_take_settings_dirty(&m);

    // Long-press OK from Home -> SETTING
    dark_handle_input(&m, DARK_INPUT_OK_LONG);
    assert(m.screen == DARK_SCREEN_SETTING);

    // Cursor 0: Brightness 100% -> 25% -> 50%
    dark_handle_input(&m, DARK_INPUT_OK);
    assert(dark_brightness_pct(m.brightness_level) == 25U);
    assert(dark_take_settings_dirty(&m));
    dark_handle_input(&m, DARK_INPUT_OK);
    assert(dark_brightness_pct(m.brightness_level) == 50U);

    // Cursor 1: Volume 75% -> 100% -> 0% (MUTE)
    dark_handle_input(&m, DARK_INPUT_DOWN);
    dark_handle_input(&m, DARK_INPUT_OK);
    assert(dark_volume_pct(m.volume_level) == 100U);
    dark_handle_input(&m, DARK_INPUT_OK);
    assert(dark_volume_pct(m.volume_level) == 0U);

    // Cursor 2: Auto-walk ON -> PAUSED
    dark_handle_input(&m, DARK_INPUT_DOWN);
    dark_handle_input(&m, DARK_INPUT_OK);
    assert(!m.auto_walk_enabled);
}

static void test_5hp_battle_card_slash_and_bond(void) {
    dark_model_t m;
    dark_init(&m, 42U);

    // Trigger encounter & enter battle
    m.steps_remaining = 1U;
    dark_handle_input(&m, DARK_INPUT_UP);
    assert(m.screen == DARK_SCREEN_ENCOUNTER);
    dark_handle_input(&m, DARK_INPUT_OK);
    assert(m.screen == DARK_SCREEN_BATTLE_RULE);
    assert(m.player_hp == DARK_BATTLE_MAX_HP);
    assert(m.enemy_hp == DARK_BATTLE_MAX_HP);

    // Advance RULE -> EVO -> CARD
    dark_handle_input(&m, DARK_INPUT_OK);
    assert(m.screen == DARK_SCREEN_BATTLE_EVO);
    dark_handle_input(&m, DARK_INPUT_OK);
    assert(m.screen == DARK_SCREEN_BATTLE_CARD);

    // Select 3rd held card (BLUE CARD) -> Matrix Evolution!
    dark_handle_input(&m, DARK_INPUT_UP); // 1: HIGH_SPEED
    dark_handle_input(&m, DARK_INPUT_UP); // 2: POWER_PLUGIN
    dark_handle_input(&m, DARK_INPUT_UP); // 3: BLUE_CARD
    dark_handle_input(&m, DARK_INPUT_OK);
    assert(m.screen == DARK_SCREEN_CARD_SLASH);
    assert(m.slashed_card == DARK_CARD_BLUE_CARD);
    assert(m.battle_form == DARK_FORM_WARGROWLMON);
    assert(dark_hand_count(&m) == 2U);

    // Finish slash anim -> enters CLASH
    dark_tick(&m, 1800U);
    assert(m.screen == DARK_SCREEN_BATTLE_CLASH);

    // Force MASH rule and mash to win
    m.battle_rule = DARK_RULE_MASH;
    for (int round = 0; round < 6 && m.screen != DARK_SCREEN_BATTLE_RESULT &&
                        m.screen != DARK_SCREEN_EVO_UNLOCK; round++) {
        if (m.screen == DARK_SCREEN_BATTLE_CLASH) {
            for (int k = 0; k < 8; k++) dark_handle_input(&m, DARK_INPUT_OK);
        }
        dark_tick(&m, 2500U);
    }
    assert(m.battle_won);
    assert(m.bond_memory == 1U);
    assert((m.unlocked_friends_mask & (1U << DARK_ENEMY_IMPMON)) != 0U);
}

static void test_training_search_camp_recover(void) {
    dark_model_t m;
    dark_init(&m, 888U);

    // Camp via OK on Home
    dark_handle_input(&m, DARK_INPUT_OK);
    assert(m.screen == DARK_SCREEN_CAMP);
    assert(m.camp_mode == DARK_CAMP_EAT);
    dark_handle_input(&m, DARK_INPUT_OK);
    assert(m.camp_mode == DARK_CAMP_PLAY);
    dark_handle_input(&m, DARK_INPUT_UP);
    assert(m.camp_mode == DARK_CAMP_CLOSEUP);
    dark_handle_input(&m, DARK_INPUT_DOWN);
    assert(m.screen == DARK_SCREEN_HOME);

    // Training -> earn +10 pts -> Search spends 10 pts
    m.screen = DARK_SCREEN_MENU;
    m.menu_cursor = DARK_MENU_TRAINING;
    dark_handle_input(&m, DARK_INPUT_OK);
    assert(m.screen == DARK_SCREEN_TRAINING);
    for (int i = 0; i < 6; i++) dark_handle_input(&m, DARK_INPUT_OK);
    dark_tick(&m, 2500U);
    assert(m.train_passed);
    assert(m.train_points == 10U);

    m.screen = DARK_SCREEN_MENU;
    m.menu_cursor = DARK_MENU_SEARCH;
    dark_handle_input(&m, DARK_INPUT_OK);
    assert(m.screen == DARK_SCREEN_SEARCH);
    dark_handle_input(&m, DARK_INPUT_OK);
    assert(m.train_points == 0U);

    // Injury -> Recover
    m.injured = true;
    m.screen = DARK_SCREEN_MENU;
    m.menu_cursor = DARK_MENU_RECOVER;
    dark_handle_input(&m, DARK_INPUT_OK);
    assert(!m.injured);
    assert(m.screen == DARK_SCREEN_RECOVER);
}

static void test_serialization_v2_and_crc(void) {
    dark_model_t m;
    dark_init(&m, 555U);
    m.partner_form = DARK_FORM_DUKEMON;
    m.unlocked_forms_mask |= (1U << DARK_FORM_DUKEMON);
    m.brightness_level = 1U; // 50%
    m.volume_level = 0U;     // MUTE
    m.auto_walk_enabled = false;
    m.train_points = 40U;
    m.steps_remaining = 17U;

    uint8_t blob[DARK_SAVE_BLOB_SIZE];
    assert(dark_serialize(&m, blob, sizeof(blob)) == DARK_SAVE_BLOB_SIZE);

    dark_model_t loaded;
    assert(dark_deserialize(&loaded, blob, sizeof(blob)));
    assert(loaded.partner_form == DARK_FORM_DUKEMON);
    assert(loaded.brightness_level == 1U);
    assert(loaded.volume_level == 0U);
    assert(!loaded.auto_walk_enabled);
    assert(loaded.train_points == 40U);
    assert(loaded.steps_remaining == 17U);

    blob[16] ^= 0xFFU;
    assert(!dark_deserialize(&loaded, blob, sizeof(blob)));
}

static void test_32x32_sprites(void) {
    for (int f = 0; f < DARK_FORM_COUNT; f++) {
        for (uint8_t fr = 0; fr < 2; fr++) {
            const dark_csprite32_t *sp = dark_form_sprite((dark_form_t)f, fr);
            assert(sp != NULL);
            for (int r = 0; r < DARK_SPRITE_SIZE; r++) {
                assert(strlen(sp->rows[r]) == DARK_SPRITE_SIZE);
            }
        }
    }
    for (int e = 0; e < DARK_ENEMY_COUNT; e++) {
        for (uint8_t fr = 0; fr < 2; fr++) {
            const dark_csprite32_t *sp = dark_enemy_sprite((dark_enemy_t)e, fr);
            assert(sp != NULL);
            for (int r = 0; r < DARK_SPRITE_SIZE; r++) {
                assert(strlen(sp->rows[r]) == DARK_SPRITE_SIZE);
            }
        }
    }
    for (int p = 0; p < DARK_PROP_COUNT; p++) {
        const dark_csprite32_t *sp = dark_prop_sprite((dark_prop_t)p);
        assert(sp != NULL);
        for (int r = 0; r < DARK_SPRITE_SIZE; r++) {
            assert(strlen(sp->rows[r]) == DARK_SPRITE_SIZE);
        }
    }
}

int main(void) {
    test_init_and_auto_walk();
    test_settings_brightness_volume_autowalk();
    test_5hp_battle_card_slash_and_bond();
    test_training_search_camp_recover();
    test_serialization_v2_and_crc();
    test_32x32_sprites();
    printf("test_dark_model: PASS\n");
    return 0;
}
