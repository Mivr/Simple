#include "systems/club/icash/joint/tests/icjoint.h"

typedef struct {
    const char *key;
    const char *value;
} setting_t;

static const setting_t k_settings[] = {
    {"ICASH_KEY", "joint-key-not-real"},
    {"ICASH_SECRET", "joint-secret-not-real"},
    {"ICASH_USER", "7001"},
    {"ICASH_WAREHOUSE", "4242"},
    {"ICASH_DOOR_REGISTERS", "11"},
    {"ICASH_BAR_REGISTERS", "21,22"},
    {"ICASH_CASH_PAY_TYPES", "1"},
    {"ICASH_CARD_PAY_TYPES", "3,4"},
    {"ICASH_TIP_ITEMS", "TIP-1"},
    {"ICASH_RECEIPTS_FROM", "2026-12-04"},
};

core_str_t ij_config_value(core_str_t key) {
    for (size_t index = 0; index < sizeof k_settings / sizeof k_settings[0]; index++) {
        if (core_str_eq(key, core_str_from_cstr(k_settings[index].key))) {
            return core_str_from_cstr(k_settings[index].value);
        }
    }
    return (core_str_t){NULL, 0};
}
