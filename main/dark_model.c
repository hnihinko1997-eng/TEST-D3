// main/dark_model.c
// Pure C11 engine for D-ARK -25th COLOR EVOLUTION- (Takato Matsuda Ver.)
#include "dark_model.h"

#include <string.h>

#define DARK_SAVE_MAGIC     0x4441524BU /* "DARK" */
#define DARK_SAVE_VERSION   2U

#define AUTO_WALK_TICKS     12U /* 1.2s per automatic step on Home */
#define MANUAL_STEP_BOOST   5U  /* +5 steps per UP tap on Home */
#define CLASH_TICKS         20U /* 2.0s attack clash window */
#define TRAIN_TICKS         22U /* 2.2s training window */

static const dark_form_info_t k_forms[DARK_FORM_COUNT] = {
    [DARK_FORM_GUILMON]     = { "GUILMON",     "ROOKIE",    "PYRO SPHERE",    2, 2 },
    [DARK_FORM_GROWLMON]    = { "GROWLMON",    "CHAMPION",  "EXHAUST FLAME",  4, 2 },
    [DARK_FORM_WARGROWLMON] = { "WARGROWLMON", "ULTIMATE",  "ATOMIC BLASTER", 6, 3 },
    [DARK_FORM_DUKEMON]     = { "DUKEMON",     "MEGA",      "ROYAL SABER",    8, 3 },
    [DARK_FORM_DUKEMON_CM]  = { "DUKEMON CM",  "CRIMSON",   "QUO VADIS",     10, 5 },
    [DARK_FORM_MEGIDRAMON]  = { "MEGIDRAMON",  "DARK MEGA", "MEGIDDO FLAME",  9, 4 },
};

static const dark_enemy_info_t k_enemies[DARK_ENEMY_COUNT] = {
    [DARK_ENEMY_IMPMON]         = { "IMPMON",        "SHINJUKU PARK",  2, 30, DARK_CARD_HYPER_WING },
    [DARK_ENEMY_DEVIMON]        = { "ICE DEVIMON",   "HYPNOS TOWER",   4, 40, DARK_CARD_WHITE_WINGS },
    [DARK_ENEMY_BEELZEMON]      = { "BEELZEMON",     "DIGITAL DESERT", 6, 50, DARK_CARD_SUPER_EVO_S },
    [DARK_ENEMY_DREAPER_ADR]    = { "D-REAPER ADR",  "SOVEREIGN ZONE", 7, 60, DARK_CARD_KING_DEVICE },
    [DARK_ENEMY_MOTHER_DREAPER] = { "MOTHER REAPER", "D-REAPER VOID",  9, 75, DARK_CARD_RED_CARD },
};

static const dark_card_info_t k_cards[DARK_CARD_COUNT] = {
    [DARK_CARD_NONE]         = { "NONE",          "---", "NO CARD" },
    [DARK_CARD_HIGH_SPEED]   = { "HIGH-SPEED B",  "SPD", "+1 CLASH & +1 DMG" },
    [DARK_CARD_POWER_PLUGIN] = { "POWER PLUG-IN", "PWR", "+2 ATTACK DAMAGE" },
    [DARK_CARD_HYPER_WING]   = { "HYPER WING",    "WNG", "EVADE 1 ENEMY HIT" },
    [DARK_CARD_WHITE_WINGS]  = { "WHITE WINGS",   "HEL", "RESTORE +2 HP" },
    [DARK_CARD_KING_DEVICE]  = { "KING DEVICE",   "KNG", "+2 CLASH & +2 DMG" },
    [DARK_CARD_SUPER_EVO_S]  = { "SUPER EVO S",   "EVO", "EVOLVE +1 STAGE" },
    [DARK_CARD_BLUE_CARD]    = { "BLUE CARD",     "BLU", "MATRIX EVOLUTION!" },
    [DARK_CARD_RED_CARD]     = { "RED CARD",      "RED", "CRIMSON MODE!" },
};

static const char *k_menu_labels[DARK_MENU_COUNT] = {
    "MAP",
    "CARD",
    "DIGIMON",
    "TRAINING",
    "SEARCH",
    "RECOVER",
    "SETTING",
};

static const uint8_t k_bright_pct[4] = { 25, 50, 75, 100 };
static const uint8_t k_vol_pct[5] = { 0, 25, 50, 75, 100 };

static uint32_t next_rand(dark_model_t *m) {
    uint32_t x = m->rng_state;
    if (x == 0U) x = 0x51A7F00DU;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    m->rng_state = x;
    return x;
}

static void emit_sfx(dark_model_t *m, dark_sfx_t sfx) {
    if (m->volume_level > 0U && sfx != DARK_SFX_NONE) {
        m->pending_sfx = sfx;
    }
}

static uint32_t crc32_bytes(const uint8_t *data, size_t len) {
    uint32_t crc = 0xFFFFFFFFU;
    for (size_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (int b = 0; b < 8; b++) {
            crc = (crc >> 1) ^ (0xEDB88320U & (uint32_t)-(int32_t)(crc & 1U));
        }
    }
    return ~crc;
}

static void write_u16_le(uint8_t *dst, uint16_t v) {
    dst[0] = (uint8_t)(v & 0xFFU);
    dst[1] = (uint8_t)((v >> 8) & 0xFFU);
}

static void write_u32_le(uint8_t *dst, uint32_t v) {
    dst[0] = (uint8_t)(v & 0xFFU);
    dst[1] = (uint8_t)((v >> 8) & 0xFFU);
    dst[2] = (uint8_t)((v >> 16) & 0xFFU);
    dst[3] = (uint8_t)((v >> 24) & 0xFFU);
}

static uint16_t read_u16_le(const uint8_t *src) {
    return (uint16_t)((uint16_t)src[0] | ((uint16_t)src[1] << 8));
}

