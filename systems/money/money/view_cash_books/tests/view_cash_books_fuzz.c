#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/money/money/view_cash_books/tests/view_cash_books_bench.h"
#include "systems/money/money/view_cash_books/tests/view_cash_books_model.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { TAIL_CAP = 200, FACT_MAX = 12, ORDINARY_MAX = 24, POKE_MAX = 8, KIT_EVERY = 16 };

typedef struct cursor {
    const uint8_t *data;
    size_t size;
    size_t index;
} cursor;

static const int32_t nights[] = {0, 10956, 10957, 20790, 20791, 20792, 20793, 47481, 47482, INT32_MAX, INT32_MIN, -1};
static const int32_t amounts[] = {0, 1, 100, 1500, 2000000, 2000001, INT32_MAX, INT32_MIN, -1, 50000};
static const char *const texts[] = {"", "Till", "Door till", "Lemon Stall", "a b", "\x01\x7f\xff", "\xD0\x92\xD0\xB5\xD1\x80\xD0\xB0",
                                    "0123456789012345678901234567890123456789"};
static const uint8_t small[] = {0, 1, 2, 3, 4, 5, 6, 7, 10, 11, 255};
static const uint32_t counts_pool[] = {0, 1, 2, 3, 6, 7, 100, UINT32_MAX};

static uint8_t next_byte(cursor *source) {
    return source->index < source->size ? source->data[source->index++] : 0;
}

static uint32_t next_index(cursor *source, size_t count) {
    return (uint32_t)(next_byte(source) % count);
}

static uint32_t next_word(cursor *source) {
    uint32_t value = 0;
    for (int shift = 0; shift < 32; shift += 8) value |= (uint32_t)next_byte(source) << shift;
    return value;
}

static void extreme_entry(cursor *source) {
    money_ledger_entry_added fixed = {.entry = next_byte(source) % 4u == 0 ? next_word(source) : books_ledger()->n_entries + 1u,
                                      .night = nights[next_index(source, sizeof nights / sizeof nights[0])],
                                      .amount_cents = amounts[next_index(source, sizeof amounts / sizeof amounts[0])],
                                      .recorded_by = counts_pool[next_index(source, sizeof counts_pool / sizeof counts_pool[0])],
                                      .direction = small[next_index(source, sizeof small)], .kind = small[next_index(source, sizeof small)],
                                      .category = small[next_index(source, sizeof small)], .till = small[next_index(source, sizeof small)],
                                      .counterparty_bytes = (uint16_t)(next_byte(source) % 40u),
                                      .note_bytes = (uint16_t)(next_byte(source) % 8u == 0 ? 769u : next_byte(source) % 20u),
                                      .flags = next_byte(source), .text_missing = next_byte(source) % 4u == 0 ? 1u : 0u};
    static char tail[1024];
    memset(tail, 'x', sizeof tail);
    books_clock((int64_t)next_word(source));
    books_raw given = {.kind = MONEY_LEDGER_ENTRY_ADDED, .fixed_bytes = sizeof fixed,
                       .tail_bytes = (uint32_t)fixed.counterparty_bytes + fixed.note_bytes, .fixed = &fixed, .tail = tail};
    (void)books_fold_raw(&given);
}

static void ordinary_entry(cursor *source) {
    static const char *const nights_text[] = {"2026-11-30", "2026-12-01", "2026-12-02", "2026-12-03"};
    books_entry entry = books_entry_of(nights_text[next_index(source, 4)], next_byte(source) % 2u ? LEDGER_SHARED_OUT : LEDGER_SHARED_IN,
                                       (int32_t)(next_byte(source) * 37u + 1u));
    entry.till = next_byte(source) % 5u == 0 ? LEDGER_SHARED_TILL_BOTH : 0;
    entry.kind = entry.till != 0 && entry.direction == LEDGER_SHARED_IN ? LEDGER_SHARED_KIND_INCOME : entry.kind;
    entry.person = next_byte(source) % 6u;
    entry.counterparty = texts[next_index(source, 5)];
    entry.note = texts[next_index(source, 5)];
    entry.flags = next_byte(source) % 8u == 0 ? LEDGER_SHARED_FLAG_PROVISIONAL : 0;
    (void)books_add(&entry);
}

