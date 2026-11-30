#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/money/ledger/tests/lgfx.h"

enum { NIGHT = 20700, VIEWS = 64 };

static lgfx_store_t g_store, g_before;
static ledger_view_t g_views[VIEWS];

typedef struct {
    int32_t night_offset;
    uint32_t import_key;
    bool checkpoint;
    uint8_t direction;
    uint8_t kind;
    uint8_t category;
    uint8_t till;
    bool provisional;
    int32_t amount_cents;
    int64_t balance_cents;
    const char *counterparty;
    const char *note;
} row_t;

static const row_t k_history[] = {
    {0, 1, false, LEDGER_IN, LEDGER_KIND_INCOME, LEDGER_CATEGORY_OPERATIONS, LEDGER_TILL_BAR, false, 30000, 80000,
     "bar cash night", "takings of the bar till"},
    {0, 2, false, LEDGER_OUT, LEDGER_KIND_EXPENSE, LEDGER_CATEGORY_SUPPLIES, 0, false, 4550, 75450, "Fruit Market",
     "lemons, limes and mint"},
    {1, 1, false, LEDGER_OUT, LEDGER_KIND_EXPENSE, LEDGER_CATEGORY_OPERATIONS, 0, false, 8000, 67450, "Crew Member A",
     ""},
    {1, 2, false, LEDGER_OUT, LEDGER_KIND_TRANSFER, LEDGER_CATEGORY_PASS_THROUGH, 0, false, 0, 67450, "Bank Deposit",
     "not in the cash: 200.00 EUR; paid straight into the bank"},
    {1, 3, false, LEDGER_IN, LEDGER_KIND_INCOME, LEDGER_CATEGORY_OPERATIONS, LEDGER_TILL_DOOR, true, 12000, 79450,
     "door cash", "before the Z report"},
    {2, 1, true, 0, 0, 0, 0, false, 79000, 79000, "", "counted by Example Person: counted twice"},
    {2, 2, false, LEDGER_OUT, LEDGER_KIND_REFUND, LEDGER_CATEGORY_OPERATIONS, 0, false, 1500, 77500, "Guest Refund",
     "ticket bought twice"},
    {2, 3, true, 0, 0, 0, 0, false, 77500, 77500, "", "counted by Example Person: recount"},
    {3, 1, false, LEDGER_IN, LEDGER_KIND_TRANSFER, LEDGER_CATEGORY_OWNER_TRANSFER, 0, true, 10000, 87500,
     "Owner Float", "float for the weekend, day unsure"},
    {3, 2, true, 0, 0, 0, 0, true, 87600, 87600, "", ""},
};

enum { HISTORY_ROWS = sizeof k_history / sizeof k_history[0], OPENING_CENTS = 50000 };

static ledger_entry_t opening(void) {
    ledger_entry_t entry = lgfx_imported(LEDGER_IN, OPENING_CENTS, NIGHT, 0);
    entry.kind = LEDGER_KIND_OPENING;
    lgfx_set_text(entry.counterparty, sizeof entry.counterparty, "");
    return entry;
}

static void put_note(uint8_t field, int32_t night, uint32_t key, const char *note) {
    uint8_t owner[TEXTPARTS_OWNER_BYTES];
    lgfx_owner_import(owner, night, key);
    (void)lgfx_send_note(&g_store, owner, field, note);
}

static void put_row_entry(const row_t *row) {
    ledger_entry_t entry = lgfx_imported(row->direction, row->amount_cents, NIGHT + row->night_offset, row->import_key);
    entry.kind = row->kind;
    entry.category = row->category;
    entry.till = row->till;
    entry.flags = row->provisional ? LEDGER_FLAG_PROVISIONAL : 0;
    entry.note_len = (uint16_t)strlen(row->note);
    lgfx_set_text(entry.counterparty, sizeof entry.counterparty, row->counterparty);
    (void)lgfx_import(&g_store, &entry);
    put_note(LEDGER_TEXT_IMPORTED_ENTRY_NOTE, entry.night, entry.import_key, row->note);
}

static void put_row_count(const row_t *row) {
    ledger_count_t count = lgfx_imported_count(NIGHT + row->night_offset, row->import_key, row->amount_cents);
    count.flags = (uint8_t)(count.flags | (row->provisional ? LEDGER_COUNT_PROVISIONAL : 0));
    count.note_len = (uint16_t)strlen(row->note);
    (void)lgfx_record(&g_store, &count);
    put_note(LEDGER_TEXT_IMPORTED_COUNT_NOTE, count.night, count.import_key, row->note);
}

