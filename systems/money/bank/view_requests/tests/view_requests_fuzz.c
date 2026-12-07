#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/bank/view_requests/tests/view_requests_bench.h"
#include "systems/money/bank/view_requests/tests/view_requests_model.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { TAIL_CAP = 150, PEOPLE_MAX = 6, REQUESTS_MAX = 24, HEAVY_EVERY = 211, HEAVY_COUNT = 70, POKE_MAX = 10 };

typedef struct cursor {
    const uint8_t *data;
    size_t size;
    size_t index;
} cursor;

static const char *const names[] = {"", "Ana Petrova", "Boris Kolev", "x|y\x01\x7f\xff", "A very long name of a person who works here and is listed"};
static const char *const labels[] = {"", "Ice supplier", "Sound rental", "\x01\x7f\xff abc", "A very long friendly name of a beneficiary 12345"};
static const char *const reasons[] = {"Ice", "Sound rental for the night", "\x01 tab\there \x7f\xc3\xa9\xff", "pipe | and | bars"};
static const char heavy_reason[] =
    "A reason that is long enough to fill a good part of the line budget, repeated twice: A reason that is long enough to fill a good part of it!";
static const char *const dates[] = {"2026-11-27", "2026-11-30", "2026-12-01", "2026-12-05", "2027-01-15"};
static const int64_t wide[] = {0, 1, -1, INT64_MAX, INT64_MIN, 86400000000, INT32_MAX, INT32_MIN};
static const int32_t amounts[] = {1, 100, 1250, 9000, 10000000, 10000001, INT32_MAX, INT32_MIN, 0, -5};
static const uint8_t small[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 16, 35, 77, 255};

static uint8_t next_byte(cursor *source) {
    return source->index < source->size ? source->data[source->index++] : 0;
}

static uint32_t next_pick(cursor *source, size_t count) {
    return (uint32_t)(next_byte(source) % count);
}

static uint32_t next_word(cursor *source) {
    uint32_t value = 0;
    for (int shift = 0; shift < 32; shift += 8) value |= (uint32_t)next_byte(source) << shift;
    return value;
}

static int64_t wide_of(cursor *source) {
    if (next_byte(source) % 3u == 0) return wide[next_pick(source, sizeof wide / sizeof wide[0])];
    return (int64_t)((uint64_t)next_word(source) << 32 | next_word(source));
}

static uint8_t small_of(cursor *source) {
    return small[next_pick(source, sizeof small)];
}

static const char *iban_of(cursor *source) {
    const char *const ibans[] = {rqb_ice_iban, rqb_sound_iban, rqb_other_iban};
    return ibans[next_pick(source, 3)];
}

static void seed_people(cursor *source, bool heavy) {
    uint32_t count = next_byte(source) % PEOPLE_MAX;
    if (heavy) {
        (void)rqb_person(1, "Ana Petrova-Ivanova-Kolev-Georgieva-Dimitrova-Stoyanova-Long");
        (void)rqb_payee(rqb_ice_id, rqb_ice_iban, labels[4], "Registered name of the beneficiary, long, 52 chars!!");
        return;
    }
    for (uint32_t number = 1; number <= count; number++) (void)rqb_person(number, names[next_pick(source, 5)]);
}

static void seed_payees(cursor *source) {
    const char *const accounts[] = {rqb_ice_id, rqb_sound_id};
    const char *const bank_ibans[] = {rqb_ice_iban, rqb_sound_iban};
    uint32_t count = next_byte(source) % 3u;
    for (uint32_t slot = 0; slot < count; slot++) {
        uint32_t pick = next_pick(source, 2);
        (void)rqb_payee(accounts[pick], bank_ibans[pick], labels[next_pick(source, 5)], labels[next_pick(source, 5)]);
        if (next_byte(source) % 3u == 0) (void)rqb_payee_flagged(accounts[pick], bank_ibans[pick], BANK_BENEFICIARY_ARCHIVED);
    }
}

static void seed_request(cursor *source, uint32_t slot, bool heavy) {
    rqb_new made = {.person = next_byte(source) % 8u, .iban = iban_of(source), .due = dates[next_pick(source, 5)],
                    .reason = reasons[next_pick(source, 4)], .cents = amounts[next_pick(source, 5)]};
    if (heavy) made.person = 1;
    if (heavy) made.cents = 100 + (int32_t)slot;
    if (heavy) made.reason = heavy_reason;
    if (heavy) made.iban = rqb_ice_iban;
    if (!rqb_add(&made)) return;
    if (heavy) (void)rqb_mark(slot + 1u, 1, dates[next_pick(source, 5)]);
    else if (next_byte(source) % 4u == 0) (void)rqb_mark(slot + 1u, next_byte(source) % 8u, dates[next_pick(source, 5)]);
    else if (next_byte(source) % 5u == 0) (void)rqb_cancel(slot + 1u, next_byte(source) % 8u);
}