static void ordinary_count(cursor *source) {
    static const char *const nights_text[] = {"2026-11-30", "2026-12-01", "2026-12-02", "2026-12-03"};
    books_count count = books_count_of(nights_text[next_index(source, 4)], (int32_t)(next_byte(source) * 211u));
    count.person = next_byte(source) % 6u;
    count.coins_cents = next_byte(source) % 3u == 0 ? (int32_t)next_byte(source) : 0;
    count.flags = (uint8_t)(next_byte(source) % 2u ? LEDGER_SHARED_COUNT_SETTLE : 0);
    count.note = texts[next_index(source, 5)];
    (void)books_record(&count);
}

static void ordinary_facts(cursor *source) {
    uint32_t count = next_byte(source) % ORDINARY_MAX;
    for (uint32_t slot = 0; slot < count; slot++) {
        uint8_t pick = next_byte(source) % 8u;
        if (pick < 5u) ordinary_entry(source);
        else if (pick < 7u) ordinary_count(source);
        else (void)books_void(books_ledger()->n_entries == 0 ? 1u : 1u + next_byte(source) % books_ledger()->n_entries, "gone",
                              BOOKS_ANA, 1000);
    }
}

static void sales_facts(cursor *source) {
    static const books_receipt receipts[] = {{MONEY_REG_DOOR, MONEY_RECEIPT_SALE, 1500, 0}, {MONEY_REG_BAR, MONEY_RECEIPT_REFUND, 700, 0},
                                             {MONEY_REG_BAR, MONEY_RECEIPT_SALE, 0, 900}};
    static const char *const dates[] = {"2026-11-30", "2026-12-01", "2026-12-02", "2026-12-03"};
    uint32_t count = next_byte(source) % 6u;
    for (uint32_t slot = 0; slot < count; slot++) {
        uint8_t pick = next_byte(source) % 4u;
        const char *date = dates[next_index(source, 4)];
        if (pick == 0) (void)books_totals(date, next_byte(source) * 100, next_byte(source) * 100);
        else if (pick == 1) (void)books_taken(books_local(dates[next_index(source, 4)], 12, 0));
        else (void)books_receipts(1u + slot * 8u + next_byte(source) % 3u * 100u, 1u + next_byte(source) % 3u, date, &receipts[next_index(source, 3)]);
    }
}

static void poke_entry(money_ledger_shared_ledger *ledger, cursor *source) {
    money_ledger_shared_record *record = &ledger->entries[next_byte(source) % ledger->n_entries];
    uint8_t pick = next_byte(source) % 5u;
    if (pick == 0) record->amount_cents = amounts[next_index(source, sizeof amounts / sizeof amounts[0])];
    else if (pick == 1) record->night = nights[next_index(source, sizeof nights / sizeof nights[0])];
    else if (pick == 2) record->flags = next_byte(source);
    else if (pick == 3) record->recorded_utc = (int64_t)((uint64_t)next_word(source) << 32 | next_word(source));
    else record->direction = small[next_index(source, sizeof small)];
}

static void poke_count(money_ledger_shared_count *count, cursor *source) {
    count->counted_cents = amounts[next_index(source, sizeof amounts / sizeof amounts[0])];
    count->book_cents = (int64_t)((uint64_t)next_word(source) << 32);
    count->coins_cents = amounts[next_index(source, sizeof amounts / sizeof amounts[0])];
    count->pieces[next_byte(source) % 9u] = (uint16_t)next_word(source);
}

static void pokes(cursor *source) {
    money_ledger_shared_ledger *ledger = books_ledger();
    uint32_t count = next_byte(source) % POKE_MAX;
    for (uint32_t slot = 0; slot < count && ledger->n_entries > 0 && ledger->n_entries <= LEDGER_SHARED_ENTRIES_CAP; slot++) {
        poke_entry(ledger, source);
    }
    for (uint32_t slot = 0; slot < ledger->n_counts && slot < LEDGER_SHARED_COUNTS_CAP && next_byte(source) % 2u == 0; slot++) {
        poke_count(&ledger->counts[slot], source);
    }
}

