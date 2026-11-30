#include <string.h>

#include "systems/club/money/ledgertool/src/ledgertool_impl.h"

enum { KIND_CATEGORIES_MAX = 6 };

typedef struct {
    uint8_t direction;
    uint8_t n_categories;
    uint8_t categories[KIND_CATEGORIES_MAX];
} kind_rule_t;

static const kind_rule_t kind_rules[LEDGER_KIND_SLOTS] = {
    {0, 0, {0}},
    {LEDGER_IN, 1, {LEDGER_CATEGORY_OPERATIONS}},
    {LEDGER_OUT, 6,
     {LEDGER_CATEGORY_OPERATIONS, LEDGER_CATEGORY_SUPPLIES, LEDGER_CATEGORY_MATERIALS,
      LEDGER_CATEGORY_DELIVERY_HANDLING, LEDGER_CATEGORY_SUPPLIER_DELIVERY, LEDGER_CATEGORY_TRANSPORT_WASTE}},
    {LEDGER_OUT, 1, {LEDGER_CATEGORY_OPERATIONS}},
    {0, 3, {LEDGER_CATEGORY_OWNER_TRANSFER, LEDGER_CATEGORY_STAFF_ADVANCE, LEDGER_CATEGORY_PASS_THROUGH}},
    {0, 1, {LEDGER_CATEGORY_COUNT_RECONCILIATION}},
    {LEDGER_IN, 1, {LEDGER_CATEGORY_OPERATIONS}},
};

static const char *const add_names[] = {"direction", "amount",   "counterparty",      "note",        "date",
                                        "kind",      "category", "till",              "replaces_entry_id",
                                        "before_count"};

typedef struct {
    bool has_night, has_kind, has_category;
    core_str_t counterparty;
} entry_draft_t;

static void copy_replaced(ledgertool_ctx_t *ctx, uint32_t replaces, ledger_entry_t *entry, entry_draft_t *draft,
                          core_str_t *note) {
    const ledger_record_t *old = ledger_entry(ctx->ledger, replaces);
    core_str_t old_note = ledger_note(ctx->texts, replaces);
    entry->replaces = replaces;
    entry->night = old->night;
    entry->direction = old->direction;
    entry->amount_cents = old->amount_cents;
    entry->kind = old->kind;
    entry->category = old->category;
    entry->till = old->till;
    draft->has_night = draft->has_kind = draft->has_category = true;
    draft->counterparty = ledger_counterparty(ctx->texts, replaces);
    if (!ledger_note_complete(ctx->texts, replaces) || old_note.len > sizeof ctx->note) return;
    memcpy(ctx->note, old_note.ptr, old_note.len);
    note->ptr = ctx->note;
    note->len = old_note.len;
}

static bool needed(ledgertool_arg_t got, const char *name, bool replacing, core_buf_t *text) {
    if (got == LEDGERTOOL_ARG_GIVEN || (got == LEDGERTOOL_ARG_ABSENT && replacing)) return true;
    return ledgertool_required(got, name, text);
}

static bool read_direction(const json_value_t *args, ledger_entry_t *entry, bool replacing, core_buf_t *text) {
    ledgertool_arg_t got = ledgertool_arg_direction(args, &entry->direction, text);
    return got != LEDGERTOOL_ARG_BAD && needed(got, "direction", replacing, text);
}

static bool read_amount(const json_value_t *args, ledger_entry_t *entry, bool replacing, core_buf_t *text) {
    int64_t cents = 0;
    ledgertool_arg_t got = ledgertool_arg_euro(args, "amount", LEDGER_ENTRY_MAX_CENTS, &cents);
    if (got == LEDGERTOOL_ARG_GIVEN && cents < 1) got = LEDGERTOOL_ARG_BAD;
    if (got == LEDGERTOOL_ARG_BAD) {
        return ledgertool_fail(text, "amount: give euro as a number from 0.01 to 20000 with at most two decimals, "
                                     "for example 45.50.");
    }
    if (got == LEDGERTOOL_ARG_GIVEN) entry->amount_cents = (int32_t)cents;
    return needed(got, "amount", replacing, text);
}

static bool read_texts(const json_value_t *args, entry_draft_t *draft, core_str_t *note, bool replacing,
                       core_buf_t *text) {
    ledgertool_arg_t got = ledgertool_arg_text(args, "counterparty", 1, LEDGER_COUNTERPARTY_MAX, &draft->counterparty);
    if (got == LEDGERTOOL_ARG_BAD) {
        return ledgertool_fail(text, "counterparty: give 1 to 32 bytes of text without line breaks (about 16 "
                                     "Cyrillic or 32 Latin letters).");
    }
    if (!needed(got, "counterparty", replacing, text)) return false;
    got = ledgertool_arg_text(args, "note", 1, LEDGER_NOTE_MAX, note);
    if (got == LEDGERTOOL_ARG_BAD) {
        return ledgertool_fail(text, "note: give 1 to 768 bytes of text without line breaks.");
    }
    return needed(got, "note", replacing, text);
}

static bool read_kind(const json_value_t *args, ledger_entry_t *entry, entry_draft_t *draft, core_buf_t *text) {
    ledgertool_arg_t got = ledgertool_arg_kind(args, &entry->kind, text);
    if (got == LEDGERTOOL_ARG_GIVEN) draft->has_kind = true;
    return got != LEDGERTOOL_ARG_BAD;
}

static bool read_category(const json_value_t *args, ledger_entry_t *entry, entry_draft_t *draft, core_buf_t *text) {
    ledgertool_arg_t got = ledgertool_arg_category(args, &entry->category, text);
    if (got == LEDGERTOOL_ARG_GIVEN) draft->has_category = true;
    return got != LEDGERTOOL_ARG_BAD;
}

