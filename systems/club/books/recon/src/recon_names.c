#include "systems/club/books/recon/src/recon_internal.h"

enum { KIND_WORDS = 6, REASON_WORDS = 13, UNDOCUMENTED_WORDS = 4 };

static const char *const k_kind_words[KIND_WORDS] = {"", "line", "cash", "invoice", "request", "reason"};

static const char *const k_reason_words[REASON_WORDS] = {
    "",       "fee",          "card_income", "salary",       "contributions", "owner",
    "own_transfer", "refund", "undocumented", "other", "vat", "other_tax", "count_difference",
};

static const char *const k_undocumented_words[UNDOCUMENTED_WORDS] = {"", "shift_pay", "purchase", "other"};

static core_str_t recon_no_text(void) {
    core_str_t empty = {NULL, 0};
    return empty;
}

static core_str_t word_of(const char *const *words, size_t count, uint8_t value) {
    if (value == 0 || value >= count) return recon_no_text();
    return core_str_from_cstr(words[value]);
}

static bool value_of(const char *const *words, size_t count, core_str_t name, uint8_t *value) {
    size_t position;
    if (name.ptr == NULL || name.len == 0 || value == NULL) return false;
    for (position = 1; position < count; position++) {
        if (core_str_eq(name, core_str_from_cstr(words[position]))) {
            *value = (uint8_t)position;
            return true;
        }
    }
    return false;
}

core_str_t recon_text(const recon_slice_t *slice, uint32_t match, uint8_t field) {
    const bankbook_text_ref_t *ref;
    core_str_t text;
    if (recon_match(slice, match) == NULL || field < RECON_TEXT_NOTE || field > RECON_TEXT_DISSOLVE) {
        return recon_no_text();
    }
    ref = &slice->refs[match - 1u][field - 1u];
    if (!recon_ref_complete(ref) || ref->at > (uint32_t)RECON_POOL_BYTES - ref->received) return recon_no_text();
    text.ptr = (const char *)(slice->pool + ref->at);
    text.len = ref->received;
    return text;
}

core_str_t recon_kind_name(uint8_t kind) {
    return word_of(k_kind_words, KIND_WORDS, kind);
}

bool recon_kind_from_name(core_str_t name, uint8_t *kind) {
    return value_of(k_kind_words, KIND_WORDS, name, kind);
}

core_str_t recon_reason_name(uint8_t reason) {
    return word_of(k_reason_words, REASON_WORDS, reason);
}

bool recon_reason_from_name(core_str_t name, uint8_t *reason) {
    return value_of(k_reason_words, REASON_WORDS, name, reason);
}

core_str_t recon_undocumented_name(uint8_t undocumented) {
    return word_of(k_undocumented_words, UNDOCUMENTED_WORDS, undocumented);
}

bool recon_undocumented_from_name(core_str_t name, uint8_t *undocumented) {
    return value_of(k_undocumented_words, UNDOCUMENTED_WORDS, name, undocumented);
}