static uint32_t read_u32_le(const uint8_t *src) {
    return (uint32_t)src[0] |
           ((uint32_t)src[1] << 8) |
           ((uint32_t)src[2] << 16) |
           ((uint32_t)src[3] << 24);
}

const dark_form_info_t *dark_form_info(dark_form_t form) {
    if ((unsigned)form >= DARK_FORM_COUNT) return &k_forms[DARK_FORM_GUILMON];
    return &k_forms[form];
}

const dark_enemy_info_t *dark_enemy_info(dark_enemy_t enemy) {
    if ((unsigned)enemy >= DARK_ENEMY_COUNT) return &k_enemies[DARK_ENEMY_IMPMON];
    return &k_enemies[enemy];
}

const dark_card_info_t *dark_card_info(dark_card_t card) {
    if ((unsigned)card >= DARK_CARD_COUNT) return &k_cards[DARK_CARD_NONE];
    return &k_cards[card];
}

const char *dark_menu_label(dark_menu_t menu) {
    if ((unsigned)menu >= DARK_MENU_COUNT) return "";
    return k_menu_labels[menu];
}

const char *dark_area_name(uint8_t area) {
    if (area >= DARK_ENEMY_COUNT) area = 0;
    return k_enemies[area].area_name;
}

uint8_t dark_brightness_pct(uint8_t level) {
    if (level >= 4U) level = 3U;
    return k_bright_pct[level];
}

uint8_t dark_volume_pct(uint8_t level) {
    if (level >= 5U) level = 4U;
    return k_vol_pct[level];
}

uint8_t dark_hand_count(const dark_model_t *m) {
    if (!m) return 0U;
    uint8_t n = 0;
    for (int i = 0; i < DARK_MAX_HAND_CARDS; i++) {
        if (m->hand_cards[i] != DARK_CARD_NONE) n++;
    }
    return n;
}

uint8_t dark_win_rate(const dark_model_t *m) {
    if (!m || m->battles_total == 0U) return 0U;
    return (uint8_t)((m->battles_won * 100U) / m->battles_total);
}

static void add_card_to_hand(dark_model_t *m, dark_card_t card) {
    if ((unsigned)card <= DARK_CARD_NONE || (unsigned)card >= DARK_CARD_COUNT) return;
    m->unlocked_cards_mask |= (uint16_t)(1U << card);
    for (int i = 0; i < DARK_MAX_HAND_CARDS; i++) {
        if (m->hand_cards[i] == DARK_CARD_NONE) {
            m->hand_cards[i] = card;
            return;
        }
    }
    // Hand full (3 cards): replace oldest slot 0, shift left
    m->hand_cards[0] = m->hand_cards[1];
    m->hand_cards[1] = m->hand_cards[2];
    m->hand_cards[2] = card;
}

static void remove_hand_slot(dark_model_t *m, uint8_t slot) {
    if (slot >= DARK_MAX_HAND_CARDS) return;
    for (int i = slot; i < DARK_MAX_HAND_CARDS - 1; i++) {
        m->hand_cards[i] = m->hand_cards[i + 1];
    }
    m->hand_cards[DARK_MAX_HAND_CARDS - 1] = DARK_CARD_NONE;
}

static uint16_t round_step_goal(uint8_t area, uint8_t round) {
    const dark_enemy_info_t *ei = dark_enemy_info((dark_enemy_t)area);
    return (round == 0U) ? (uint16_t)(ei->area_steps / 2U) : ei->area_steps;
}

static void setup_area_round(dark_model_t *m, uint8_t area, uint8_t round) {
    if (area >= DARK_AREA_COUNT) area = 0U;
    if (round >= DARK_ROUNDS_PER_AREA) round = 0U;
    m->current_area = area;
    m->current_round = round;
    if (m->has_tamers_flag) {
        m->has_tamers_flag = false;
        m->steps_remaining = 0U;
    } else {
        m->steps_remaining = round_step_goal(area, round);
    }
    m->state_dirty = true;
}

void dark_reset(dark_model_t *m) {
    uint8_t bright = m->brightness_level;
    uint8_t vol = m->volume_level;
    bool auto_w = m->auto_walk_enabled;
    uint32_t rng = m->rng_state;

    memset(m, 0, sizeof(*m));
    m->partner_form = DARK_FORM_GUILMON;
    m->battle_form = DARK_FORM_GUILMON;
    m->unlocked_forms_mask = (uint16_t)(1U << DARK_FORM_GUILMON);
    m->support_friend = -1;

    // Starter 3-card Tamers hand!
    add_card_to_hand(m, DARK_CARD_HIGH_SPEED);
    add_card_to_hand(m, DARK_CARD_POWER_PLUGIN);
    add_card_to_hand(m, DARK_CARD_BLUE_CARD);

    m->brightness_level = (bright < 4U) ? bright : 3U;
    m->volume_level = (vol < 5U) ? vol : 3U;
    m->auto_walk_enabled = auto_w;

    m->rng_state = rng ? rng : 0x7A4A7025U;
    m->screen = DARK_SCREEN_HOME;
    m->pet_dir = 1;
    setup_area_round(m, 0, 0);
    m->state_dirty = true;
    m->settings_dirty = true;
}

void dark_init(dark_model_t *m, uint32_t seed) {
    memset(m, 0, sizeof(*m));
    m->brightness_level = 3U; // 100%
    m->volume_level = 3U;     // 75%
    m->auto_walk_enabled = true;
    m->rng_state = seed ? seed : 0x25252001U;
    dark_reset(m);
    m->state_dirty = false;
}

static void gen_follow_sequence(dark_model_t *m) {
    for (int i = 0; i < 4; i++) {
        m->follow_seq[i] = (uint8_t)(next_rand(m) % 3U); // 0=UP, 1=DOWN, 2=OK
    }
    m->follow_pos = 0;
}

static void prepare_clash_round(dark_model_t *m) {
    m->clash_score = 30U;
    m->clash_ticks = CLASH_TICKS;
    if (m->battle_rule == DARK_RULE_FOLLOW) {
        gen_follow_sequence(m);
    }
    m->screen = DARK_SCREEN_BATTLE_CLASH;
}

