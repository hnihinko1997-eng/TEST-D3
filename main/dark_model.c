// main/dark_model.c
// Pure C11 engine for D-ARK -25th COLOR EVOLUTION- (Takato Matsuda Ver.)
#include "dark_model.h"

#include <string.h>

#define DARK_SAVE_MAGIC   0x4441524BU /* "DARK" */
#define DARK_SAVE_VERSION 1U

#define TRAIN_ROUNDS        5U
#define TRAIN_PASS_HITS     3U
#define BATTLE_CHARGE_TICKS 28U /* 2.8s */

static const dark_form_info_t k_forms[DARK_FORM_COUNT] = {
    [DARK_FORM_GUILMON]     = { "GUILMON",     "ROOKIE",   "PYRO SPHERE",    70,  18,  1 },
    [DARK_FORM_GROWLMON]    = { "GROWLMON",    "CHAMPION", "EXHAUST FLAME", 110,  28,  5 },
    [DARK_FORM_WARGROWLMON] = { "WARGROWLMON", "ULTIMATE", "ATOMIC BLASTER",165,  42, 12 },
    [DARK_FORM_DUKEMON]     = { "DUKEMON",     "MEGA",     "ROYAL SABER",   230,  60, 20 },
    [DARK_FORM_DUKEMON_CM]  = { "DUKEMON CM",  "CRIMSON",  "QUO VADIS",     290,  78, 30 },
    [DARK_FORM_MEGIDRAMON]  = { "MEGIDRAMON",  "DARK MEGA","MEGIDDO FLAME", 250,  72, 20 },
};

static const dark_enemy_info_t k_enemies[DARK_ENEMY_COUNT] = {
    [DARK_ENEMY_IMPMON]         = { "IMPMON",        "SHINJUKU PARK",    65,  14, 25, DARK_CARD_HIGH_SPEED },
    [DARK_ENEMY_DEVIMON]        = { "ICE DEVIMON",   "HYPNOS TOWER",    115,  24, 45, DARK_CARD_POWER_PLUGIN },
    [DARK_ENEMY_BEELZEMON]      = { "BEELZEMON",     "DIGITAL DESERT",  180,  38, 70, DARK_CARD_BLUE_CARD },
    [DARK_ENEMY_DREAPER_ADR]    = { "D-REAPER ADR",  "SOVEREIGN ZONE",  235,  50, 95, DARK_CARD_KING_DEVICE },
    [DARK_ENEMY_MOTHER_DREAPER] = { "MOTHER REAPER", "D-REAPER VOID",   310,  64,140, DARK_CARD_RED_CARD },
};

static const dark_card_info_t k_cards[DARK_CARD_COUNT] = {
    [DARK_CARD_NONE]         = { "NONE",          "---", "NO CARD" },
    [DARK_CARD_HIGH_SPEED]   = { "HIGH-SPEED B",  "SPD", "+25% ATK / FAST" },
    [DARK_CARD_POWER_PLUGIN] = { "POWER PLUG-IN", "PWR", "+40% ATK BOOST" },
    [DARK_CARD_HYPER_WING]   = { "HYPER WING",    "WNG", "+20% ATK / EVADE" },
    [DARK_CARD_WHITE_WINGS]  = { "WHITE WINGS",   "HEAL","HEAL +35% HP" },
    [DARK_CARD_KING_DEVICE]  = { "KING DEVICE",   "KNG", "+50% ATK SURGE" },
    [DARK_CARD_SUPER_EVO_S]  = { "SUPER EVO S",   "EVO", "EVOLVE +1 STAGE" },
    [DARK_CARD_BLUE_CARD]    = { "BLUE CARD",     "BLU", "MATRIX EVOLUTION!" },
    [DARK_CARD_RED_CARD]     = { "RED CARD",      "RED", "CRIMSON MODE!" },
};

