// main/dark_model.h
// Pure C11 engine for D-ARK -25th COLOR EVOLUTION- (Takato Matsuda Ver.)
// Independent of ESP-IDF and LVGL for full host-side unit testing.
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define DARK_MAX_BOND           100
#define DARK_MAX_DP             20
#define DARK_MAX_DECK_CARDS     8
#define DARK_AREA_COUNT         5
#define DARK_STEPS_PER_AREA     6
#define DARK_SAVE_BLOB_SIZE     80

typedef enum {
    DARK_FORM_GUILMON = 0,
    DARK_FORM_GROWLMON,
    DARK_FORM_WARGROWLMON,
    DARK_FORM_DUKEMON,
    DARK_FORM_DUKEMON_CM,
    DARK_FORM_MEGIDRAMON,
    DARK_FORM_COUNT,
} dark_form_t;

typedef enum {
    DARK_ENEMY_IMPMON = 0,
    DARK_ENEMY_DEVIMON,
    DARK_ENEMY_BEELZEMON,
    DARK_ENEMY_DREAPER_ADR,
    DARK_ENEMY_MOTHER_DREAPER,
    DARK_ENEMY_COUNT,
} dark_enemy_t;

typedef enum {
    DARK_CARD_NONE = 0,
    DARK_CARD_HIGH_SPEED,      // High-Speed Plug-In B: +25% ATK & first strike
    DARK_CARD_POWER_PLUGIN,    // Power Plug-In: +40% ATK
    DARK_CARD_HYPER_WING,      // Hyper Wing: +20% ATK + evade counter
    DARK_CARD_WHITE_WINGS,     // White Wings: Restore 35% HP
    DARK_CARD_KING_DEVICE,     // King Device: +50% ATK (Ultimate boost)
    DARK_CARD_SUPER_EVO_S,     // Super Evolution Plug-In S: Evolve +1 stage in battle
    DARK_CARD_BLUE_CARD,       // Blue Card: Matrix Evolution (WarGrowlmon / Dukemon)
    DARK_CARD_RED_CARD,        // Red Card: D-Reaper Immunity & Dukemon Crimson Mode!
    DARK_CARD_COUNT,
} dark_card_t;

typedef enum {
    DARK_MENU_MAP = 0,         // Adventure Map & Digimon Search
    DARK_MENU_CARD,            // Card Slash Deck
    DARK_MENU_BATTLE,          // Quick Arena / Boss Battle
    DARK_MENU_TRAIN,           // Tamer Training
    DARK_MENU_CAMP,            // Camp (Guilmon Bread / Heal / Rest / Status)
    DARK_MENU_DATA,            // Collection & Sound / System
    DARK_MENU_COUNT,
} dark_menu_t;

typedef enum {
    DARK_SCREEN_HOME = 0,
    DARK_SCREEN_MAP,
    DARK_SCREEN_SEARCH_ANIM,
    DARK_SCREEN_CARD_DECK,
    DARK_SCREEN_CARD_SLASH_ANIM,
    DARK_SCREEN_BATTLE_PRE,    // Choose Card to Slash or Fight directly
    DARK_SCREEN_BATTLE_CHARGE, // Mash OK/UP to charge Tamer Gauge
    DARK_SCREEN_BATTLE_CLASH,  // Signature attack animation
    DARK_SCREEN_BATTLE_RESULT,
    DARK_SCREEN_TRAIN,
    DARK_SCREEN_TRAIN_RESULT,
    DARK_SCREEN_CAMP,
    DARK_SCREEN_CAMP_ANIM,
    DARK_SCREEN_STATUS,
    DARK_SCREEN_COLLECTION,
    DARK_SCREEN_SYSTEM,
    DARK_SCREEN_RESET_CONFIRM,
    DARK_SCREEN_EVO_ANIM,
} dark_screen_t;

typedef enum {
    DARK_INPUT_UP = 0,
    DARK_INPUT_DOWN,
    DARK_INPUT_OK,
    DARK_INPUT_OK_LONG,
} dark_input_t;