static size_t import_history(void) {
    ledger_entry_t first = opening();
    size_t row, rejected_before = g_store.ledger.n_rejected;
    (void)lgfx_import(&g_store, &first);
    for (row = 0; row < HISTORY_ROWS; row++) {
        if (k_history[row].checkpoint) {
            put_row_count(&k_history[row]);
        } else {
            put_row_entry(&k_history[row]);
        }
    }
    return g_store.ledger.n_rejected - rejected_before;
}

static int64_t balance_after_entry(uint32_t entry) {
    ledger_filter_t filter = lgfx_everything();
    size_t matched = 0, written = ledger_lines(&g_store.ledger, &filter, 0, g_views, VIEWS, &matched), slot;
    for (slot = 0; slot < written; slot++) {
        if (g_views[slot].entry == entry) return g_views[slot].balance_cents;
    }
    return INT64_MIN;
}

static int64_t balance_of_checkpoint(const row_t *row) {
    uint32_t count = ledger_imported_count(&g_store.ledger, NIGHT + row->night_offset, row->import_key);
    const ledger_count_t *recorded = ledger_count(&g_store.ledger, count);
    if (recorded == NULL) return INT64_MIN;
    if (recorded->correction_entry == 0) return recorded->book_cents;
    return balance_after_entry(recorded->correction_entry);
}

static int64_t balance_of_row(const row_t *row) {
    if (row->checkpoint) return balance_of_checkpoint(row);
    return balance_after_entry(ledger_imported_entry(&g_store.ledger, NIGHT + row->night_offset, row->import_key));
}

static void t_an_invented_history_reproduces_its_balance_column(ctest_t *t) {
    size_t row, mismatches = 0;
    lgfx_reset(&g_store);
    CHECK_EQ_U64(t, import_history(), 0);
    for (row = 0; row < HISTORY_ROWS; row++) {
        if (balance_of_row(&k_history[row]) != k_history[row].balance_cents) mismatches++;
    }
    CHECK_EQ_U64(t, mismatches, 0);
    CHECK_EQ_U64(t, g_store.ledger.n_counts, 3);
    CHECK_EQ_U64(t, g_store.ledger.n_entries, 1 + 7 + 2);
    CHECK_EQ_I64(t, ledger_balance(&g_store.ledger), 87600);
    CHECK_EQ_I64(t, ledger_count(&g_store.ledger, 1)->book_cents, 79450);
    CHECK(t, lgfx_str_is(ledger_note(&g_store.texts, 2), "takings of the bar till"));
    CHECK(t, lgfx_str_is(ledger_count_note(&g_store.texts, 1), "counted by Example Person: counted twice"));
}

static void t_importing_the_history_again_appends_nothing(ctest_t *t) {
    size_t log_before;
    lgfx_reset(&g_store);
    CHECK_EQ_U64(t, import_history(), 0);
    g_before = g_store;
    lgfx_log_reset();
    CHECK_EQ_U64(t, import_history(), 0);
    log_before = lgfx_log_size();
    CHECK_EQ_U64(t, log_before, 0);
    CHECK_EQ_MEM(t, &g_store, sizeof g_store, &g_before, sizeof g_before);
}

static void t_an_imported_entry_carries_the_imported_flag_and_no_person(ctest_t *t) {
    ledger_entry_t entry = lgfx_imported(LEDGER_OUT, 1200, NIGHT, 3), added;
    lgfx_reset(&g_store);
    entry.flags = LEDGER_FLAG_PROVISIONAL;
    CHECK_EQ_U64(t, lgfx_import(&g_store, &entry), 1);
    added = lgfx_added(lgfx_fact(0));
    CHECK_EQ_U64(t, added.flags, LEDGER_FLAG_IMPORTED | LEDGER_FLAG_PROVISIONAL);
    CHECK_EQ_U64(t, added.recorded_by, 0);
    CHECK_EQ_U64(t, ledger_imported_entry(&g_store.ledger, NIGHT, 3), 1);
    CHECK_EQ_U64(t, ledger_imported_entry(&g_store.ledger, NIGHT, 4), 0);
    CHECK_EQ_U64(t, ledger_imported_entry(&g_store.ledger, NIGHT + 1, 3), 0);
}

