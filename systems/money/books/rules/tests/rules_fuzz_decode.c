#include <stdlib.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/catalog/books_catalog.h"
#include "systems/money/books/rules/tests/rules_fuzz.h"
#include "systems/money/invoices/catalog/invoices_limits.h"
#include "systems/money/shared/money_ledger_shared/money_ledger_shared.h"

enum { FUZZ_BASE_DAY = 20758, FUZZ_NOON_S = 43200, FUZZ_OFFSET_S = 7200, FUZZ_EXTREME_FROM = 0xF8 };

static const int64_t cents_table[16] = {30, -30, 300, -300, 500, -500, 501, -501, 1000, -1000, 2500, -2500, 1200, -1200, 0, 400};
static const int64_t cents_extremes[8] = {INT64_MAX, INT64_MIN, INT64_MIN + 1, INT64_MAX - 1,
                                          BOOKS_AMOUNT_MAX_CENTS, -BOOKS_AMOUNT_MAX_CENTS, 1, -1};
static const int32_t small_table[8] = {30, 300, 500, 501, 1000, 2500, 1200, 400};
static const int32_t small_extremes[4] = {INT32_MAX, INT32_MIN, 0, -500};
static const int32_t day_extremes[8] = {INT32_MIN, INT32_MAX, INT32_MAX - 2, INT32_MIN + 1, 0, 1, 36524, -1};
static const uint8_t categories[4] = {LEDGER_SHARED_CATEGORY_SUPPLIES, LEDGER_SHARED_CATEGORY_STAFF_ADVANCE,
                                      LEDGER_SHARED_CATEGORY_PASS_THROUGH, LEDGER_SHARED_CATEGORY_COUNT_RECONCILIATION};

void rules_fuzz_require(bool holds) {
    if (!holds) abort();
}

uint8_t fuzz_take(fuzz_reader *reader) {
    return reader->position < reader->size ? reader->data[reader->position++] : 0;
}

static int64_t fuzz_cents(uint8_t byte) {
    return byte >= FUZZ_EXTREME_FROM ? cents_extremes[byte % 8u] : cents_table[byte % 16u];
}

static int32_t fuzz_small(uint8_t byte) {
    return byte >= FUZZ_EXTREME_FROM ? small_extremes[byte % 4u] : small_table[byte % 8u];
}

static int32_t fuzz_day(uint8_t byte) {
    return byte >= FUZZ_EXTREME_FROM ? day_extremes[byte % 8u] : FUZZ_BASE_DAY + (int32_t)(byte % 40u) - 5;
}

static int64_t fuzz_allocated(uint8_t byte, int64_t full) {
    static const int64_t extremes[3] = {INT64_MAX, INT64_MIN, 7};
    uint8_t choice = byte % 8u;
    if (choice == 3) return full;
    if (choice == 4) return full / 2;
    return choice >= 5 ? extremes[choice - 5u] : 0;
}

static void fuzz_line(fuzz_reader *reader, model_line *line) {
    uint8_t shape = fuzz_take(reader), flags = fuzz_take(reader), seq = fuzz_take(reader);
    line->account = (uint8_t)(1u + shape % 3u);
    line->kind = (uint8_t)(1u + (shape / 3u) % 8u);
    line->day = fuzz_day(fuzz_take(reader));
    line->cents = fuzz_cents(fuzz_take(reader));
    line->voided = (uint8_t)(flags & 1u);
    line->aggregate = (uint8_t)((flags >> 1) & 1u);
    line->unbalanced = (uint8_t)((flags >> 2) & 1u);
    line->reference = (uint8_t)((flags >> 3) % MODEL_TEXTS);
    line->party = (uint8_t)((flags >> 6) % MODEL_PARTIES);
    line->allocated = fuzz_allocated(fuzz_take(reader), line->cents);
    line->seq = (uint16_t)(seq % 4u);
    line->value_day = fuzz_day((uint8_t)(seq >> 2));
}

static void fuzz_entry(fuzz_reader *reader, model_entry *entry) {
    uint8_t shape = fuzz_take(reader), flags = fuzz_take(reader);
    entry->night = fuzz_day(fuzz_take(reader));
    entry->amount = fuzz_small(fuzz_take(reader));
    entry->kind = (uint8_t)(1u + shape % 6u);
    entry->category = categories[(shape / 6u) % 4u];
    entry->outgoing = (uint8_t)((flags & 1u) == 0);
    entry->voided = (uint8_t)((flags >> 1) % 8u == 0);
    entry->unbalanced = (uint8_t)((flags >> 4) & 1u);
    entry->allocated = fuzz_allocated((uint8_t)(flags >> 5), entry->outgoing ? -(int64_t)entry->amount : entry->amount);
}