static const char *k_menu_labels[DARK_MENU_COUNT] = {
    "MAP",
    "CARD",
    "BTL",
    "TRN",
    "CAMP",
    "DATA",
};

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
    if (m->sound_enabled && sfx != DARK_SFX_NONE) {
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

uint8_t dark_win_rate(const dark_model_t *m) {
    if (!m || m->battles_total == 0U) return 0U;
    return (uint8_t)((m->battles_won * 100U) / m->battles_total);
}

uint8_t dark_total_cards(const dark_model_t *m) {
    if (!m) return 0U;
    uint16_t sum = 0;
    for (int i = 1; i < DARK_CARD_COUNT; i++) {
        sum += m->card_counts[i];
    }
    return (sum > 255U) ? 255U : (uint8_t)sum;
}

static void sync_partner_stats(dark_model_t *m, bool heal_full) {
    const dark_form_info_t *fi = dark_form_info(m->active_form);
    uint16_t new_max = (uint16_t)(fi->base_hp + (uint16_t)(m->level - 1U) * 4U);
    m->max_hp = new_max;
    if (heal_full || m->hp > new_max) {
        m->hp = new_max;
    }
}

void dark_reset(dark_model_t *m) {
    bool sound = m->sound_enabled;
    uint32_t rng = m->rng_state;
    memset(m, 0, sizeof(*m));
    m->base_form = DARK_FORM_GUILMON;
    m->active_form = DARK_FORM_GUILMON;
    m->level = 1;
    m->dp = DARK_MAX_DP;
    m->bond = 30;
    m->unlocked_forms_mask = (uint16_t)(1U << DARK_FORM_GUILMON);
    // Starter Takato Tamers Deck!
    m->card_counts[DARK_CARD_HIGH_SPEED] = 2;
    m->card_counts[DARK_CARD_POWER_PLUGIN] = 2;
    m->card_counts[DARK_CARD_WHITE_WINGS] = 1;
    m->card_counts[DARK_CARD_BLUE_CARD] = 1;
    m->sound_enabled = sound;
    m->screen = DARK_SCREEN_HOME;
    m->selected_menu = DARK_MENU_MAP;
    m->pet_dir = 1;
    m->rng_state = rng ? rng : 0x7A4A7025U;
    sync_partner_stats(m, true);
    m->state_dirty = true;
}

void dark_init(dark_model_t *m, uint32_t seed) {
    memset(m, 0, sizeof(*m));
    m->sound_enabled = true;
    m->rng_state = seed ? seed : 0x25252001U;
    dark_reset(m);
    m->state_dirty = false;
}

static void add_card(dark_model_t *m, dark_card_t c) {
    if ((unsigned)c > DARK_CARD_NONE && (unsigned)c < DARK_CARD_COUNT) {
        if (m->card_counts[c] < 9U) {
            m->card_counts[c]++;
        }
    }
}

static void grant_exp_and_check_evo(dark_model_t *m, uint16_t gain) {
    m->exp = (uint16_t)(m->exp + gain);
    uint16_t need = (uint16_t)(30U + (uint16_t)m->level * 15U);
    while (m->exp >= need && m->level < 50U) {
        m->exp = (uint16_t)(m->exp - need);
        m->level++;
        need = (uint16_t)(30U + (uint16_t)m->level * 15U);
    }

    dark_form_t next = m->base_form;
    if (m->base_form == DARK_FORM_GUILMON && m->level >= 5U) {
        next = DARK_FORM_GROWLMON;
    } else if (m->base_form == DARK_FORM_GROWLMON && m->level >= 12U) {
        next = DARK_FORM_WARGROWLMON;
    } else if (m->base_form == DARK_FORM_WARGROWLMON && m->level >= 20U) {
        next = (m->bond >= 50U) ? DARK_FORM_DUKEMON : DARK_FORM_MEGIDRAMON;
    }

    if (next != m->base_form) {
        m->evo_from = m->base_form;
        m->evo_to = next;
        m->base_form = next;
        m->active_form = next;
        m->unlocked_forms_mask |= (uint16_t)(1U << next);
        sync_partner_stats(m, true);
        m->evo_return_screen = DARK_SCREEN_HOME;
        m->screen = DARK_SCREEN_EVO_ANIM;
        m->anim_timer = 24;
        emit_sfx(m, DARK_SFX_EVO_MATRIX);
    } else {
        sync_partner_stats(m, false);
    }
    m->state_dirty = true;
}

static void start_battle(dark_model_t *m, dark_enemy_t enemy, bool is_boss) {
    m->enemy = enemy;
    m->is_boss_battle = is_boss;
    m->active_form = m->base_form;
    sync_partner_stats(m, false);
    if (m->hp == 0U) m->hp = m->max_hp / 2U;

    const dark_enemy_info_t *ei = dark_enemy_info(enemy);
    m->enemy_max_hp = is_boss ? ei->hp : (uint16_t)((ei->hp * 75U) / 100U);
    m->enemy_hp = m->enemy_max_hp;

    m->slashed_card = DARK_CARD_NONE;
    m->battle_atk_bonus_pct = 0;
    m->battle_evade_ready = false;
    m->battle_red_card_active = false;
    m->battle_round = 0;
    m->battle_won = false;
    m->battle_exp_gained = 0;
    m->cursor = 0;
    m->screen = DARK_SCREEN_BATTLE_PRE;
    emit_sfx(m, DARK_SFX_CONFIRM);
}

static void apply_card_slash(dark_model_t *m, dark_card_t card, bool in_battle) {
    if ((unsigned)card <= DARK_CARD_NONE || (unsigned)card >= DARK_CARD_COUNT) return;
    if (m->card_counts[card] == 0U) {
        emit_sfx(m, DARK_SFX_CANCEL);
        return;
    }

    m->card_counts[card]--;
    m->slashed_card = card;
    m->slash_from_battle = in_battle;
    m->state_dirty = true;

    dark_form_t evo_target = m->active_form;

    switch (card) {
        case DARK_CARD_HIGH_SPEED:
            m->battle_atk_bonus_pct = (uint8_t)(m->battle_atk_bonus_pct + 25U);
            break;
        case DARK_CARD_POWER_PLUGIN:
            m->battle_atk_bonus_pct = (uint8_t)(m->battle_atk_bonus_pct + 40U);
            break;
        case DARK_CARD_HYPER_WING:
            m->battle_atk_bonus_pct = (uint8_t)(m->battle_atk_bonus_pct + 20U);
            m->battle_evade_ready = true;
            break;
        case DARK_CARD_WHITE_WINGS: {
            uint16_t heal = (uint16_t)((m->max_hp * 35U) / 100U);
            m->hp = (uint16_t)((m->hp + heal <= m->max_hp) ? (m->hp + heal) : m->max_hp);
            m->injured = false;
            break;
        }
        case DARK_CARD_KING_DEVICE:
            m->battle_atk_bonus_pct = (uint8_t)(m->battle_atk_bonus_pct + 50U);
            break;
        case DARK_CARD_SUPER_EVO_S:
            if (m->active_form < DARK_FORM_DUKEMON) {
                evo_target = (dark_form_t)(m->active_form + 1);
            }
            break;
        case DARK_CARD_BLUE_CARD:
            // Signature Tamers Matrix Evolution!
            if (m->active_form < DARK_FORM_WARGROWLMON) {
                evo_target = DARK_FORM_WARGROWLMON;
            } else {
                evo_target = (m->bond >= 40U) ? DARK_FORM_DUKEMON : DARK_FORM_MEGIDRAMON;
            }
            break;
        case DARK_CARD_RED_CARD:
            m->battle_red_card_active = true;
            evo_target = DARK_FORM_DUKEMON_CM;
            break;
        default:
            break;
    }

    if (evo_target != m->active_form) {
        m->evo_from = m->active_form;
        m->evo_to = evo_target;
        m->active_form = evo_target;
        m->unlocked_forms_mask |= (uint16_t)(1U << evo_target);
        sync_partner_stats(m, true);
    }

    m->screen = DARK_SCREEN_CARD_SLASH_ANIM;
    m->anim_timer = 18; // 1.8s neon Card Slash beam animation
    emit_sfx(m, (evo_target != m->evo_from && card >= DARK_CARD_SUPER_EVO_S)
                ? DARK_SFX_EVO_MATRIX : DARK_SFX_CARD_SLASH);
}

static void resolve_battle_exchange(dark_model_t *m) {
    const dark_form_info_t *fi = dark_form_info(m->active_form);
    const dark_enemy_info_t *ei = dark_enemy_info(m->enemy);

    uint32_t r = next_rand(m);
    uint32_t base_dmg = (uint32_t)fi->base_atk + (m->level / 2U) + (m->charge_power / 4U) + (r % 8U);
    uint32_t p_dmg = (base_dmg * (100U + m->battle_atk_bonus_pct)) / 100U;
    if (m->battle_red_card_active && m->enemy >= DARK_ENEMY_DREAPER_ADR) {
        p_dmg = (p_dmg * 135U) / 100U; // Red Card bonus vs D-Reaper!
    }

    if (m->enemy_hp <= p_dmg) {
        m->enemy_hp = 0;
    } else {
        m->enemy_hp = (uint16_t)(m->enemy_hp - p_dmg);
    }

    if (m->enemy_hp > 0U) {
        if (m->battle_evade_ready) {
            m->battle_evade_ready = false; // Hyper Wing evades one enemy strike
        } else {
            uint16_t e_dmg = (uint16_t)(ei->atk + ((r >> 4) % 7U));
            if (m->battle_red_card_active) e_dmg = (uint16_t)((e_dmg * 70U) / 100U);
            if (m->hp <= e_dmg) {
                m->hp = 0;
            } else {
                m->hp = (uint16_t)(m->hp - e_dmg);
            }
        }
    }

    m->battle_round++;
    if (m->enemy_hp == 0U || m->hp == 0U || m->battle_round >= 3U) {
        m->battle_won = (m->enemy_hp == 0U) || (m->hp >= m->enemy_hp);
        m->battles_total++;
        // Revert temporary Matrix Evolution after battle ends
        m->active_form = m->base_form;

        if (m->battle_won) {
            m->battles_won++;
            if (m->bond + 4U <= DARK_MAX_BOND) m->bond = (uint8_t)(m->bond + 4U);
            else m->bond = DARK_MAX_BOND;

            m->battle_exp_gained = m->is_boss_battle ? ei->reward_exp : (uint8_t)(ei->reward_exp / 2U);
            if (m->is_boss_battle) {
                m->defeated_boss_mask |= (uint16_t)(1U << m->enemy);
                add_card(m, ei->drop_card);
                if (m->current_area == m->highest_area && m->highest_area + 1U < DARK_AREA_COUNT) {
                    m->highest_area++;
                    m->current_area = m->highest_area;
                    m->area_progress = 0;
                } else {
                    m->area_progress = 0;
                }
            }
            emit_sfx(m, DARK_SFX_WIN);
            grant_exp_and_check_evo(m, m->battle_exp_gained);
            if (m->screen != DARK_SCREEN_EVO_ANIM) {
                m->screen = DARK_SCREEN_BATTLE_RESULT;
                m->anim_timer = 30;
            }
        } else {
            m->injured = true;
            if (m->hp == 0U) m->hp = m->max_hp / 4U;
            emit_sfx(m, DARK_SFX_LOSE);
            m->screen = DARK_SCREEN_BATTLE_RESULT;
            m->anim_timer = 30;
            sync_partner_stats(m, false);
        }
        m->state_dirty = true;
    } else {
        m->charge_power = 20;
        m->charge_ticks = BATTLE_CHARGE_TICKS;
        m->screen = DARK_SCREEN_BATTLE_CHARGE;
    }
}

static void start_training(dark_model_t *m) {
    m->screen = DARK_SCREEN_TRAIN;
    m->train_round = 0;
    m->train_hits = 0;
    m->train_cursor = 10;
    m->train_dir = 1;
    m->train_sweet_min = 38;
    m->train_sweet_max = 62;
    m->train_success = false;
    emit_sfx(m, DARK_SFX_CONFIRM);
}

static void do_radar_search(dark_model_t *m) {
    m->search_found_boss = false;
    m->search_found_card = false;
    m->last_found_card = DARK_CARD_NONE;

    if (m->area_progress < DARK_STEPS_PER_AREA) {
        m->area_progress++;
    }

    if (m->area_progress >= DARK_STEPS_PER_AREA) {
        m->search_found_boss = true;
    } else {
        uint32_t roll = next_rand(m) % 100U;
        if (roll < 55U) {
            // Discovered a Modifier Card!
            static const dark_card_t k_pool[] = {
                DARK_CARD_HIGH_SPEED,
                DARK_CARD_POWER_PLUGIN,
                DARK_CARD_HYPER_WING,
                DARK_CARD_WHITE_WINGS,
                DARK_CARD_SUPER_EVO_S,
                DARK_CARD_KING_DEVICE,
                DARK_CARD_BLUE_CARD,
            };
            uint32_t idx = (next_rand(m) % (sizeof(k_pool) / sizeof(k_pool[0])));
            m->last_found_card = k_pool[idx];
            add_card(m, m->last_found_card);
            m->search_found_card = true;
        }
    }

    m->screen = DARK_SCREEN_SEARCH_ANIM;
    m->anim_timer = 16;
    m->state_dirty = true;
    emit_sfx(m, m->search_found_card ? DARK_SFX_CARD_FOUND : DARK_SFX_RADAR);
}

void dark_tick(dark_model_t *m, uint32_t dt_ms) {
    if (!m || dt_ms == 0U) return;
    uint32_t steps = dt_ms / 100U;
    if (steps == 0U) steps = 1U;

    for (uint32_t s = 0; s < steps; s++) {
        m->anim_tick++;

        if (m->screen == DARK_SCREEN_HOME && (m->anim_tick % 5U) == 0U) {
            m->pet_x = (int8_t)(m->pet_x + m->pet_dir * 4);
            if (m->pet_x >= 22) {
                m->pet_x = 22;
                m->pet_dir = -1;
            } else if (m->pet_x <= -22) {
                m->pet_x = -22;
                m->pet_dir = 1;
            }
        }

        switch (m->screen) {
            case DARK_SCREEN_SEARCH_ANIM:
                if (m->anim_timer > 0U && --m->anim_timer == 0U) {
                    if (m->search_found_boss) {
                        start_battle(m, (dark_enemy_t)m->current_area, true);
                    } else if (!m->search_found_card) {
                        start_battle(m, (dark_enemy_t)m->current_area, false);
                    } else {
                        m->screen = DARK_SCREEN_MAP;
                    }
                }
                break;

            case DARK_SCREEN_CARD_SLASH_ANIM:
                if (m->anim_timer > 0U && --m->anim_timer == 0U) {
                    if (m->slash_from_battle) {
                        m->charge_power = 25;
                        m->charge_ticks = BATTLE_CHARGE_TICKS;
                        m->screen = DARK_SCREEN_BATTLE_CHARGE;
                    } else {
                        m->screen = DARK_SCREEN_HOME;
                    }
                }
                break;

            case DARK_SCREEN_BATTLE_CHARGE:
                if (m->charge_ticks > 0U) {
                    m->charge_ticks--;
                    if (m->charge_power > 8U && (m->charge_ticks % 4U) == 0U) {
                        m->charge_power--;
                    }
                }
                if (m->charge_ticks == 0U) {
                    m->screen = DARK_SCREEN_BATTLE_CLASH;
                    m->anim_timer = 12;
                    emit_sfx(m, DARK_SFX_ATTACK);
                }
                break;

            case DARK_SCREEN_BATTLE_CLASH:
                if (m->anim_timer > 0U && --m->anim_timer == 0U) {
                    resolve_battle_exchange(m);
                }
                break;

            case DARK_SCREEN_TRAIN: {
                int np = (int)m->train_cursor + (int)m->train_dir * 7;
                if (np >= 100) { np = 100; m->train_dir = -1; }
                else if (np <= 0) { np = 0; m->train_dir = 1; }
                m->train_cursor = (uint8_t)np;
                break;
            }

            case DARK_SCREEN_EVO_ANIM:
                if (m->anim_timer > 0U && --m->anim_timer == 0U) {
                    m->screen = m->evo_return_screen;
                }
                break;

            case DARK_SCREEN_BATTLE_RESULT:
            case DARK_SCREEN_TRAIN_RESULT:
            case DARK_SCREEN_CAMP_ANIM:
                if (m->anim_timer > 0U && --m->anim_timer == 0U) {
                    m->screen = DARK_SCREEN_HOME;
                }
                break;

            default:
                break;
        }
    }
}

// Find Nth owned card index (0-based), or DARK_CARD_NONE
static dark_card_t nth_owned_card(const dark_model_t *m, uint8_t idx, uint8_t *out_count) {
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

void dark_handle_input(dark_model_t *m, dark_input_t input) {
    if (!m) return;

    if (input == DARK_INPUT_OK_LONG) {
        if (m->screen == DARK_SCREEN_HOME) {
            m->screen = DARK_SCREEN_SYSTEM;
            m->cursor = 0;
            emit_sfx(m, DARK_SFX_CONFIRM);
        } else {
            m->active_form = m->base_form;
            m->screen = DARK_SCREEN_HOME;
            emit_sfx(m, DARK_SFX_CANCEL);
        }
        return;
    }

    switch (m->screen) {
        case DARK_SCREEN_HOME:
            if (input == DARK_INPUT_UP) {
                m->selected_menu = (dark_menu_t)((m->selected_menu + 1U) % DARK_MENU_COUNT);
                emit_sfx(m, DARK_SFX_CURSOR);
            } else if (input == DARK_INPUT_DOWN) {
                m->selected_menu = (dark_menu_t)((m->selected_menu + DARK_MENU_COUNT - 1U) % DARK_MENU_COUNT);
                emit_sfx(m, DARK_SFX_CURSOR);
            } else if (input == DARK_INPUT_OK) {
                m->cursor = 0;
                switch (m->selected_menu) {
                    case DARK_MENU_MAP:
                        m->screen = DARK_SCREEN_MAP;
                        emit_sfx(m, DARK_SFX_CONFIRM);
                        break;
                    case DARK_MENU_CARD:
                        m->screen = DARK_SCREEN_CARD_DECK;
                        emit_sfx(m, DARK_SFX_CONFIRM);
                        break;
                    case DARK_MENU_BATTLE:
                        start_battle(m, (dark_enemy_t)m->current_area, false);
                        break;
                    case DARK_MENU_TRAIN:
                        start_training(m);
                        break;
                    case DARK_MENU_CAMP:
                        m->screen = DARK_SCREEN_CAMP;
                        emit_sfx(m, DARK_SFX_CONFIRM);
                        break;
                    case DARK_MENU_DATA:
                        m->screen = DARK_SCREEN_COLLECTION;
                        emit_sfx(m, DARK_SFX_CONFIRM);
                        break;
                    default:
                        break;
                }
            }
            break;

        case DARK_SCREEN_MAP:
            if (input == DARK_INPUT_UP) {
                if (m->highest_area > 0U) {
                    m->current_area = (uint8_t)((m->current_area + 1U) % (m->highest_area + 1U));
                    emit_sfx(m, DARK_SFX_CURSOR);
                }
            } else if (input == DARK_INPUT_DOWN) {
                m->screen = DARK_SCREEN_HOME;
                emit_sfx(m, DARK_SFX_CANCEL);
            } else if (input == DARK_INPUT_OK) {
                do_radar_search(m);
            }
            break;

        case DARK_SCREEN_CARD_DECK: {
            uint8_t owned = 0;
            (void)nth_owned_card(m, 0, &owned);
            if (input == DARK_INPUT_DOWN) {
                m->screen = DARK_SCREEN_HOME;
                emit_sfx(m, DARK_SFX_CANCEL);
            } else if (input == DARK_INPUT_UP && owned > 0U) {
                m->cursor = (uint8_t)((m->cursor + 1U) % owned);
                emit_sfx(m, DARK_SFX_CURSOR);
            } else if (input == DARK_INPUT_OK && owned > 0U) {
                dark_card_t c = nth_owned_card(m, m->cursor % owned, NULL);
                apply_card_slash(m, c, false);
            }
            break;
        }

        case DARK_SCREEN_BATTLE_PRE: {
            uint8_t owned = 0;
            (void)nth_owned_card(m, 0, &owned);
            uint8_t choices = (uint8_t)(owned + 1U); // 0 = FIGHT DIRECTLY, 1..owned = SLASH CARD
            if (input == DARK_INPUT_UP) {
                m->cursor = (uint8_t)((m->cursor + 1U) % choices);
                emit_sfx(m, DARK_SFX_CURSOR);
            } else if (input == DARK_INPUT_DOWN) {
                m->active_form = m->base_form;
                m->screen = DARK_SCREEN_HOME;
                emit_sfx(m, DARK_SFX_CANCEL);
            } else if (input == DARK_INPUT_OK) {
                if (m->cursor == 0U || owned == 0U) {
                    m->charge_power = 20;
                    m->charge_ticks = BATTLE_CHARGE_TICKS;
                    m->screen = DARK_SCREEN_BATTLE_CHARGE;
                    emit_sfx(m, DARK_SFX_CONFIRM);
                } else {
                    dark_card_t c = nth_owned_card(m, (uint8_t)(m->cursor - 1U), NULL);
                    apply_card_slash(m, c, true);
                }
            }
            break;
        }

        case DARK_SCREEN_BATTLE_CHARGE:
            if (input == DARK_INPUT_OK || input == DARK_INPUT_UP) {
                m->charge_power = (uint8_t)((m->charge_power + 10U <= 100U) ? (m->charge_power + 10U) : 100U);
                emit_sfx(m, DARK_SFX_CURSOR);
            }
            break;

        case DARK_SCREEN_TRAIN:
            if (input == DARK_INPUT_DOWN) {
                m->screen = DARK_SCREEN_HOME;
                emit_sfx(m, DARK_SFX_CANCEL);
            } else if (input == DARK_INPUT_OK || input == DARK_INPUT_UP) {
                bool hit = (m->train_cursor >= m->train_sweet_min &&
                            m->train_cursor <= m->train_sweet_max);
                if (hit) {
                    m->train_hits++;
                    emit_sfx(m, DARK_SFX_HIT);
                } else {
                    emit_sfx(m, DARK_SFX_MISS);
                }
                m->train_round++;
                if (m->train_round >= TRAIN_ROUNDS) {
                    m->train_success = (m->train_hits >= TRAIN_PASS_HITS);
                    if (m->train_success) {
                        if (m->bond + 5U <= DARK_MAX_BOND) m->bond = (uint8_t)(m->bond + 5U);
                        else m->bond = DARK_MAX_BOND;
                        if (m->dp + 3U <= DARK_MAX_DP) m->dp = (uint8_t)(m->dp + 3U);
                        else m->dp = DARK_MAX_DP;
                        emit_sfx(m, DARK_SFX_WIN);
                        grant_exp_and_check_evo(m, 20U);
                        if (m->screen != DARK_SCREEN_EVO_ANIM) {
                            m->screen = DARK_SCREEN_TRAIN_RESULT;
                            m->anim_timer = 22;
                        }
                    } else {
                        emit_sfx(m, DARK_SFX_LOSE);
                        m->screen = DARK_SCREEN_TRAIN_RESULT;
                        m->anim_timer = 22;
                    }
                    m->state_dirty = true;
                } else {
                    uint8_t half = (uint8_t)(12U - m->train_round);
                    uint8_t center = (uint8_t)(28U + (next_rand(m) % 45U));
                    m->train_sweet_min = (uint8_t)(center - half);
                    m->train_sweet_max = (uint8_t)(center + half);
                }
            }
            break;

        case DARK_SCREEN_CAMP:
            if (input == DARK_INPUT_UP) {
                m->cursor = (uint8_t)((m->cursor + 1U) % 4U);
                emit_sfx(m, DARK_SFX_CURSOR);
            } else if (input == DARK_INPUT_DOWN) {
                m->screen = DARK_SCREEN_HOME;
                emit_sfx(m, DARK_SFX_CANCEL);
            } else if (input == DARK_INPUT_OK) {
                if (m->cursor == 0U) {
                    // Feed Guilmon Bread!
                    m->camp_action = 0;
                    if (m->bond + 8U <= DARK_MAX_BOND) m->bond = (uint8_t)(m->bond + 8U);
                    else m->bond = DARK_MAX_BOND;
                    uint16_t heal = m->max_hp / 4U;
                    m->hp = (uint16_t)((m->hp + heal <= m->max_hp) ? (m->hp + heal) : m->max_hp);
                    m->state_dirty = true;
                    m->screen = DARK_SCREEN_CAMP_ANIM;
                    m->anim_timer = 16;
                    emit_sfx(m, DARK_SFX_BREAD);
                } else if (m->cursor == 1U) {
                    // Heal & Rest
                    m->camp_action = 1;
                    m->injured = false;
                    m->hp = m->max_hp;
                    m->dp = DARK_MAX_DP;
                    m->state_dirty = true;
                    m->screen = DARK_SCREEN_CAMP_ANIM;
                    m->anim_timer = 16;
                    emit_sfx(m, DARK_SFX_HEAL);
                } else if (m->cursor == 2U) {
                    m->screen = DARK_SCREEN_STATUS;
                    emit_sfx(m, DARK_SFX_CONFIRM);
                } else {
                    m->screen = DARK_SCREEN_SYSTEM;
                    m->cursor = 0;
                    emit_sfx(m, DARK_SFX_CONFIRM);
                }
            }
            break;

        case DARK_SCREEN_STATUS:
            if (input == DARK_INPUT_DOWN || input == DARK_INPUT_OK) {
                m->screen = DARK_SCREEN_CAMP;
                emit_sfx(m, DARK_SFX_CANCEL);
            }
            break;

        case DARK_SCREEN_COLLECTION:
            if (input == DARK_INPUT_UP || input == DARK_INPUT_OK) {
                m->cursor = (uint8_t)((m->cursor + 1U) % DARK_FORM_COUNT);
                emit_sfx(m, DARK_SFX_CURSOR);
            } else if (input == DARK_INPUT_DOWN) {
                m->screen = DARK_SCREEN_HOME;
                emit_sfx(m, DARK_SFX_CANCEL);
            }
            break;

        case DARK_SCREEN_SYSTEM:
            if (input == DARK_INPUT_UP) {
                m->cursor = (uint8_t)((m->cursor + 1U) % 2U);
                emit_sfx(m, DARK_SFX_CURSOR);
            } else if (input == DARK_INPUT_DOWN) {
                m->screen = DARK_SCREEN_HOME;
                emit_sfx(m, DARK_SFX_CANCEL);
            } else if (input == DARK_INPUT_OK) {
                if (m->cursor == 0U) {
                    m->sound_enabled = !m->sound_enabled;
                    m->state_dirty = true;
                    if (m->sound_enabled) emit_sfx(m, DARK_SFX_CONFIRM);
                } else {
                    m->screen = DARK_SCREEN_RESET_CONFIRM;
                    m->cursor = 0;
                    emit_sfx(m, DARK_SFX_CURSOR);
                }
            }
            break;

        case DARK_SCREEN_RESET_CONFIRM:
            if (input == DARK_INPUT_UP) {
                m->cursor = (uint8_t)((m->cursor + 1U) % 2U);
                emit_sfx(m, DARK_SFX_CURSOR);
            } else if (input == DARK_INPUT_DOWN) {
                m->screen = DARK_SCREEN_SYSTEM;
                emit_sfx(m, DARK_SFX_CANCEL);
            } else if (input == DARK_INPUT_OK) {
                if (m->cursor == 1U) {
                    dark_reset(m);
                    emit_sfx(m, DARK_SFX_CONFIRM);
                } else {
                    m->screen = DARK_SCREEN_HOME;
                    emit_sfx(m, DARK_SFX_CANCEL);
                }
            }
            break;

        case DARK_SCREEN_BATTLE_RESULT:
        case DARK_SCREEN_TRAIN_RESULT:
        case DARK_SCREEN_CAMP_ANIM:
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

size_t dark_serialize(const dark_model_t *m, uint8_t *out, size_t out_cap) {
    if (!m || !out || out_cap < DARK_SAVE_BLOB_SIZE) return 0;
    memset(out, 0, DARK_SAVE_BLOB_SIZE);

    write_u32_le(out + 0, DARK_SAVE_MAGIC);
    write_u16_le(out + 4, DARK_SAVE_VERSION);
    write_u16_le(out + 6, DARK_SAVE_BLOB_SIZE);

    out[8]  = (uint8_t)m->base_form;
    out[9]  = m->level;
    out[10] = m->dp;
    out[11] = m->bond;
    out[12] = m->current_area;
    out[13] = m->area_progress;
    out[14] = m->highest_area;
    out[15] = (uint8_t)((m->sound_enabled ? 1U : 0U) | (m->injured ? 2U : 0U));

    write_u16_le(out + 16, m->exp);
    write_u16_le(out + 18, m->hp);
    write_u16_le(out + 20, m->unlocked_forms_mask);
    write_u16_le(out + 22, m->defeated_boss_mask);
    write_u16_le(out + 24, m->battles_total);
    write_u16_le(out + 26, m->battles_won);

    for (int i = 0; i < DARK_CARD_COUNT && i < 16; i++) {
        out[28 + i] = m->card_counts[i];
    }
    write_u32_le(out + 48, m->rng_state);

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

    dark_init(m, read_u32_le(in + 48));
    m->base_form = (dark_form_t)in[8];
    m->active_form = m->base_form;
    m->level = (in[9] >= 1U && in[9] <= 50U) ? in[9] : 1U;
    m->dp = (in[10] <= DARK_MAX_DP) ? in[10] : DARK_MAX_DP;
    m->bond = (in[11] <= DARK_MAX_BOND) ? in[11] : DARK_MAX_BOND;
    m->highest_area = (in[14] < DARK_AREA_COUNT) ? in[14] : 0U;
    m->current_area = (in[12] <= m->highest_area) ? in[12] : m->highest_area;
    m->area_progress = (in[13] <= DARK_STEPS_PER_AREA) ? in[13] : 0U;
    m->sound_enabled = (in[15] & 1U) != 0U;
    m->injured = (in[15] & 2U) != 0U;
    m->exp = read_u16_le(in + 16);
    m->unlocked_forms_mask = read_u16_le(in + 20) | (uint16_t)(1U << DARK_FORM_GUILMON);
    m->defeated_boss_mask = read_u16_le(in + 22);
    m->battles_total = read_u16_le(in + 24);
    m->battles_won = read_u16_le(in + 26);
    if (m->battles_won > m->battles_total) m->battles_won = m->battles_total;
    for (int i = 0; i < DARK_CARD_COUNT && i < 16; i++) {
        m->card_counts[i] = in[28 + i];
    }
    sync_partner_stats(m, false);
    uint16_t saved_hp = read_u16_le(in + 18);
    m->hp = (saved_hp > 0U && saved_hp <= m->max_hp) ? saved_hp : m->max_hp;
    m->state_dirty = false;
    return true;
}
