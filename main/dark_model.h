// main/dark_model.h
// Pure C11 engine for D-ARK -25th COLOR EVOLUTION- (Takato Matsuda Ver.)
// Faithful to Bandai D-Ark 25th Color Evolution mechanics:
// - Circular LCD home screen with auto-walk countdown (+ manual step boost & pause)
// - 7 authentic menus: MAP, CARD, DIGIMON, TRAINING, SEARCH, RECOVER, SETTING
// - 5-HP Attack Clash battles (MASH & FOLLOW rules), Card Slash, Bond Memory, Friend Support
// - Camp (Eat / Play / Sleep / Close-up) & Brightness / Volume / Auto-Walk settings
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define DARK_AREA_COUNT         5
#define DARK_ROUNDS_PER_AREA    2
#define DARK_MAX_HAND_CARDS     3
#define DARK_MAX_TRAIN_PTS      90
#define DARK_SEARCH_COST        10
#define DARK_BATTLE_MAX_HP      5
#define DARK_BOND_PER_STAGE     5
#define DARK_SAVE_BLOB_SIZE     96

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
    DARK_CARD_HIGH_SPEED,      // +1 clash bonus & +1 DMG
    DARK_CARD_POWER_PLUGIN,    // +2 DMG on clash win
    DARK_CARD_HYPER_WING,      // Evade 1 enemy hit
    DARK_CARD_WHITE_WINGS,     // Restore +2 HP in battle
    DARK_CARD_KING_DEVICE,     // +2 clash bonus & +2 DMG
    DARK_CARD_SUPER_EVO_S,     // Evolve +1 stage for this battle
    DARK_CARD_BLUE_CARD,       // Matrix Evolution (WarGrowlmon / Dukemon)
    DARK_CARD_RED_CARD,        // Dukemon: Crimson Mode (instant massive power!)
    DARK_CARD_COUNT,
} dark_card_t;

typedef enum {
    DARK_MENU_MAP = 0,
    DARK_MENU_CARD,
    DARK_MENU_DIGIMON,
    DARK_MENU_TRAINING,
    DARK_MENU_SEARCH,
    DARK_MENU_RECOVER,
    DARK_MENU_SETTING,
    DARK_MENU_COUNT,
} dark_menu_t;

typedef enum {
    DARK_RULE_MASH = 0,        // Mash OK repeatedly in 2s
    DARK_RULE_FOLLOW,          // Follow 4-step UP/DOWN/OK arrow sequence in 2s
} dark_battle_rule_t;

typedef enum {
    DARK_CAMP_EAT = 0,
    DARK_CAMP_PLAY,
    DARK_CAMP_SLEEP,
    DARK_CAMP_CLOSEUP,
    DARK_CAMP_COUNT,
} dark_camp_mode_t;

typedef enum {
    DARK_SCREEN_HOME = 0,
    DARK_SCREEN_MENU,
    DARK_SCREEN_ENCOUNTER,     // Flashing alert when steps reach 0
    DARK_SCREEN_MAP,
    DARK_SCREEN_CARD_LIST,
    DARK_SCREEN_CARD_SLASH,    // Full-circle neon SLASH!! animation
    DARK_SCREEN_DIGIMON,       // Partner evo list, Bond memory, Friend support
    DARK_SCREEN_TRAINING,      // Practice clash mini-game (+10 pts)
    DARK_SCREEN_TRAIN_RESULT,
    DARK_SCREEN_SEARCH,        // Spend 10 pts for Card / Flag / Wild Battle
    DARK_SCREEN_RECOVER,       // Heal injury animation
    DARK_SCREEN_CAMP,          // Eat / Play / Sleep / Close-up
    DARK_SCREEN_SETTING,       // Brightness, Volume, Auto-Walk, Reset
    DARK_SCREEN_RESET_CONFIRM,
    DARK_SCREEN_BATTLE_RULE,   // Show MASH or FOLLOW rule
    DARK_SCREEN_BATTLE_EVO,    // Choose partner evolution stage
    DARK_SCREEN_BATTLE_CARD,   // Choose held card to slash or skip
    DARK_SCREEN_BATTLE_CLASH,  // 2s dual energy beam clash (5 HP each)
    DARK_SCREEN_BATTLE_HIT,    // Impact + Friend/Tamer support flash
    DARK_SCREEN_BATTLE_RESULT,
    DARK_SCREEN_EVO_UNLOCK,    // New evolution unlocked celebration!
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
    DARK_SFX_STEP,
    DARK_SFX_ALERT,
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
    uint8_t power;             // Base clash power (1..10)
    uint8_t dmg;               // Damage per clash win (1..5)
} dark_form_info_t;

typedef struct {
    const char *name;
    const char *area_name;
    uint8_t power;
    uint16_t area_steps;
    dark_card_t unlock_card;
} dark_enemy_info_t;