static void fuzz_invoice(fuzz_reader *reader, const model_world *world, model_invoice *invoice) {
    uint8_t shape = fuzz_take(reader), link = fuzz_take(reader), age = fuzz_take(reader);
    invoice->gross = fuzz_small(fuzz_take(reader));
    invoice->kind = (uint8_t)(1u + shape % 4u);
    invoice->number = (uint8_t)((shape / 4u) % MODEL_NUMBERS);
    invoice->iban = (uint8_t)((shape / 24u) % MODEL_PARTIES);
    invoice->day = FUZZ_BASE_DAY - 60 + (int32_t)(age % 64u);
    invoice->link = (uint8_t)(link % 3u == 1u ? INVOICES_PAID_BY_LEDGER : (link % 3u == 2u ? INVOICES_PAID_BY_REQUEST : 0u));
    invoice->link_ref = 1u + (uint32_t)(link / 3u) % 8u;
    invoice->allocated = fuzz_allocated((uint8_t)(age >> 6), model_gross(invoice));
    (void)world;
}

static void fuzz_anchor(const model_world *world, uint8_t pick, uint8_t when, model_request *request) {
    static const int32_t back[8] = {0, 1, 15, 29, 30, 31, 30, -1};
    const model_line *anchor;
    if (world->n_lines == 0) return;
    anchor = &world->lines[(pick >> 4) % world->n_lines];
    if ((pick & 8u) != 0 && anchor->cents < 0 && anchor->cents > INT32_MIN) request->amount = (int32_t)-anchor->cents;
    if ((when & 1u) == 0 || anchor->day < FUZZ_BASE_DAY - 100 || anchor->day > FUZZ_BASE_DAY + 100) return;
    request->utc = eutime_local_to_utc(anchor->day - back[(when >> 1) % 8u], FUZZ_NOON_S, FUZZ_OFFSET_S);
    request->iban = anchor->party;
}

static void fuzz_request(fuzz_reader *reader, const model_world *world, model_request *request) {
    uint8_t shape = fuzz_take(reader), when = fuzz_take(reader), pick = fuzz_take(reader);
    request->amount = fuzz_small(pick);
    request->status = (uint8_t)(shape % 5u);
    request->iban = (uint8_t)((shape / 5u) % MODEL_PARTIES);
    request->iban_len = (uint8_t)((shape / 15u) % 8u == 0 ? MODEL_IBAN_BAD : 0u);
    request->matched = (uint8_t)(shape / 120u);
    request->utc = eutime_local_to_utc(FUZZ_BASE_DAY - 40 + (int32_t)(when % 80u), FUZZ_NOON_S, FUZZ_OFFSET_S);
    fuzz_anchor(world, pick, when, request);
    if (when >= FUZZ_EXTREME_FROM) request->utc = when % 2u == 0 ? INT64_MAX : INT64_MIN;
    request->allocated = fuzz_allocated(fuzz_take(reader), request->amount);
}

static void fuzz_drafted(fuzz_reader *reader, model_drafted *drafted) {
    uint8_t shape = fuzz_take(reader);
    drafted->kind = (uint8_t)(1u + shape % 4u);
    drafted->ref = 1u + (uint32_t)(shape / 4u) % 6u;
    drafted->cents = fuzz_cents(fuzz_take(reader));
}

static void fuzz_range(uint8_t flags, model_range *range) {
    range->from_day = FUZZ_BASE_DAY;
    range->to_day = FUZZ_BASE_DAY + 29;
    if ((flags & 2u) != 0) {
        range->from_day = INT32_MIN;
        range->to_day = INT32_MAX;
    }
    range->account = (uint8_t)((flags >> 2) % 4u);
    range->source = (flags & 16u) != 0 ? BOOKS_FROM_CASH : ((flags & 32u) != 0 ? 0 : BOOKS_FROM_BANK);
}

void fuzz_decode(fuzz_reader *reader, model_world *world, model_range *range) {
    uint8_t flags, kinds;
    memset(world, 0, sizeof *world);
    world->n_lines = fuzz_take(reader) % (MODEL_LINES + 1u);
    world->n_entries = fuzz_take(reader) % (MODEL_ENTRIES + 1u);
    world->n_invoices = fuzz_take(reader) % (MODEL_INVOICES + 1u);
    world->n_requests = fuzz_take(reader) % (MODEL_REQUESTS + 1u);
    world->n_draft = fuzz_take(reader) % (MODEL_DRAFT + 1u);
    flags = fuzz_take(reader);
    kinds = fuzz_take(reader);
    world->draft_used = (flags & 1u) != 0;
    fuzz_range(flags, range);
    for (uint32_t account = 0; account < MODEL_ACCOUNTS; account++) {
        world->account_kind[account] = ((kinds >> account) & 1u) != 0 ? BOOKS_ACCOUNT_ACQUIRER_WALLET : BOOKS_ACCOUNT_BANK;
    }
    for (uint32_t place = 0; place < world->n_lines; place++) fuzz_line(reader, &world->lines[place]);
    for (uint32_t place = 0; place < world->n_entries; place++) fuzz_entry(reader, &world->entries[place]);
    for (uint32_t place = 0; place < world->n_invoices; place++) fuzz_invoice(reader, world, &world->invoices[place]);
    for (uint32_t place = 0; place < world->n_requests; place++) fuzz_request(reader, world, &world->requests[place]);
    for (uint32_t place = 0; place < world->n_draft; place++) fuzz_drafted(reader, &world->draft[place]);
}
