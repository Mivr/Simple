#include <string.h>

#include "systems/club/d1/joint/tests/d1joint.h"

typedef struct {
    const char *key;
    const char *value;
} setting_t;

static const char k_brand_one[] = "2b010000-0000-4000-8000-00000000002a";
static const char k_brand_two[] = "2b020000-0000-4000-8000-000000000029";

static const setting_t k_settings[] = {
    {"D1_ACCOUNT", "a1b2c3d4e5f60718293a4b5c6d7e8f90"},
    {"D1_DATABASE", "6f1e2d3c-5b6a-4978-8a9b-0c1d2e3f4a5c"},
    {"D1_TOKEN", "joint-test-token-not-real"},
    {"D1_MANAGE_KEY", "f0e1d2c3b4a5968778695a4b3c2d1e0ff0e1d2c3b4a5968778695a4b3c2d1e0f"},
    {"D1_BRAND_1", "2b010000-0000-4000-8000-00000000002a https://club.example/events Invented Club"},
    {"D1_BRAND_2", "2b020000-0000-4000-8000-000000000029 https://bar.example/nights Invented Bar"},
};

core_str_t dj_config_value(core_str_t key) {
    for (size_t index = 0; index < sizeof k_settings / sizeof k_settings[0]; index++) {
        if (core_str_eq(key, core_str_from_cstr(k_settings[index].key))) {
            return core_str_from_cstr(k_settings[index].value);
        }
    }
    return (core_str_t){NULL, 0};
}

void dj_brand_id(uint8_t slot, uint8_t ident[16]) {
    const char *text = slot == 1 ? k_brand_one : k_brand_two;
    memset(ident, 0, 16);
    (void)club_id_from_uuid_text(ident, text, strlen(text));
}

bool dj_path_ok(core_str_t path) {
    return core_str_eq(path, core_str_from_cstr("/client/v4/accounts/a1b2c3d4e5f60718293a4b5c6d7e8f90/d1/database/"
                                                "6f1e2d3c-5b6a-4978-8a9b-0c1d2e3f4a5c/query"));
}

bool dj_authorization_ok(core_str_t value) {
    return core_str_eq(value, core_str_from_cstr("Bearer joint-test-token-not-real"));
}