static void start_battle(dark_model_t *m, dark_enemy_t enemy, bool is_boss) {
    m->enemy = enemy;
    m->is_boss_battle = is_boss;
    m->player_hp = DARK_BATTLE_MAX_HP;
    m->enemy_hp = DARK_BATTLE_MAX_HP;
    m->battle_form = m->partner_form;
    m->slashed_card = DARK_CARD_NONE;
    m->battle_clash_bonus = 0;
    m->battle_dmg_bonus = 0;
    m->battle_evade_ready = false;
    m->support_triggered = false;
    m->battle_won = false;
    m->battle_rule = (next_rand(m) & 1U) ? DARK_RULE_FOLLOW : DARK_RULE_MASH;
    m->sub_cursor = 0;
    m->screen = DARK_SCREEN_BATTLE_RULE;
    emit_sfx(m, DARK_SFX_ALERT);
}

static void trigger_encounter(dark_model_t *m) {
    m->enemy = (dark_enemy_t)m->current_area;
    m->is_boss_battle = (m->current_round == 1U);
    m->screen = DARK_SCREEN_ENCOUNTER;
    m->anim_timer = 0;
    emit_sfx(m, DARK_SFX_ALERT);
}

static void advance_steps(dark_model_t *m, uint16_t delta, bool play_blip) {
    if (m->injured || m->screen != DARK_SCREEN_HOME) return;
    if (delta == 0U) return;
    m->total_steps += delta;
    if (m->steps_remaining <= delta) {
        m->steps_remaining = 0U;
        m->state_dirty = true;
        trigger_encounter(m);
    } else {
        m->steps_remaining = (uint16_t)(m->steps_remaining - delta);
        if (play_blip) emit_sfx(m, DARK_SFX_STEP);
    }
}

static void apply_battle_card(dark_model_t *m, uint8_t hand_slot) {
    dark_card_t c = m->hand_cards[hand_slot];
    if (c == DARK_CARD_NONE) return;
    remove_hand_slot(m, hand_slot);
    m->slashed_card = c;
    m->slash_in_battle = true;

    switch (c) {
        case DARK_CARD_HIGH_SPEED:
            m->battle_clash_bonus += 12U;
            m->battle_dmg_bonus += 1U;
            break;
        case DARK_CARD_POWER_PLUGIN:
            m->battle_dmg_bonus += 2U;
            break;
        case DARK_CARD_HYPER_WING:
            m->battle_evade_ready = true;
            break;
        case DARK_CARD_WHITE_WINGS:
            m->player_hp = (uint8_t)((m->player_hp + 2U <= DARK_BATTLE_MAX_HP)
                                     ? (m->player_hp + 2U) : DARK_BATTLE_MAX_HP);
            break;
        case DARK_CARD_KING_DEVICE:
            m->battle_clash_bonus += 20U;
            m->battle_dmg_bonus += 2U;
            break;
        case DARK_CARD_SUPER_EVO_S:
            if (m->battle_form < DARK_FORM_DUKEMON) {
                m->battle_form = (dark_form_t)(m->battle_form + 1);
                m->unlocked_forms_mask |= (uint16_t)(1U << m->battle_form);
            }
            break;
        case DARK_CARD_BLUE_CARD:
            if (m->battle_form < DARK_FORM_WARGROWLMON) {
                m->battle_form = DARK_FORM_WARGROWLMON;
            } else {
                m->battle_form = DARK_FORM_DUKEMON;
            }
            m->unlocked_forms_mask |= (uint16_t)(1U << m->battle_form);
            break;
        case DARK_CARD_RED_CARD:
            m->battle_form = DARK_FORM_DUKEMON_CM;
            m->unlocked_forms_mask |= (uint16_t)(1U << DARK_FORM_DUKEMON_CM);
            break;
        default:
            break;
    }

    m->screen = DARK_SCREEN_CARD_SLASH;
    m->anim_timer = 16; // 1.6s full-circle SLASH!! animation
    m->state_dirty = true;
    emit_sfx(m, (c >= DARK_CARD_SUPER_EVO_S) ? DARK_SFX_EVO_MATRIX : DARK_SFX_CARD_SLASH);
}

static bool try_unlock_next_bond_evo(dark_model_t *m) {
    m->bond_memory++;
    if (m->bond_memory < DARK_BOND_PER_STAGE) return false;
    m->bond_memory = 0U;

    dark_form_t next = DARK_FORM_COUNT;
    if ((m->unlocked_forms_mask & (1U << DARK_FORM_GROWLMON)) == 0U) {
        next = DARK_FORM_GROWLMON;
    } else if ((m->unlocked_forms_mask & (1U << DARK_FORM_WARGROWLMON)) == 0U) {
        next = DARK_FORM_WARGROWLMON;
    } else if ((m->unlocked_forms_mask & (1U << DARK_FORM_DUKEMON)) == 0U) {
        next = DARK_FORM_DUKEMON;
    } else if ((m->unlocked_forms_mask & (1U << DARK_FORM_MEGIDRAMON)) == 0U) {
        next = DARK_FORM_MEGIDRAMON;
    } else if ((m->unlocked_forms_mask & (1U << DARK_FORM_DUKEMON_CM)) == 0U) {
        next = DARK_FORM_DUKEMON_CM;
    }

    if (next < DARK_FORM_COUNT) {
        m->unlocked_forms_mask |= (uint16_t)(1U << next);
        m->unlocked_evo_form = next;
        return true;
    }
    return false;
}