static void seed_invoices(cursor *source, uint32_t requests) {
    uint32_t count = next_byte(source) % 20u;
    for (uint32_t slot = 0; slot < count; slot++) {
        uint32_t invoice = rqb_invoice(amounts[next_pick(source, 5)], next_byte(source) % 4u == 0 ? INVOICES_KIND_CREDIT_NOTE : INVOICES_KIND_INVOICE);
        if (invoice != 0u && requests > 0u && next_byte(source) % 2u == 0) (void)rqb_link(invoice, 1u + next_byte(source) % requests);
    }
}

static uint32_t seed_requests(cursor *source, bool heavy) {
    uint32_t count = heavy ? HEAVY_COUNT : next_byte(source) % REQUESTS_MAX;
    for (uint32_t slot = 0; slot < count; slot++) seed_request(source, slot, heavy);
    return count;
}

static void poke_record_time(money_bank_request *record, cursor *source, uint8_t pick) {
    if (pick == 4u) record->requested_utc = wide_of(source);
    else if (pick == 5u) record->closed_utc = wide_of(source);
    else if (pick == 6u) record->paid_day = (int32_t)wide_of(source);
    else record->closed_by = next_word(source) % 9u;
}

static void poke_request(cursor *source) {
    money_bank_bank *bank = rqb_bank();
    uint32_t used = bank->n_requests < BANK_REQUESTS_MAX ? bank->n_requests : 0;
    money_bank_request *record = &bank->request[used > 0u ? next_word(source) % used : 0];
    uint8_t pick = next_byte(source) % 8u;
    if (used == 0u) return;
    if (pick == 0u) record->status = small_of(source);
    else if (pick == 1u) record->due_day = (int32_t)wide_of(source);
    else if (pick == 2u) record->amount_cents = amounts[next_pick(source, 10)];
    else if (pick == 3u) record->iban_len = small_of(source);
    else poke_record_time(record, source, pick);
}

static void poke_reason(cursor *source) {
    payreq_reasons *held = rqb_reasons();
    payreq_reason_slot *slot = &held->slot[next_word(source) % BANK_REQUESTS_MAX];
    uint8_t pick = next_byte(source) % 3u;
    if (pick == 0u) slot->held = small_of(source);
    else if (pick == 1u) slot->offset = next_word(source);
    else slot->len = (uint16_t)next_word(source);
}

static void pokes(cursor *source) {
    uint32_t count = next_byte(source) % POKE_MAX;
    if (next_byte(source) % 32u == 0) rqb_bank()->n_requests = next_word(source);
    for (uint32_t slot = 0; slot < count; slot++) {
        if (next_byte(source) % 4u == 0) poke_reason(source);
        else poke_request(source);
    }
}

static void answered_list(cursor *source, bank_answered_requests *answered) {
    answered->status = next_byte(source) % 8u == 0 ? small_of(source) : next_byte(source) % 4u;
    answered->request = next_byte(source) % 3u == 0 ? 1u + next_byte(source) % REQUESTS_MAX : 0;
    if (next_byte(source) % 16u == 0) answered->request = next_word(source) % 2100u;
    answered->offset = next_byte(source) % 4u == 0 ? next_word(source) % 2100u : next_byte(source) % 5u;
}

static void answered_request(cursor *source, bank_answered_requests *answered) {
    const char *iban = iban_of(source);
    if (answered->call.ticket.tool != VIEW_REQUESTS_TOOL_LIST) answered->request = 1u + next_byte(source) % REQUESTS_MAX;
    answered->amount_cents = amounts[next_pick(source, 10)];
    answered->due_day = next_byte(source) % 8u == 0 ? (int32_t)wide_of(source) : rqb_day(dates[next_pick(source, 5)]);
    answered->paid_day = next_byte(source) % 8u == 0 ? (int32_t)wide_of(source) : rqb_day(dates[next_pick(source, 5)]);
    answered->iban_len = next_byte(source) % 8u == 0 ? small_of(source) : (uint8_t)strlen(iban);
    memcpy(answered->iban, iban, BANK_IBAN_MAX < strlen(iban) ? BANK_IBAN_MAX : strlen(iban));
    answered->invoice_count = next_byte(source) % 8u == 0 ? small_of(source) : next_byte(source) % 4u;
    for (uint32_t slot = 0; slot < BANK_INVOICES_MAX; slot++) {
        answered->invoices[slot] = next_byte(source) % 20u;
        answered->link_reasons[slot] = next_byte(source) % 3u == 0 ? small_of(source) : 0;
    }
}