static void t_a_changed_import_of_the_same_row_is_refused(ctest_t *t) {
    ledger_entry_t entry = lgfx_imported(LEDGER_OUT, 1200, NIGHT, 3), changed;
    lgfx_reset(&g_store);
    entry.note_len = 10;
    CHECK_EQ_U64(t, lgfx_import(&g_store, &entry), 1);
    changed = entry;
    changed.amount_cents = 1300;
    CHECK_EQ_U64(t, lgfx_refusal(&g_store, LEDGER_PUT_IMPORTED_ENTRY, &changed, sizeof changed),
                 LEDGER_REJECT_IMPORT_CHANGED);
    changed = entry;
    changed.counterparty[0] = 'M';
    CHECK_EQ_U64(t, lgfx_refusal(&g_store, LEDGER_PUT_IMPORTED_ENTRY, &changed, sizeof changed),
                 LEDGER_REJECT_IMPORT_CHANGED);
    changed = entry;
    changed.note_len = 11;
    CHECK_EQ_U64(t, lgfx_refusal(&g_store, LEDGER_PUT_IMPORTED_ENTRY, &changed, sizeof changed),
                 LEDGER_REJECT_IMPORT_CHANGED);
    changed = entry;
    changed.flags = LEDGER_FLAG_PROVISIONAL;
    CHECK_EQ_U64(t, lgfx_refusal(&g_store, LEDGER_PUT_IMPORTED_ENTRY, &changed, sizeof changed),
                 LEDGER_REJECT_IMPORT_CHANGED);
    CHECK_EQ_U64(t, lgfx_rejected(lgfx_fact(0)).import_key, 3);
    CHECK_EQ_U64(t, g_store.ledger.n_entries, 1);
}

static uint8_t import_refusal(const ledger_entry_t *entry) {
    return lgfx_refusal(&g_store, LEDGER_PUT_IMPORTED_ENTRY, entry, sizeof *entry);
}

static void t_import_fields_are_checked(ctest_t *t) {
    ledger_entry_t entry = lgfx_imported(LEDGER_IN, 1200, NIGHT, 0);
    lgfx_reset(&g_store);
    CHECK_EQ_U64(t, import_refusal(&entry), LEDGER_REJECT_BAD_FIELD);
    entry.import_key = 1;
    entry.recorded_by = 3;
    CHECK_EQ_U64(t, import_refusal(&entry), LEDGER_REJECT_BAD_FIELD);
    entry.recorded_by = 0;
    entry.recorded_utc = 5;
    CHECK_EQ_U64(t, import_refusal(&entry), LEDGER_REJECT_BAD_FIELD);
    entry.recorded_utc = 0;
    entry.replaces = 1;
    CHECK_EQ_U64(t, import_refusal(&entry), LEDGER_REJECT_BAD_FIELD);
    entry.replaces = 0;
    entry.flags = LEDGER_FLAG_BEFORE_COUNT;
    CHECK_EQ_U64(t, import_refusal(&entry), LEDGER_REJECT_BAD_FIELD);
    entry.flags = 0;
    entry.night = LEDGER_NIGHT_MAX + 1;
    CHECK_EQ_U64(t, import_refusal(&entry), LEDGER_REJECT_BAD_NIGHT);
    entry.night = LEDGER_NIGHT_MAX;
    entry.amount_cents = -1;
    CHECK_EQ_U64(t, import_refusal(&entry), LEDGER_REJECT_BAD_AMOUNT);
    entry.amount_cents = 0;
    CHECK_EQ_U64(t, lgfx_import(&g_store, &entry), 1);
}

static void t_a_key_of_zero_is_only_for_an_opening_into_an_empty_ledger(ctest_t *t) {
    ledger_entry_t first = opening(), keyed = opening(), other = lgfx_imported(LEDGER_IN, 100, NIGHT, 1);
    lgfx_reset(&g_store);
    keyed.import_key = 5;
    CHECK_EQ_U64(t, import_refusal(&keyed), LEDGER_REJECT_BAD_FIELD);
    CHECK_EQ_U64(t, lgfx_import(&g_store, &first), 1);
    CHECK_EQ_U64(t, lgfx_send(&g_store, LEDGER_PUT_IMPORTED_ENTRY, &first, sizeof first), 0);
    first.amount_cents++;
    CHECK_EQ_U64(t, import_refusal(&first), LEDGER_REJECT_IMPORT_CHANGED);
    lgfx_reset(&g_store);
    CHECK_EQ_U64(t, lgfx_import(&g_store, &other), 1);
    CHECK_EQ_U64(t, import_refusal(&first), LEDGER_REJECT_NOT_EMPTY);
}

static void t_an_imported_entry_cannot_go_before_a_count(ctest_t *t) {
    ledger_count_t count = lgfx_imported_count(NIGHT + 1, 1, 0);
    ledger_entry_t entry = lgfx_imported(LEDGER_OUT, 100, NIGHT, 1);
    lgfx_reset(&g_store);
    CHECK_EQ_U64(t, lgfx_record(&g_store, &count), 1);
    CHECK_EQ_U64(t, import_refusal(&entry), LEDGER_REJECT_BEFORE_COUNT);
    entry.night = NIGHT + 1;
    CHECK_EQ_U64(t, lgfx_import(&g_store, &entry), 1);
}