static void resolve_clash(dark_model_t *m) {
    const dark_form_info_t *fi = dark_form_info(m->battle_form);
    const dark_enemy_info_t *ei = dark_enemy_info(m->enemy);

    uint32_t p_total = (uint32_t)m->clash_score + (uint32_t)fi->power * 6U + m->battle_clash_bonus;
    uint32_t e_total = 42U + (uint32_t)ei->power * 7U + (next_rand(m) % 16U);

    m->last_clash_won = (p_total >= e_total);
    m->support_triggered = false;

    if (m->last_clash_won) {
        uint8_t dmg = (uint8_t)(fi->dmg + m->battle_dmg_bonus);
        // Friend support (50% chance +1 DMG) or Tamer support (20% chance +2 DMG)
        uint32_t sroll = next_rand(m) % 100U;
        if (m->support_friend >= 0 && sroll < 50U) {
            dmg = (uint8_t)(dmg + 1U);
            m->support_triggered = true;
        } else if (sroll < 20U) {
            dmg = (uint8_t)(dmg + 2U);
            m->support_triggered = true;
        }
        m->enemy_hp = (m->enemy_hp > dmg) ? (uint8_t)(m->enemy_hp - dmg) : 0U;
        emit_sfx(m, DARK_SFX_HIT);
    } else {
        if (m->battle_evade_ready) {
            m->battle_evade_ready = false;
            emit_sfx(m, DARK_SFX_MISS);
        } else {
            uint8_t edmg = (ei->power >= 7U) ? 2U : 1U;
            m->player_hp = (m->player_hp > edmg) ? (uint8_t)(m->player_hp - edmg) : 0U;
            emit_sfx(m, DARK_SFX_HIT);
        }
    }

    m->screen = DARK_SCREEN_BATTLE_HIT;
    m->anim_timer = 12;
}

static void finish_battle(dark_model_t *m) {
    m->battles_total++;
    m->battle_won = (m->enemy_hp == 0U);

    if (m->battle_won) {
        m->battles_won++;
        // Unlock defeated enemy as Friend support
        m->unlocked_friends_mask |= (uint16_t)(1U << m->enemy);
        if (m->support_friend < 0) m->support_friend = (int8_t)m->enemy;

        // Mark round cleared & advance progression
        uint8_t bit = (uint8_t)(m->current_area * DARK_ROUNDS_PER_AREA + m->current_round);
        m->cleared_rounds_mask |= (uint16_t)(1U << bit);

        const dark_enemy_info_t *ei = dark_enemy_info(m->enemy);
        if (m->is_boss_battle) {
            add_card_to_hand(m, ei->unlock_card);
            if (m->current_area == m->highest_area && m->highest_area + 1U < DARK_AREA_COUNT) {
                m->highest_area++;
            }
            setup_area_round(m, m->highest_area, 0U);
        } else {
            setup_area_round(m, m->current_area, 1U);
        }

        emit_sfx(m, DARK_SFX_WIN);
        if (try_unlock_next_bond_evo(m)) {
            m->screen = DARK_SCREEN_EVO_UNLOCK;
            m->anim_timer = 26;
            emit_sfx(m, DARK_SFX_EVO_MATRIX);
        } else {
            m->screen = DARK_SCREEN_BATTLE_RESULT;
            m->anim_timer = 24;
        }
    } else {
        m->injured = true;
        // Official rule: after recovering, need half the original steps
        m->steps_remaining = (uint16_t)(round_step_goal(m->current_area, m->current_round) / 2U);
        if (m->steps_remaining < 5U) m->steps_remaining = 5U;
        emit_sfx(m, DARK_SFX_LOSE);
        m->screen = DARK_SCREEN_BATTLE_RESULT;
        m->anim_timer = 24;
    }
    m->state_dirty = true;
}

static uint8_t count_unlocked_forms(const dark_model_t *m) {
    uint8_t c = 0;
    for (int i = 0; i < DARK_FORM_COUNT; i++) {
        if (m->unlocked_forms_mask & (1U << i)) c++;
    }
    return c;
}

static dark_form_t nth_unlocked_form(const dark_model_t *m, uint8_t idx) {
    uint8_t c = 0;
    for (int i = 0; i < DARK_FORM_COUNT; i++) {
        if (m->unlocked_forms_mask & (1U << i)) {
            if (c == idx) return (dark_form_t)i;
            c++;
        }
    }
    return DARK_FORM_GUILMON;
}

static uint8_t count_unlocked_cards(const dark_model_t *m) {
    uint8_t c = 0;
    for (int i = 1; i < DARK_CARD_COUNT; i++) {
        if (m->unlocked_cards_mask & (1U << i)) c++;
    }
    return c;
}

static dark_card_t nth_unlocked_card(const dark_model_t *m, uint8_t idx) {
    uint8_t c = 0;
    for (int i = 1; i < DARK_CARD_COUNT; i++) {
        if (m->unlocked_cards_mask & (1U << i)) {
            if (c == idx) return (dark_card_t)i;
            c++;
        }
    }
    return DARK_CARD_NONE;
}