static bool read_till(const json_value_t *args, ledger_entry_t *entry, core_buf_t *text) {
    return ledgertool_arg_till(args, &entry->till, text) != LEDGERTOOL_ARG_BAD;
}

static void put_kind_name(core_buf_t *text, const char *before, uint8_t kind) {
    ledgertool_put(text, before);
    ledgertool_put_str(text, ledger_kind_name(kind));
}

static bool direction_fits(const ledger_entry_t *entry, core_buf_t *text) {
    uint8_t fixed = kind_rules[entry->kind].direction;
    if (fixed == 0 || fixed == entry->direction) return true;
    put_kind_name(text, "direction: an entry of kind ", entry->kind);
    ledgertool_put(text, " is always ");
    ledgertool_put_direction(text, fixed);
    return ledgertool_fail(text, ".");
}

static bool category_fits(const ledger_entry_t *entry, core_buf_t *text) {
    const kind_rule_t *rule = &kind_rules[entry->kind];
    size_t at;
    if (entry->kind == LEDGER_KIND_TRANSFER && entry->category == 0) {
        return ledgertool_fail(text, "category: required for kind transfer: owner_transfer, staff_advance or "
                                     "pass_through.");
    }
    if (ledger_combination_ok(entry->direction, entry->kind, entry->category, LEDGER_TILL_NONE)) return true;
    put_kind_name(text, "category: an entry of kind ", entry->kind);
    ledgertool_put(text, " takes ");
    for (at = 0; at < rule->n_categories; at++) {
        if (at > 0) ledgertool_put(text, at + 1u == rule->n_categories ? " or " : ", ");
        ledgertool_put_str(text, ledger_category_name(rule->categories[at]));
    }
    return ledgertool_fail(text, ".");
}

static bool combination_fits(const ledgertool_ctx_t *ctx, ledger_entry_t *entry, const entry_draft_t *draft,
                             core_buf_t *text) {
    if (!draft->has_kind) entry->kind = entry->direction == LEDGER_OUT ? LEDGER_KIND_EXPENSE : LEDGER_KIND_INCOME;
    if (!draft->has_category) entry->category = ledger_default_category(entry->kind);
    if (entry->kind >= LEDGER_KIND_SLOTS) return ledgertool_fail(text, "kind: not a known kind.");
    if (!direction_fits(entry, text) || !category_fits(entry, text)) return false;
    if (entry->till != LEDGER_TILL_NONE && entry->kind != LEDGER_KIND_INCOME) {
        return ledgertool_fail(text, "till: only an income entry comes from a till.");
    }
    if (!draft->has_night) entry->night = ledgertool_current_night(ctx);
    return ledgertool_write_night_ok(ctx, entry->night, text);
}

static bool read_replaces(ledgertool_ctx_t *ctx, const json_value_t *args, ledger_entry_t *entry,
                          entry_draft_t *draft, core_str_t *note, core_buf_t *text) {
    uint32_t replaces = 0;
    ledgertool_arg_t got = ledgertool_arg_entry_id(ctx, args, "replaces_entry_id", &replaces, text);
    if (got == LEDGERTOOL_ARG_BAD) return false;
    if (got == LEDGERTOOL_ARG_GIVEN) copy_replaced(ctx, replaces, entry, draft, note);
    return true;
}

static bool read_fields(ledgertool_ctx_t *ctx, const json_value_t *args, ledger_entry_t *entry, entry_draft_t *draft,
                        core_str_t *note, core_buf_t *text) {
    bool replacing = entry->replaces != 0;
    ledgertool_arg_t night_got;
    if (!read_direction(args, entry, replacing, text) || !read_amount(args, entry, replacing, text)) return false;
    if (!read_texts(args, draft, note, replacing, text)) return false;
    night_got = ledgertool_arg_write_night(ctx, args, &entry->night, text);
    if (night_got == LEDGERTOOL_ARG_BAD) return false;
    if (night_got == LEDGERTOOL_ARG_GIVEN) draft->has_night = true;
    return read_kind(args, entry, draft, text) && read_category(args, entry, draft, text) &&
           read_till(args, entry, text);
}

static void fill_recorded(const ledgertool_ctx_t *ctx, ledger_entry_t *entry, core_str_t counterparty,
                          core_str_t note, bool before_count) {
    if (counterparty.len > 0) {
        memcpy(entry->counterparty, counterparty.ptr,
               counterparty.len < LEDGER_COUNTERPARTY_MAX ? counterparty.len : LEDGER_COUNTERPARTY_MAX);
    }
    entry->recorded_by = ctx->env.call->person;
    entry->recorded_utc = ledgertool_now(ctx);
    entry->flags = before_count ? LEDGER_FLAG_BEFORE_COUNT : 0;
    entry->note_len = (uint16_t)note.len;
}

bool ledgertool_entry_args(ledgertool_ctx_t *ctx, const json_value_t *args, ledger_entry_t *entry, core_str_t *note,
                           bool *before_count, core_buf_t *text) {
    entry_draft_t draft;
    memset(&draft, 0, sizeof draft);
    memset(entry, 0, sizeof *entry);
    note->ptr = ctx->note;
    note->len = 0;
    *before_count = false;
    if (!ledgertool_args_object(args, text)) return false;
    if (!ledgertool_args_known(args, add_names, sizeof add_names / sizeof add_names[0], text)) return false;
    if (!read_replaces(ctx, args, entry, &draft, note, text) || !read_fields(ctx, args, entry, &draft, note, text)) {
        return false;
    }
    if (ledgertool_arg_bool(args, "before_count", before_count, text) == LEDGERTOOL_ARG_BAD) return false;
    if (!combination_fits(ctx, entry, &draft, text)) return false;
    fill_recorded(ctx, entry, draft.counterparty, *note, *before_count);
    return true;
}