static void t_an_imported_count_books_an_imported_correction_once(ctest_t *t) {
    ledger_count_t count = lgfx_imported_count(NIGHT, 1, 900);
    ledger_entry_t entry = lgfx_imported(LEDGER_IN, 1000, NIGHT, 1), correction;
    lgfx_reset(&g_store);
    CHECK_EQ_U64(t, lgfx_import(&g_store, &entry), 1);
    CHECK_EQ_U64(t, lgfx_record(&g_store, &count), 1);
    CHECK_EQ_U64(t, lgfx_counted(lgfx_fact(0)).flags, LEDGER_COUNT_SETTLE | LEDGER_COUNT_IMPORTED);
    correction = lgfx_added(lgfx_fact(1));
    CHECK_EQ_U64(t, correction.flags, LEDGER_FLAG_FROM_COUNT | LEDGER_FLAG_IMPORTED);
    CHECK_EQ_U64(t, correction.recorded_by, 0);
    CHECK_EQ_I64(t, correction.recorded_utc, 0);
    CHECK_EQ_U64(t, correction.import_key, 0);
    CHECK_EQ_U64(t, ledger_imported_entry(&g_store.ledger, NIGHT, 0), 0);
    CHECK_EQ_U64(t, ledger_imported_count(&g_store.ledger, NIGHT, 1), 1);
    CHECK_EQ_U64(t, lgfx_add_cash(&g_store, LEDGER_IN, 500, NIGHT + 2), 3);
    g_before = g_store;
    CHECK_EQ_U64(t, lgfx_send(&g_store, LEDGER_PUT_IMPORTED_COUNT, &count, sizeof count), 0);
    CHECK_EQ_MEM(t, &g_store, sizeof g_store, &g_before, sizeof g_before);
}

static void t_a_changed_or_malformed_imported_count_is_refused(ctest_t *t) {
    ledger_count_t count = lgfx_imported_count(NIGHT, 1, 900), changed;
    lgfx_reset(&g_store);
    count.flags |= LEDGER_COUNT_PROVISIONAL;
    CHECK_EQ_U64(t, lgfx_record(&g_store, &count), 1);
    changed = count;
    changed.counted_cents = 901;
    CHECK_EQ_U64(t, lgfx_refusal(&g_store, LEDGER_PUT_IMPORTED_COUNT, &changed, sizeof changed),
                 LEDGER_REJECT_IMPORT_CHANGED);
    changed = count;
    changed.flags = LEDGER_COUNT_SETTLE;
    CHECK_EQ_U64(t, lgfx_refusal(&g_store, LEDGER_PUT_IMPORTED_COUNT, &changed, sizeof changed),
                 LEDGER_REJECT_IMPORT_CHANGED);
    changed = count;
    changed.note_len = 4;
    CHECK_EQ_U64(t, lgfx_refusal(&g_store, LEDGER_PUT_IMPORTED_COUNT, &changed, sizeof changed),
                 LEDGER_REJECT_IMPORT_CHANGED);
    changed = count;
    changed.import_key = 0;
    CHECK_EQ_U64(t, lgfx_refusal(&g_store, LEDGER_PUT_IMPORTED_COUNT, &changed, sizeof changed),
                 LEDGER_REJECT_BAD_FIELD);
    changed = count;
    changed.recorded_by = LGFX_PERSON;
    CHECK_EQ_U64(t, lgfx_refusal(&g_store, LEDGER_PUT_IMPORTED_COUNT, &changed, sizeof changed),
                 LEDGER_REJECT_BAD_FIELD);
    CHECK_EQ_U64(t, g_store.ledger.n_counts, 1);
}

CTEST_SUITE("ledger_import",
    {"an_invented_history_reproduces_its_balance_column", t_an_invented_history_reproduces_its_balance_column},
    {"importing_the_history_again_appends_nothing", t_importing_the_history_again_appends_nothing},
    {"an_imported_entry_carries_the_imported_flag_and_no_person",
     t_an_imported_entry_carries_the_imported_flag_and_no_person},
    {"a_changed_import_of_the_same_row_is_refused", t_a_changed_import_of_the_same_row_is_refused},
    {"import_fields_are_checked", t_import_fields_are_checked},
    {"a_key_of_zero_is_only_for_an_opening_into_an_empty_ledger",
     t_a_key_of_zero_is_only_for_an_opening_into_an_empty_ledger},
    {"an_imported_entry_cannot_go_before_a_count", t_an_imported_entry_cannot_go_before_a_count},
    {"an_imported_count_books_an_imported_correction_once", t_an_imported_count_books_an_imported_correction_once},
    {"a_changed_or_malformed_imported_count_is_refused", t_a_changed_or_malformed_imported_count_is_refused})