static void answered_refusal(cursor *source, bank_answered_requests *answered) {
    answered->refusal = next_byte(source) % 8u == 0 ? small_of(source) : next_byte(source) % 12u;
    answered->module_reason = next_byte(source) % 8u == 0 ? small_of(source) : 1u + next_byte(source) % 6u;
    answered->invoice = next_word(source) % 40u;
    answered->other_request = next_word(source) % 40u;
    for (uint32_t slot = 0; slot < BANK_ID_BYTES; slot++) answered->account[slot] = next_byte(source);
}

static bank_answered_requests answered_of(cursor *source) {
    uint16_t tool = next_byte(source) % 10u == 0 ? (uint16_t)next_byte(source) % 12u : (uint16_t)(2 + next_byte(source) % 4u);
    uint8_t outcome = next_byte(source) % 10u == 0 ? small_of(source) : (uint8_t)(BANK_OUTCOME_READ + next_byte(source) % 5u);
    bank_answered_requests answered = rqb_answered(tool, outcome);
    answered_list(source, &answered);
    answered_request(source, &answered);
    answered_refusal(source, &answered);
    return answered;
}

static void require(bool holds) {
    if (!holds) abort();
}

static int64_t time_of(cursor *source) {
    if (next_byte(source) % 8u == 0) return wide_of(source);
    return rqb_local(dates[1 + next_pick(source, 3)], 14, 30) * 1000000;
}

static void check(const bank_answered_requests *answered, const uint8_t *tail, uint32_t tail_bytes, int64_t time_us) {
    static rqb_book book;
    rqm_state state = {.bank = rqb_bank(), .invoices = rqb_invoices(), .venue = rqb_venue(), .wallet = rqb_wallet(), .reasons = rqb_reasons(),
                       .today = eutime_local_day(time_us == INT64_MIN ? 0 : time_us / 1000000, RQB_UTC_OFFSET)};
    rqb_direct given = {.tail = (const char *)tail, .tail_bytes = tail_bytes, .time_us = time_us};
    rqm_reply expected = rqm_reply_of(&state, answered, (core_str_t){(const char *)tail, tail_bytes});
    core_str_t text;
    bool is_error = false;
    rqb_direct_run(answered, &given, &book);
    require(book.commits == 1u && book.reserved_kind == BANK_CALL_REPLY);
    require(rqb_render_payload(book.bytes, book.reserved_bytes, &text, &is_error));
    if (is_error != expected.is_error || text.len != expected.text.len || memcmp(text.ptr, expected.text.ptr, text.len) != 0) {
        (void)fprintf(stderr, "expected(%d):\n%.*s\nactual(%d):\n%.*s\n", expected.is_error, (int)expected.text.len, expected.text.ptr,
                      is_error, (int)text.len, text.ptr);
        abort();
    }
}

static uint32_t tail_of(cursor *source, const bank_answered_requests *answered, uint8_t *tail) {
    uint32_t length = 0;
    if (answered->outcome == BANK_OUTCOME_DONE || answered->outcome == BANK_OUTCOME_BAD_ARGUMENTS || answered->refusal == BANK_REFUSAL_INVOICE_OTHER_IBAN ||
        next_byte(source) % 6u == 0) {
        length = next_byte(source) % 12u == 0 ? 0u : 1u + next_byte(source) % TAIL_CAP;
    }
    for (uint32_t slot = 0; slot < length; slot++) tail[slot] = (uint8_t)('a' + (slot + next_byte(source)) % 26u);
    return length;
}

static void finish(cursor *source, bool heavy, bank_answered_requests *answered, uint8_t *tail) {
    uint32_t tail_bytes = heavy ? 0u : tail_of(source, answered, tail);
    if (heavy) *answered = rqb_list(next_byte(source) % 2u == 0 ? "all" : "open", 0, next_byte(source) % 3u);
    if (next_byte(source) % 2u == 0 && !heavy) answered->text_bytes = (uint16_t)tail_bytes;
    else answered->text_bytes = (uint16_t)(heavy ? 0u : next_byte(source) % 5u == 0 ? tail_bytes + 1u : tail_bytes);
    check(answered, tail, tail_bytes, time_of(source));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static uint32_t runs;
    static uint8_t tail[TAIL_CAP + 1];
    static bank_answered_requests answered;
    cursor source = {data, size, 0};
    bool heavy = ++runs % HEAVY_EVERY == 0u;
    if (!rqb_open()) abort();
    seed_people(&source, heavy);
    if (!heavy) seed_payees(&source);
    seed_invoices(&source, seed_requests(&source, heavy));
    if (!heavy) pokes(&source);
    answered = answered_of(&source);
    finish(&source, heavy, &answered, tail);
    return 0;
}
