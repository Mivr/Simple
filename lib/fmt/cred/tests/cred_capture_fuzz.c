#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/cred/cred.h"
#include "lib/fmt/cred/tests/credfx.h"

enum { RULE_NAMES = 6, FIRST_VISIBLE = 0x21, LAST_VISIBLE = 0x7E };

static const char *const g_names[RULE_NAMES] = {"ses", "access_token", "a", "token", "x-y.z", "ses2"};
static credfx_template g_rules;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) {
        abort();
    }
}

static core_str_t rules_from(uint8_t selector, core_str_t *body) {
    size_t own = selector >> 4;
    credfx_clear(&g_rules);
    if ((selector & 1) == 0 || body->len < own) {
        for (size_t index = 0; index < (size_t)((selector >> 1) & 7); index++) {
            credfx_text(&g_rules, CRED_TAKEN, g_names[index % RULE_NAMES]);
        }
        return credfx_str(&g_rules);
    }
    core_str_t rules = {body->ptr, own};
    body->ptr += own;
    body->len -= own;
    return rules;
}

static bool quoted_inside(core_str_t value, core_str_t body) {
    bool inside = value.ptr > body.ptr && value.ptr + value.len < body.ptr + body.len;
    return inside && value.ptr[-1] == '"' && value.ptr[value.len] == '"';
}

static bool value_sound(core_str_t value, core_str_t body) {
    if (!quoted_inside(value, body) || value.len == 0 || value.len > CRED_OUT_MAX) {
        return false;
    }
    for (size_t index = 0; index < value.len; index++) {
        unsigned char symbol = (unsigned char)value.ptr[index];
        if (symbol == '\\' || symbol < FIRST_VISIBLE || symbol > LAST_VISIBLE) {
            return false;
        }
    }
    return true;
}

static void check_captured(cred_rc verdict, const cred_captured *captured, core_str_t body) {
    static const cred_captured empty;
    if (verdict != CRED_OK) {
        require(memcmp(captured, &empty, sizeof empty) == 0);
        return;
    }
    require(captured->count >= 1 && captured->count <= CRED_RULES);
    for (uint8_t index = 0; index < captured->count; index++) {
        require(value_sound(captured->values[index], body));
        require(captured->names[index].len >= 1 && captured->names[index].len <= CRED_RULE_NAME_MAX);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    cred_captured captured;
    core_str_t body = {(const char *)data + (size > 0 ? 1 : 0), size > 0 ? size - 1 : 0};
    core_str_t rules;
    cred_rc verdict;
    if (size == 0) {
        return 0;
    }
    rules = rules_from(data[0], &body);
    verdict = cred_capture(rules, body, &captured);
    require(verdict <= CRED_TWICE);
    check_captured(verdict, &captured, body);
    return 0;
}