static money_answered_cash_books answered_of(cursor *source) {
    static const char *const dates[] = {"2026-11-30", "2026-12-01", "2026-12-03"};
    money_answered_cash_books answered = books_answered((uint16_t)(MONEY_TOOL_LIST_CASH_LEDGER + next_byte(source) % 5u));
    answered.first_night = next_byte(source) % 5u == 0 ? nights[next_index(source, sizeof nights / sizeof nights[0])] : books_day(dates[next_index(source, 3)]);
    answered.last_night = next_byte(source) % 5u == 0 ? nights[next_index(source, sizeof nights / sizeof nights[0])]
                                                      : (int32_t)((int64_t)answered.first_night + next_byte(source) % 6u > INT32_MAX
                                                                      ? INT32_MAX
                                                                      : (int64_t)answered.first_night + next_byte(source) % 6u);
    answered.night = next_byte(source) % 3u == 0 ? nights[next_index(source, sizeof nights / sizeof nights[0])] : answered.first_night;
    answered.night_given = next_byte(source) % 2u;
    answered.offset = next_byte(source) % 4u == 0 ? next_word(source) % 7000u : next_byte(source) % 4u;
    answered.kind = next_byte(source) % 3u == 0 ? small[next_index(source, sizeof small)] : 0;
    answered.category = next_byte(source) % 3u == 0 ? small[next_index(source, sizeof small)] : 0;
    answered.direction = next_byte(source) % 3u == 0 ? small[next_index(source, sizeof small)] : 0;
    answered.outcome = next_byte(source) % 8u == 0 ? next_byte(source) : MONEY_BOOKS_READ;
    return answered;
}

static void require(bool holds) {
    if (!holds) abort();
}

typedef struct fuzz_call {
    money_answered_cash_books answered;
    const uint8_t *tail;
    uint32_t tail_bytes;
    uint32_t reserved;
} fuzz_call;

static bool is_wording(const fuzz_call *call) {
    uint16_t tool = call->answered.call.ticket.tool;
    bool known = tool >= MONEY_TOOL_LIST_CASH_LEDGER && tool <= MONEY_TOOL_LIST_CASH_COUNTS;
    bool text = call->answered.outcome == MONEY_BOOKS_BAD_ARGUMENTS || call->answered.outcome == MONEY_BOOKS_BROKEN;
    return known && text && call->tail_bytes > 0;
}

static bool is_readable(const fuzz_call *call) {
    uint16_t tool = call->answered.call.ticket.tool;
    bool known = tool >= MONEY_TOOL_LIST_CASH_LEDGER && tool <= MONEY_TOOL_LIST_CASH_COUNTS;
    return known && call->answered.outcome == MONEY_BOOKS_READ && call->tail_bytes == 0 && model_valid_read(&call->answered);
}

static void check_reply(const fuzz_call *call, core_str_t text, bool is_error) {
    model_state state = {.ledger = books_ledger(), .sales = books_sales()};
    if (is_wording(call)) {
        require(is_error && text.len == (size_t)call->tail_bytes + 1u && memcmp(text.ptr, call->tail, call->tail_bytes) == 0);
        require(text.ptr[call->tail_bytes] == '\n');
    } else if (is_readable(call)) {
        require(!is_error);
        model_check_read(&state, &call->answered, text);
    } else {
        require(is_error && text.len == 34u && memcmp(text.ptr, "the cash ledger is not available.\n", 34) == 0);
    }
}

static void run_direct(const fuzz_call *call) {
    static books_book book;
    books_direct given = {.tail = (const char *)call->tail, .tail_bytes = call->tail_bytes};
    core_str_t text;
    bool is_error = false;
    books_direct_run(&call->answered, &given, &book);
    require(book.commits == 1u && book.reserved_kind == MONEY_CALL_REPLY);
    require(books_render_payload(book.bytes, book.reserved_bytes, &text, &is_error));
    check_reply(call, text, is_error);
}

static void run_kit(const fuzz_call *call) {
    core_str_t text;
    bool is_error = false;
    char copy[TAIL_CAP + 1];
    memcpy(copy, call->tail, call->tail_bytes);
    copy[call->tail_bytes] = 0;
    if (strlen(copy) != call->tail_bytes) return;
    require(books_deliver(&call->answered, copy, true) == EVTEST_OK);
    require(books_rendered(&text, &is_error));
    check_reply(call, text, is_error);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static uint32_t runs;
    static fuzz_call call;
    static uint8_t tail[TAIL_CAP];
    cursor source = {data, size, 0};
    if (!books_open()) abort();
    for (uint32_t slot = 0, facts = next_byte(&source) % FACT_MAX; slot < facts; slot++) extreme_entry(&source);
    ordinary_facts(&source);
    sales_facts(&source);
    pokes(&source);
    call.answered = answered_of(&source);
    call.tail_bytes = next_byte(&source) % 4u == 0 ? 1u + next_byte(&source) % TAIL_CAP : 0;
    for (uint32_t slot = 0; slot < call.tail_bytes; slot++) tail[slot] = (uint8_t)('a' + (slot + next_byte(&source)) % 26u);
    call.tail = tail;
    call.answered.text_bytes = (uint16_t)call.tail_bytes;
    runs++;
    if (runs % KIT_EVERY == 0u) run_kit(&call);
    else run_direct(&call);
    return 0;
}
