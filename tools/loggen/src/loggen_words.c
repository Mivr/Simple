#include "tools/loggen/src/loggen_words.h"

static const char *const words[LOGGEN_WORD_COUNT] = {"Alpha", "Bravo",   "Cedar",  "Delta",  "Ember", "Fable", "Garnet", "Harbor",
                                                      "Indigo", "Juniper", "Kestrel", "Lantern", "Meadow", "Nimbus", "Orchid", "Pebble"};

static const char *const statuses[LOGGEN_STATUS_COUNT] = {"accepted", "planned", "in_progress", "implemented", "confirmed"};

static const char *const manual_items[LOGGEN_MANUAL_COUNT] = {"paper_invoices_scanned", "undocumented_reviewed", "package_sent"};

static const char *const computed_items[LOGGEN_ITEM_COUNT] = {"statements", "fiscal", "invoices", "bank_matched", "cash", "shifts"};

static const char *const currencies[LOGGEN_CURRENCY_COUNT] = {"EUR", "BGN"};

const char *loggen_word(uint64_t value) {
    return words[value % LOGGEN_WORD_COUNT];
}

const char *loggen_status(uint64_t value) {
    return statuses[value % LOGGEN_STATUS_COUNT];
}

const char *loggen_manual_item(uint64_t value) {
    return manual_items[value % LOGGEN_MANUAL_COUNT];
}

const char *loggen_computed_item(uint64_t value) {
    return computed_items[value % LOGGEN_ITEM_COUNT];
}

const char *loggen_currency(uint64_t value) {
    return currencies[value % LOGGEN_CURRENCY_COUNT];
}