typedef struct {
    const char *name;
    const char *short_code;
    const char *effect_desc;
} dark_card_info_t;

typedef struct {
    // Persistent Adventure & Partner State
    dark_form_t partner_form;        // Current display form on Home (highest or chosen)
    dark_form_t battle_form;         // Active form during current battle
    uint16_t unlocked_forms_mask;    // Bitmask of unlocked partner forms
    uint16_t unlocked_cards_mask;    // Bitmask of discovered cards in collection
    uint16_t cleared_rounds_mask;    // 10 bits: area*2 + round
    uint16_t unlocked_friends_mask;  // Defeated enemies available as support
    int8_t support_friend;           // -1 = none, or dark_enemy_t index
    uint8_t bond_memory;             // 0..DARK_BOND_PER_STAGE (5 fills -> unlock next evo)
    uint8_t train_points;            // 0..DARK_MAX_TRAIN_PTS (10 per Search)
    uint8_t current_area;            // 0..4
    uint8_t current_round;           // 0..1 (0 = Wild/Event, 1 = Boss)
    uint8_t highest_area;            // 0..4
    uint16_t steps_remaining;        // Steps left in current round
    uint32_t total_steps;            // Lifetime steps
    dark_card_t hand_cards[DARK_MAX_HAND_CARDS]; // Up to 3 active cards
    bool has_tamers_flag;            // Reduces next round steps to 0!
    bool injured;                    // True after defeat; blocks Camp/Map until Recover
    uint16_t battles_total;
    uint16_t battles_won;

    // User Settings (persisted!)
    uint8_t brightness_level;        // 0..3 -> 25, 50, 75, 100%
    uint8_t volume_level;            // 0..4 -> 0 (mute), 25, 50, 75, 100%
    bool auto_walk_enabled;          // True = auto step countdown on Home; False = paused

    // Transient UI & Animation State
    dark_screen_t screen;
    uint8_t menu_cursor;
    uint8_t sub_cursor;
    uint8_t anim_tick;
    uint8_t anim_timer;
    uint8_t auto_walk_accum;         // Accumulates 100ms ticks for smooth auto-walk
    int8_t pet_x;
    int8_t pet_dir;
    bool state_dirty;
    bool settings_dirty;

    // Camp state
    dark_camp_mode_t camp_mode;

    // Search result
    uint8_t search_outcome;          // 0=card, 1=flag, 2=wild battle
    dark_card_t search_card;

    // Card Slash state
    dark_card_t slashed_card;
    bool slash_in_battle;
    uint8_t battle_clash_bonus;
    uint8_t battle_dmg_bonus;
    bool battle_evade_ready;

    // Battle state (authentic 5 HP)
    dark_enemy_t enemy;
    bool is_boss_battle;
    uint8_t player_hp;               // 0..5
    uint8_t enemy_hp;                // 0..5
    dark_battle_rule_t battle_rule;
    uint8_t follow_seq[4];           // 0=UP, 1=DOWN, 2=OK
    uint8_t follow_pos;              // 0..4 matched
    uint8_t clash_score;             // 0..100 player push power
    uint8_t clash_ticks;             // 20 ticks = 2.0s
    bool last_clash_won;
    bool support_triggered;
    bool battle_won;

    // Training state
    uint8_t train_score;
    uint8_t train_ticks;
    bool train_passed;

    // Evolution unlock celebration
    dark_form_t unlocked_evo_form;

    // Deterministic PRNG & SFX
    uint32_t rng_state;
    dark_sfx_t pending_sfx;
} dark_model_t;

const dark_form_info_t *dark_form_info(dark_form_t form);
const dark_enemy_info_t *dark_enemy_info(dark_enemy_t enemy);
const dark_card_info_t *dark_card_info(dark_card_t card);
const char *dark_menu_label(dark_menu_t menu);
const char *dark_area_name(uint8_t area);

uint8_t dark_brightness_pct(uint8_t level);
uint8_t dark_volume_pct(uint8_t level);
uint8_t dark_hand_count(const dark_model_t *m);
uint8_t dark_win_rate(const dark_model_t *m);

void dark_init(dark_model_t *m, uint32_t seed);
void dark_reset(dark_model_t *m);
void dark_tick(dark_model_t *m, uint32_t dt_ms);
void dark_handle_input(dark_model_t *m, dark_input_t input);

dark_sfx_t dark_take_sfx(dark_model_t *m);
bool dark_take_dirty(dark_model_t *m);
bool dark_take_settings_dirty(dark_model_t *m);

size_t dark_serialize(const dark_model_t *m, uint8_t *out, size_t out_cap);
bool dark_deserialize(dark_model_t *m, const uint8_t *in, size_t in_len);

#ifdef __cplusplus
}
#endif
