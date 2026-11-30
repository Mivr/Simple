#include "systems/club/money/ledger/ledger.h"

static core_str_t ledger_no_name(void) {
    core_str_t empty = {NULL, 0};
    return empty;
}

core_str_t ledger_kind_name(uint8_t kind) {
    (void)kind;
    return ledger_no_name();
}

bool ledger_kind_from_name(core_str_t name, uint8_t *kind) {
    (void)name;
    (void)kind;
    return false;
}

core_str_t ledger_category_name(uint8_t category) {
    (void)category;
    return ledger_no_name();
}

bool ledger_category_from_name(core_str_t name, uint8_t *category) {
    (void)name;
    (void)category;
    return false;
}

uint8_t ledger_default_category(uint8_t kind) {
    (void)kind;
    return 0;
}

bool ledger_combination_ok(uint8_t direction, uint8_t kind, uint8_t category, uint8_t till) {
    (void)direction;
    (void)kind;
    (void)category;
    (void)till;
    return false;
}
