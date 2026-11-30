#include <string.h>

#include "systems/club/viva/joint/tests/vjoint.h"

enum { SETTINGS_CAP = 8 };

typedef struct {
    const char *key;
    const char *value;
} setting_t;

static const setting_t k_defaults[] = {
    {"VIVA_MERCHANT_ID", "joint-merchant-5"},
    {"VIVA_API_KEY", "joint-key-55"},
    {"VIVA_TILL_TERMINALS", "16000001,16000002"},
    {"VIVA_SALES_FROM", "2026-12-03"},
};

static setting_t g_settings[SETTINGS_CAP];
static size_t g_n_settings;

void vj_config_reset(void) {
    g_n_settings = 0;
    for (size_t index = 0; index < sizeof k_defaults / sizeof k_defaults[0]; index++) {
        vj_config_set(k_defaults[index].key, k_defaults[index].value);
    }
}

void vj_config_set(const char *key, const char *value) {
    size_t index = 0;
    while (index < g_n_settings && strcmp(g_settings[index].key, key) != 0) index++;
    if (value == NULL) {
        if (index < g_n_settings) g_settings[index] = g_settings[--g_n_settings];
        return;
    }
    if (index == g_n_settings && g_n_settings < SETTINGS_CAP) g_n_settings++;
    if (index < g_n_settings) g_settings[index] = (setting_t){key, value};
}

core_str_t vj_config_get(void *ctx, core_str_t key) {
    (void)ctx;
    for (size_t index = 0; index < g_n_settings; index++) {
        if (core_str_eq(key, core_str_from_cstr(g_settings[index].key))) {
            return core_str_from_cstr(g_settings[index].value);
        }
    }
    return (core_str_t){NULL, 0};
}