void dark_tick(dark_model_t *m, uint32_t dt_ms) {
    if (!m || dt_ms == 0U) return;
    uint32_t steps = dt_ms / 100U;
    if (steps == 0U) steps = 1U;

    for (uint32_t s = 0; s < steps; s++) {
        m->anim_tick++;

        if (m->screen == DARK_SCREEN_HOME) {
            // Walk animation inside circular LCD
            if ((m->anim_tick % 4U) == 0U && !m->injured) {
                m->pet_x = (int8_t)(m->pet_x + m->pet_dir * 4);
                if (m->pet_x >= 24) { m->pet_x = 24; m->pet_dir = -1; }
                else if (m->pet_x <= -24) { m->pet_x = -24; m->pet_dir = 1; }
            }
            // Automatic slow step countdown when enabled & not paused
            if (m->auto_walk_enabled && !m->injured) {
                m->auto_walk_accum++;
                if (m->auto_walk_accum >= AUTO_WALK_TICKS) {
                    m->auto_walk_accum = 0U;
                    advance_steps(m, 1U, false);
                }
            }
        }

        switch (m->screen) {
            case DARK_SCREEN_CARD_SLASH:
                if (m->anim_timer > 0U && --m->anim_timer == 0U) {
                    if (m->slash_in_battle) {
                        prepare_clash_round(m);
                    } else {
                        m->screen = DARK_SCREEN_CARD_LIST;
                    }
                }
                break;

            case DARK_SCREEN_BATTLE_CLASH:
                if (m->clash_ticks > 0U) {
                    m->clash_ticks--;
                    if (m->clash_score > 10U && (m->clash_ticks % 3U) == 0U) {
                        m->clash_score--;
                    }
                }
                if (m->clash_ticks == 0U) {
                    resolve_clash(m);
                }
                break;

            case DARK_SCREEN_BATTLE_HIT:
                if (m->anim_timer > 0U && --m->anim_timer == 0U) {
                    if (m->enemy_hp == 0U || m->player_hp == 0U) {
                        finish_battle(m);
                    } else {
                        prepare_clash_round(m);
                    }
                }
                break;

            case DARK_SCREEN_TRAINING:
                if (m->train_ticks > 0U) {
                    m->train_ticks--;
                }
                if (m->train_ticks == 0U) {
                    m->train_passed = (m->train_score >= 60U);
                    if (m->train_passed) {
                        m->train_points = (uint8_t)((m->train_points + 10U <= DARK_MAX_TRAIN_PTS)
                                                    ? (m->train_points + 10U) : DARK_MAX_TRAIN_PTS);
                        emit_sfx(m, DARK_SFX_WIN);
                    } else {
                        emit_sfx(m, DARK_SFX_LOSE);
                    }
                    m->state_dirty = true;
                    m->screen = DARK_SCREEN_TRAIN_RESULT;
                    m->anim_timer = 20;
                }
                break;

            case DARK_SCREEN_BATTLE_RESULT:
            case DARK_SCREEN_EVO_UNLOCK:
            case DARK_SCREEN_TRAIN_RESULT:
            case DARK_SCREEN_RECOVER:
                if (m->anim_timer > 0U && --m->anim_timer == 0U) {
                    m->screen = DARK_SCREEN_HOME;
                }
                break;

            default:
                break;
        }
    }
}