typedef enum {
    DARK_SFX_NONE = 0,
    DARK_SFX_CURSOR,
    DARK_SFX_CONFIRM,
    DARK_SFX_CANCEL,
    DARK_SFX_RADAR,
    DARK_SFX_CARD_FOUND,
    DARK_SFX_CARD_SLASH,
    DARK_SFX_EVO_MATRIX,
    DARK_SFX_ATTACK,
    DARK_SFX_HIT,
    DARK_SFX_MISS,
    DARK_SFX_WIN,
    DARK_SFX_LOSE,
    DARK_SFX_BREAD,
    DARK_SFX_HEAL,
} dark_sfx_t;

typedef struct {
    const char *name;
    const char *stage;
    const char *attack_name;
    uint16_t base_hp;
    uint8_t base_atk;
    uint8_t unlock_level;
} dark_form_info_t;

typedef struct {
    const char *name;
    const char *area_name;
    uint16_t hp;
    uint8_t atk;
    uint8_t reward_exp;
    dark_card_t drop_card;
} dark_enemy_info_t;

typedef struct {
    const char *name;
    const char *short_code;
    const char *effect_desc;
} dark_card_info_t;

typedef struct {
    // Persistent Tamer & Partner state
    dark_form_t base_form;       // Partner's current permanent form
    dark_form_t active_form;     // Active battle form (may be Matrix-evolved!)
    uint8_t level;               // 1..50
    uint16_t exp;
    uint16_t hp;
    uint16_t max_hp;
    uint8_t dp;                  // 0..20
    uint8_t bond;                // 0..100 (Takato <-> Guilmon sync!)
    uint8_t current_area;        // 0..4
    uint8_t area_progress;       // 0..DARK_STEPS_PER_AREA
    uint8_t highest_area;        // 0..4
    uint8_t card_counts[DARK_CARD_COUNT];
    uint16_t unlocked_forms_mask;
    uint16_t defeated_boss_mask;
    uint16_t battles_total;
    uint16_t battles_won;
    bool sound_enabled;
    bool injured;

    // Transient UI & gameplay state
    dark_screen_t screen;
    dark_menu_t selected_menu;
    uint8_t cursor;
    uint8_t anim_tick;
    uint8_t anim_timer;
    int8_t pet_x;
    int8_t pet_dir;
    bool state_dirty;

    // Radar / Search result
    dark_card_t last_found_card;
    bool search_found_boss;
    bool search_found_card;

    // Card Slash state
    dark_card_t slashed_card;
    bool slash_from_battle;
    uint8_t battle_atk_bonus_pct;
    bool battle_evade_ready;
    bool battle_red_card_active;

    // Battle state
    dark_enemy_t enemy;
    bool is_boss_battle;
    uint16_t enemy_hp;
    uint16_t enemy_max_hp;
    uint8_t charge_power;        // 0..100
    uint8_t charge_ticks;
    uint8_t battle_round;
    bool battle_won;
    uint8_t battle_exp_gained;

    // Training mini-game
    uint8_t train_round;
    uint8_t train_hits;
    uint8_t train_cursor;
    int8_t train_dir;
    uint8_t train_sweet_min;
    uint8_t train_sweet_max;
    bool train_success;

    // Camp animation tag (0=Bread, 1=Heal, 2=Rest)
    uint8_t camp_action;

    // Evolution animation
    dark_form_t evo_from;
    dark_form_t evo_to;
    dark_screen_t evo_return_screen;

    // Deterministic PRNG
    uint32_t rng_state;

    // Pending SFX
    dark_sfx_t pending_sfx;
} dark_model_t;

const dark_form_info_t *dark_form_info(dark_form_t form);
const dark_enemy_info_t *dark_enemy_info(dark_enemy_t enemy);
const dark_card_info_t *dark_card_info(dark_card_t card);
const char *dark_menu_label(dark_menu_t menu);
const char *dark_area_name(uint8_t area);

void dark_init(dark_model_t *m, uint32_t seed);
void dark_reset(dark_model_t *m);
void dark_tick(dark_model_t *m, uint32_t dt_ms);
void dark_handle_input(dark_model_t *m, dark_input_t input);

dark_sfx_t dark_take_sfx(dark_model_t *m);
bool dark_take_dirty(dark_model_t *m);
uint8_t dark_win_rate(const dark_model_t *m);
uint8_t dark_total_cards(const dark_model_t *m);

size_t dark_serialize(const dark_model_t *m, uint8_t *out, size_t out_cap);
bool dark_deserialize(dark_model_t *m, const uint8_t *in, size_t in_len);

#ifdef __cplusplus
}
#endif
