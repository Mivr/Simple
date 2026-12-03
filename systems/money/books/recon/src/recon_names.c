#include "systems/money/books/recon/src/recon_part.h"

enum { KIND_WORDS = 6, REASON_WORDS = 13, UNDOCUMENTED_WORDS = 4 };

static const char *const kind_words[KIND_WORDS] = {"", "line", "cash", "invoice", "request", "reason"};

static const char *const reason_words[REASON_WORDS] = {
    "",           "fee",    "card_income",  "salary", "contributions", "owner",           "own_transfer",
    "refund",     "undocumented", "other",  "vat",    "other_tax",     "count_difference",
};

static const char *const undocumented_words[UNDOCUMENTED_WORDS] = {"", "shift_pay", "purchase", "other"};

static core_str_t word_of(const char *const *words, size_t count, uint8_t value) {
    core_str_t empty = {NULL, 0};
    if (value == 0 || value >= count) return empty;
    return core_str_from_cstr(words[value]);
}

static bool value_of(const char *const *words, size_t count, core_str_t name, uint8_t *value) {
    if (name.ptr == NULL || name.len == 0 || value == NULL) return false;
    for (size_t position = 1; position < count; position++) {
        if (core_str_eq(name, core_str_from_cstr(words[position]))) {
            *value = (uint8_t)position;
            return true;
        }
    }
    return false;
}

core_str_t recon_kind_name(uint8_t kind) {
    return word_of(kind_words, KIND_WORDS, kind);
}

bool recon_kind_from_name(core_str_t name, uint8_t *kind) {
    return value_of(kind_words, KIND_WORDS, name, kind);
}

core_str_t recon_reason_name(uint8_t reason) {
    return word_of(reason_words, REASON_WORDS, reason);
}

bool recon_reason_from_name(core_str_t name, uint8_t *reason) {
    return value_of(reason_words, REASON_WORDS, name, reason);
}

core_str_t recon_undocumented_name(uint8_t undocumented) {
    return word_of(undocumented_words, UNDOCUMENTED_WORDS, undocumented);
}

bool recon_undocumented_from_name(core_str_t name, uint8_t *undocumented) {
    return value_of(undocumented_words, UNDOCUMENTED_WORDS, name, undocumented);
}