void dark_handle_input(dark_model_t *m, dark_input_t input) {
    if (!m) return;

    if (input == DARK_INPUT_OK_LONG) {
        if (m->screen == DARK_SCREEN_HOME) {
            m->screen = DARK_SCREEN_SETTING;
            m->sub_cursor = 0;
            emit_sfx(m, DARK_SFX_CONFIRM);
        } else {
            m->screen = DARK_SCREEN_HOME;
            emit_sfx(m, DARK_SFX_CANCEL);
        }
        return;
    }

    switch (m->screen) {
        case DARK_SCREEN_HOME:
            if (input == DARK_INPUT_UP) {
                // Manual step boost! Accelerate walking right on Home
                if (!m->injured) {
                    advance_steps(m, MANUAL_STEP_BOOST, true);
                } else {
                    emit_sfx(m, DARK_SFX_CANCEL);
                }
            } else if (input == DARK_INPUT_OK) {
                if (!m->injured) {
                    m->camp_mode = DARK_CAMP_EAT;
                    m->screen = DARK_SCREEN_CAMP;
                    emit_sfx(m, DARK_SFX_BREAD);
                } else {
                    // Injured: jump straight to Recover prompt
                    m->menu_cursor = DARK_MENU_RECOVER;
                    m->screen = DARK_SCREEN_MENU;
                    emit_sfx(m, DARK_SFX_CANCEL);
                }
            } else if (input == DARK_INPUT_DOWN) {
                m->screen = DARK_SCREEN_MENU;
                emit_sfx(m, DARK_SFX_CURSOR);
            }
            break;

        case DARK_SCREEN_ENCOUNTER:
            if (input == DARK_INPUT_OK) {
                start_battle(m, m->enemy, m->is_boss_battle);
            } else if (input == DARK_INPUT_DOWN) {
                // Snooze encounter: push back 10 steps
                m->steps_remaining = 10U;
                m->screen = DARK_SCREEN_HOME;
                emit_sfx(m, DARK_SFX_CANCEL);
            }
            break;

        case DARK_SCREEN_MENU:
            if (input == DARK_INPUT_UP) {
                m->menu_cursor = (uint8_t)((m->menu_cursor + DARK_MENU_COUNT - 1U) % DARK_MENU_COUNT);
                emit_sfx(m, DARK_SFX_CURSOR);
            } else if (input == DARK_INPUT_DOWN) {
                m->menu_cursor = (uint8_t)((m->menu_cursor + 1U) % DARK_MENU_COUNT);
                emit_sfx(m, DARK_SFX_CURSOR);
            } else if (input == DARK_INPUT_OK) {
                m->sub_cursor = 0;
                switch ((dark_menu_t)m->menu_cursor) {
                    case DARK_MENU_MAP:
                        if (m->injured) { emit_sfx(m, DARK_SFX_CANCEL); }
                        else { m->screen = DARK_SCREEN_MAP; emit_sfx(m, DARK_SFX_CONFIRM); }
                        break;
                    case DARK_MENU_CARD:
                        m->screen = DARK_SCREEN_CARD_LIST;
                        emit_sfx(m, DARK_SFX_CONFIRM);
                        break;
                    case DARK_MENU_DIGIMON:
                        m->screen = DARK_SCREEN_DIGIMON;
                        emit_sfx(m, DARK_SFX_CONFIRM);
                        break;
                    case DARK_MENU_TRAINING:
                        if (m->injured || m->train_points >= DARK_MAX_TRAIN_PTS) {
                            emit_sfx(m, DARK_SFX_CANCEL);
                        } else {
                            m->train_score = 20U;
                            m->train_ticks = TRAIN_TICKS;
                            m->train_passed = false;
                            m->screen = DARK_SCREEN_TRAINING;
                            emit_sfx(m, DARK_SFX_CONFIRM);
                        }
                        break;
                    case DARK_MENU_SEARCH:
                        m->search_card = DARK_CARD_NONE;
                        m->search_outcome = 0;
                        m->screen = DARK_SCREEN_SEARCH;
                        emit_sfx(m, DARK_SFX_CONFIRM);
                        break;
                    case DARK_MENU_RECOVER:
                        if (m->injured) {
                            m->injured = false;
                            m->state_dirty = true;
                            m->screen = DARK_SCREEN_RECOVER;
                            m->anim_timer = 16;
                            emit_sfx(m, DARK_SFX_HEAL);
                        } else {
                            emit_sfx(m, DARK_SFX_CANCEL);
                        }
                        break;
                    case DARK_MENU_SETTING:
                        m->screen = DARK_SCREEN_SETTING;
                        emit_sfx(m, DARK_SFX_CONFIRM);
                        break;
                    default:
                        break;
                }
            }
            break;

        case DARK_SCREEN_MAP:
            if (input == DARK_INPUT_UP) {
                uint8_t avail = (uint8_t)(m->highest_area + 1U);
                m->current_area = (uint8_t)((m->current_area + 1U) % avail);
                emit_sfx(m, DARK_SFX_CURSOR);
            } else if (input == DARK_INPUT_DOWN) {
                m->screen = DARK_SCREEN_HOME;
                emit_sfx(m, DARK_SFX_CANCEL);
            } else if (input == DARK_INPUT_OK) {
                setup_area_round(m, m->current_area, m->current_round);
                if (m->steps_remaining == 0U) {
                    trigger_encounter(m);
                } else {
                    m->screen = DARK_SCREEN_HOME;
                    emit_sfx(m, DARK_SFX_CONFIRM);
                }
            }
            break;

        case DARK_SCREEN_CARD_LIST: {
            uint8_t cnt = count_unlocked_cards(m);
            if (input == DARK_INPUT_UP && cnt > 0U) {
                m->sub_cursor = (uint8_t)((m->sub_cursor + 1U) % cnt);
                emit_sfx(m, DARK_SFX_CURSOR);
            } else if (input == DARK_INPUT_DOWN) {
                m->screen = DARK_SCREEN_HOME;
                emit_sfx(m, DARK_SFX_CANCEL);
            } else if (input == DARK_INPUT_OK && cnt > 0U) {
                // Demo Card Slash animation from Card menu (official D-Ark feature!)
                m->slashed_card = nth_unlocked_card(m, m->sub_cursor % cnt);
                m->slash_in_battle = false;
                m->screen = DARK_SCREEN_CARD_SLASH;
                m->anim_timer = 16;
                emit_sfx(m, DARK_SFX_CARD_SLASH);
            }
            break;
        }

        case DARK_SCREEN_DIGIMON: {
            uint8_t cnt = count_unlocked_forms(m);
            if (input == DARK_INPUT_UP && cnt > 0U) {
                m->sub_cursor = (uint8_t)((m->sub_cursor + 1U) % cnt);
                emit_sfx(m, DARK_SFX_CURSOR);
            } else if (input == DARK_INPUT_OK && cnt > 0U) {
                m->partner_form = nth_unlocked_form(m, m->sub_cursor % cnt);
                m->state_dirty = true;
                emit_sfx(m, DARK_SFX_CONFIRM);
            } else if (input == DARK_INPUT_DOWN) {
                m->screen = DARK_SCREEN_HOME;
                emit_sfx(m, DARK_SFX_CANCEL);
            }
            break;
        }

        case DARK_SCREEN_TRAINING:
            if (input == DARK_INPUT_OK || input == DARK_INPUT_UP) {
                m->train_score = (uint8_t)((m->train_score + 10U <= 100U) ? (m->train_score + 10U) : 100U);
                emit_sfx(m, DARK_SFX_CURSOR);
            }
            break;

        case DARK_SCREEN_SEARCH:
            if (input == DARK_INPUT_DOWN) {
                m->screen = DARK_SCREEN_HOME;
                emit_sfx(m, DARK_SFX_CANCEL);
            } else if (input == DARK_INPUT_OK) {
                if (m->train_points < DARK_SEARCH_COST) {
                    emit_sfx(m, DARK_SFX_CANCEL);
                } else {
                    m->train_points = (uint8_t)(m->train_points - DARK_SEARCH_COST);
                    uint32_t r = next_rand(m) % 100U;
                    if (r < 65U) {
                        static const dark_card_t k_pool[] = {
                            DARK_CARD_HIGH_SPEED, DARK_CARD_POWER_PLUGIN,
                            DARK_CARD_HYPER_WING, DARK_CARD_WHITE_WINGS,
                            DARK_CARD_KING_DEVICE, DARK_CARD_SUPER_EVO_S,
                            DARK_CARD_BLUE_CARD, DARK_CARD_RED_CARD,
                        };
                        dark_card_t found = k_pool[next_rand(m) % (sizeof(k_pool) / sizeof(k_pool[0]))];
                        add_card_to_hand(m, found);
                        m->search_card = found;
                        m->search_outcome = 0;
                        emit_sfx(m, DARK_SFX_CARD_FOUND);
                    } else if (r < 85U) {
                        m->has_tamers_flag = true;
                        m->search_outcome = 1;
                        emit_sfx(m, DARK_SFX_CARD_FOUND);
                    } else {
                        m->search_outcome = 2;
                        start_battle(m, (dark_enemy_t)m->current_area, false);
                    }
                    m->state_dirty = true;
                }
            }
            break;

        case DARK_SCREEN_CAMP:
            if (input == DARK_INPUT_OK) {
                m->camp_mode = (dark_camp_mode_t)((m->camp_mode + 1U) % DARK_CAMP_COUNT);
                emit_sfx(m, (m->camp_mode == DARK_CAMP_EAT) ? DARK_SFX_BREAD : DARK_SFX_CURSOR);
            } else if (input == DARK_INPUT_UP) {
                m->camp_mode = DARK_CAMP_CLOSEUP;
                emit_sfx(m, DARK_SFX_CONFIRM);
            } else if (input == DARK_INPUT_DOWN) {
                m->screen = DARK_SCREEN_HOME;
                emit_sfx(m, DARK_SFX_CANCEL);
            }
            break;

        case DARK_SCREEN_SETTING:
            if (input == DARK_INPUT_UP) {
                m->sub_cursor = (uint8_t)((m->sub_cursor + 3U) % 4U);
                emit_sfx(m, DARK_SFX_CURSOR);
            } else if (input == DARK_INPUT_DOWN) {
                m->sub_cursor = (uint8_t)((m->sub_cursor + 1U) % 4U);
                emit_sfx(m, DARK_SFX_CURSOR);
            } else if (input == DARK_INPUT_OK) {
                if (m->sub_cursor == 0U) {
                    // Brightness level: 25 -> 50 -> 75 -> 100 -> 25
                    m->brightness_level = (uint8_t)((m->brightness_level + 1U) % 4U);
                    m->settings_dirty = true;
                    m->state_dirty = true;
                    emit_sfx(m, DARK_SFX_CONFIRM);
                } else if (m->sub_cursor == 1U) {
                    // Volume level: 0 (MUTE) -> 25 -> 50 -> 75 -> 100 -> 0
                    m->volume_level = (uint8_t)((m->volume_level + 1U) % 5U);
                    m->settings_dirty = true;
                    m->state_dirty = true;
                    emit_sfx(m, DARK_SFX_CONFIRM);
                } else if (m->sub_cursor == 2U) {
                    // Auto-walk toggle (ON / PAUSED)
                    m->auto_walk_enabled = !m->auto_walk_enabled;
                    m->auto_walk_accum = 0U;
                    m->state_dirty = true;
                    emit_sfx(m, DARK_SFX_CONFIRM);
                } else {
                    m->screen = DARK_SCREEN_RESET_CONFIRM;
                    m->sub_cursor = 0;
                    emit_sfx(m, DARK_SFX_CURSOR);
                }
            }
            break;

        case DARK_SCREEN_RESET_CONFIRM:
            if (input == DARK_INPUT_UP) {
                m->sub_cursor = (uint8_t)((m->sub_cursor + 1U) % 2U);
                emit_sfx(m, DARK_SFX_CURSOR);
            } else if (input == DARK_INPUT_DOWN) {
                m->screen = DARK_SCREEN_SETTING;
                m->sub_cursor = 3;
                emit_sfx(m, DARK_SFX_CANCEL);
            } else if (input == DARK_INPUT_OK) {
                if (m->sub_cursor == 1U) {
                    dark_reset(m);
                    emit_sfx(m, DARK_SFX_CONFIRM);
                } else {
                    m->screen = DARK_SCREEN_HOME;
                    emit_sfx(m, DARK_SFX_CANCEL);
                }
            }
            break;

        case DARK_SCREEN_BATTLE_RULE:
            if (input == DARK_INPUT_OK) {
                m->sub_cursor = 0;
                m->screen = DARK_SCREEN_BATTLE_EVO;
                emit_sfx(m, DARK_SFX_CONFIRM);
            }
            break;

        case DARK_SCREEN_BATTLE_EVO: {
            uint8_t cnt = count_unlocked_forms(m);
            if (input == DARK_INPUT_UP && cnt > 0U) {
                m->sub_cursor = (uint8_t)((m->sub_cursor + 1U) % cnt);
                emit_sfx(m, DARK_SFX_CURSOR);
            } else if (input == DARK_INPUT_OK && cnt > 0U) {
                m->battle_form = nth_unlocked_form(m, m->sub_cursor % cnt);
                m->sub_cursor = 0;
                m->screen = DARK_SCREEN_BATTLE_CARD;
                emit_sfx(m, DARK_SFX_CONFIRM);
            }
            break;
        }

        case DARK_SCREEN_BATTLE_CARD: {
            uint8_t hc = dark_hand_count(m);
            uint8_t choices = (uint8_t)(hc + 1U); // 0 = FIGHT, 1..hc = SLASH CARD
            if (input == DARK_INPUT_UP) {
                m->sub_cursor = (uint8_t)((m->sub_cursor + 1U) % choices);
                emit_sfx(m, DARK_SFX_CURSOR);
            } else if (input == DARK_INPUT_OK) {
                if (m->sub_cursor == 0U || hc == 0U) {
                    prepare_clash_round(m);
                    emit_sfx(m, DARK_SFX_ATTACK);
                } else {
                    apply_battle_card(m, (uint8_t)(m->sub_cursor - 1U));
                }
            }
            break;
        }

        case DARK_SCREEN_BATTLE_CLASH:
            if (m->battle_rule == DARK_RULE_MASH) {
                if (input == DARK_INPUT_OK || input == DARK_INPUT_UP) {
                    m->clash_score = (uint8_t)((m->clash_score + 10U <= 100U) ? (m->clash_score + 10U) : 100U);
                    emit_sfx(m, DARK_SFX_CURSOR);
                }
            } else {
                // FOLLOW rule: match UP=0, DOWN=1, OK=2
                if (m->follow_pos < 4U) {
                    uint8_t expected = m->follow_seq[m->follow_pos];
                    if ((uint8_t)input == expected) {
                        m->follow_pos++;
                        m->clash_score = (uint8_t)((m->clash_score + 18U <= 100U) ? (m->clash_score + 18U) : 100U);
                        emit_sfx(m, DARK_SFX_CURSOR);
                    } else {
                        emit_sfx(m, DARK_SFX_MISS);
                    }
                }
            }
            break;

        case DARK_SCREEN_BATTLE_RESULT:
        case DARK_SCREEN_EVO_UNLOCK:
        case DARK_SCREEN_TRAIN_RESULT:
        case DARK_SCREEN_RECOVER:
            if (input == DARK_INPUT_OK || input == DARK_INPUT_DOWN) {
                m->screen = DARK_SCREEN_HOME;
                m->anim_timer = 0;
            }
            break;

        default:
            break;
    }
}

dark_sfx_t dark_take_sfx(dark_model_t *m) {
    if (!m) return DARK_SFX_NONE;
    dark_sfx_t s = m->pending_sfx;
    m->pending_sfx = DARK_SFX_NONE;
    return s;
}

bool dark_take_dirty(dark_model_t *m) {
    if (!m) return false;
    bool d = m->state_dirty;
    m->state_dirty = false;
    return d;
}

bool dark_take_settings_dirty(dark_model_t *m) {
    if (!m) return false;
    bool d = m->settings_dirty;
    m->settings_dirty = false;
    return d;
}

size_t dark_serialize(const dark_model_t *m, uint8_t *out, size_t out_cap) {
    if (!m || !out || out_cap < DARK_SAVE_BLOB_SIZE) return 0;
    memset(out, 0, DARK_SAVE_BLOB_SIZE);

    write_u32_le(out + 0, DARK_SAVE_MAGIC);
    write_u16_le(out + 4, DARK_SAVE_VERSION);
    write_u16_le(out + 6, DARK_SAVE_BLOB_SIZE);

    out[8]  = (uint8_t)m->partner_form;
    out[9]  = (uint8_t)m->support_friend;
    out[10] = m->bond_memory;
    out[11] = m->train_points;
    out[12] = m->current_area;
    out[13] = m->current_round;
    out[14] = m->highest_area;
    out[15] = (uint8_t)((m->has_tamers_flag ? 1U : 0U) |
                        (m->injured ? 2U : 0U) |
                        (m->auto_walk_enabled ? 4U : 0U));
    out[16] = m->brightness_level;
    out[17] = m->volume_level;
    out[18] = (uint8_t)m->hand_cards[0];
    out[19] = (uint8_t)m->hand_cards[1];
    out[20] = (uint8_t)m->hand_cards[2];

    write_u16_le(out + 22, m->unlocked_forms_mask);
    write_u16_le(out + 24, m->unlocked_cards_mask);
    write_u16_le(out + 26, m->cleared_rounds_mask);
    write_u16_le(out + 28, m->unlocked_friends_mask);
    write_u16_le(out + 30, m->steps_remaining);
    write_u16_le(out + 32, m->battles_total);
    write_u16_le(out + 34, m->battles_won);
    write_u32_le(out + 36, m->total_steps);
    write_u32_le(out + 40, m->rng_state);

    uint32_t crc = crc32_bytes(out, DARK_SAVE_BLOB_SIZE - 4U);
    write_u32_le(out + DARK_SAVE_BLOB_SIZE - 4U, crc);
    return DARK_SAVE_BLOB_SIZE;
}

bool dark_deserialize(dark_model_t *m, const uint8_t *in, size_t in_len) {
    if (!m || !in || in_len != DARK_SAVE_BLOB_SIZE) return false;
    if (read_u32_le(in + 0) != DARK_SAVE_MAGIC) return false;
    if (read_u16_le(in + 4) != DARK_SAVE_VERSION) return false;
    if (read_u16_le(in + 6) != DARK_SAVE_BLOB_SIZE) return false;

    uint32_t expected = read_u32_le(in + DARK_SAVE_BLOB_SIZE - 4U);
    uint32_t actual = crc32_bytes(in, DARK_SAVE_BLOB_SIZE - 4U);
    if (expected != actual) return false;
    if (in[8] >= DARK_FORM_COUNT) return false;

    dark_init(m, read_u32_le(in + 40));
    m->partner_form = (dark_form_t)in[8];
    m->battle_form = m->partner_form;
    m->support_friend = (int8_t)in[9];
    if (m->support_friend >= DARK_ENEMY_COUNT) m->support_friend = -1;
    m->bond_memory = (in[10] < DARK_BOND_PER_STAGE) ? in[10] : 0U;
    m->train_points = (in[11] <= DARK_MAX_TRAIN_PTS) ? in[11] : DARK_MAX_TRAIN_PTS;
    m->highest_area = (in[14] < DARK_AREA_COUNT) ? in[14] : 0U;
    m->current_area = (in[12] <= m->highest_area) ? in[12] : m->highest_area;
    m->current_round = (in[13] < DARK_ROUNDS_PER_AREA) ? in[13] : 0U;
    m->has_tamers_flag = (in[15] & 1U) != 0U;
    m->injured = (in[15] & 2U) != 0U;
    m->auto_walk_enabled = (in[15] & 4U) != 0U;
    m->brightness_level = (in[16] < 4U) ? in[16] : 3U;
    m->volume_level = (in[17] < 5U) ? in[17] : 3U;
    m->hand_cards[0] = (in[18] < DARK_CARD_COUNT) ? (dark_card_t)in[18] : DARK_CARD_NONE;
    m->hand_cards[1] = (in[19] < DARK_CARD_COUNT) ? (dark_card_t)in[19] : DARK_CARD_NONE;
    m->hand_cards[2] = (in[20] < DARK_CARD_COUNT) ? (dark_card_t)in[20] : DARK_CARD_NONE;

    m->unlocked_forms_mask = read_u16_le(in + 22) | (uint16_t)(1U << DARK_FORM_GUILMON);
    m->unlocked_cards_mask = read_u16_le(in + 24);
    m->cleared_rounds_mask = read_u16_le(in + 26);
    m->unlocked_friends_mask = read_u16_le(in + 28);
    m->steps_remaining = read_u16_le(in + 30);
    m->battles_total = read_u16_le(in + 32);
    m->battles_won = read_u16_le(in + 34);
    if (m->battles_won > m->battles_total) m->battles_won = m->battles_total;
    m->total_steps = read_u32_le(in + 36);
    m->state_dirty = false;
    m->settings_dirty = true;
    return true;
}
