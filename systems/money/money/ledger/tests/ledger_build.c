#include <stdio.h>
#include <string.h>

#include "systems/money/money/ledger/tests/ledger_bench.h"

static uint32_t person = BENCH_PERSON;

void ledger_bench_person(uint32_t value) {
    person = value;
}

call_request ledger_bench_call(uint16_t tool) {
    call_request call = {.starts = 1, .address = {.system = BENCH_SYSTEM, .slot = BENCH_SLOT}};
    call.ticket = (call_ticket){.conn = 0x1122334455667788u, .person = person, .tool = tool, .caller = CALL_CALLER_PERSON};
    return call;
}

bench_entry bench_typed(uint8_t direction, uint8_t kind, uint8_t category, int32_t amount_cents) {
    bench_entry entry;
    memset(&entry, 0, sizeof entry);
    entry.add.call = ledger_bench_call(MONEY_TOOL_ADD_CASH_ENTRY);
    entry.add.night = BENCH_NIGHT;
    entry.add.amount_cents = amount_cents;
    entry.add.direction = direction;
    entry.add.kind = kind;
    entry.add.category = category;
    entry.counterparty = "";
    entry.note = "";
    return entry;
}

bench_entry bench_cash(uint8_t direction, int32_t amount_cents, int32_t night) {
    bool inward = direction == LEDGER_SHARED_IN;
    bench_entry entry = bench_typed(direction, inward ? LEDGER_SHARED_KIND_INCOME : LEDGER_SHARED_KIND_EXPENSE,
                                    inward ? LEDGER_SHARED_CATEGORY_OPERATIONS : LEDGER_SHARED_CATEGORY_SUPPLIES, amount_cents);
    entry.add.night = night;
    entry.counterparty = "Invented Supplier";
    return entry;
}

bench_void bench_voiding(uint32_t entry, const char *reason) {
    bench_void voiding;
    memset(&voiding, 0, sizeof voiding);
    voiding.voiding.call = ledger_bench_call(MONEY_TOOL_VOID_CASH_ENTRY);
    voiding.voiding.entry = entry;
    voiding.reason = reason;
    return voiding;
}

bench_count bench_counting(int32_t night, int32_t counted_cents, bool settle) {
    bench_count count;
    memset(&count, 0, sizeof count);
    count.count.call = ledger_bench_call(MONEY_TOOL_RECORD_CASH_COUNT);
    count.count.night = night;
    count.count.counted_cents = counted_cents;
    count.count.flags = settle ? LEDGER_SHARED_COUNT_SETTLE : 0;
    count.note = "";
    return count;
}

static uint32_t text_length(const char *text) {
    return text == NULL ? 0u : (uint32_t)strlen(text);
}

static void put_texts(bench_record *record, uint32_t fixed, const char *first, const char *second) {
    uint32_t first_bytes = text_length(first);
    uint32_t second_bytes = text_length(second);
    if (fixed + first_bytes + second_bytes > BENCH_RECORD_BYTES) return;
    if (first_bytes > 0u) memcpy(record->bytes + fixed, first, first_bytes);
    if (second_bytes > 0u) memcpy(record->bytes + fixed + first_bytes, second, second_bytes);
    record->length = fixed + first_bytes + second_bytes;
}

void bench_entry_record(const bench_entry *entry, bench_record *record) {
    money_ledger_add add = entry->add;
    memset(record, 0, sizeof *record);
    add.counterparty_bytes = (uint16_t)text_length(entry->counterparty);
    add.note_bytes = (uint16_t)text_length(entry->note);
    record->kind = MONEY_LEDGER_ADD;
    memcpy(record->bytes, &add, sizeof add);
    put_texts(record, sizeof add, entry->counterparty, entry->note);
}

void bench_void_record(const bench_void *voiding, bench_record *record) {
    money_ledger_void request = voiding->voiding;
    memset(record, 0, sizeof *record);
    request.reason_bytes = (uint8_t)text_length(voiding->reason);
    record->kind = MONEY_LEDGER_VOID;
    memcpy(record->bytes, &request, sizeof request);
    put_texts(record, sizeof request, voiding->reason, NULL);
}

void bench_count_record(const bench_count *count, bench_record *record) {
    money_ledger_count request = count->count;
    memset(record, 0, sizeof *record);
    request.note_bytes = (uint16_t)text_length(count->note);
    record->kind = MONEY_LEDGER_COUNT;
    memcpy(record->bytes, &request, sizeof request);
    put_texts(record, sizeof request, count->note, NULL);
}

evtest_rc bench_send_entry(const bench_entry *entry) {
    static bench_record record;
    bench_entry_record(entry, &record);
    return ledger_bench_send(&record);
}

evtest_rc bench_send_void(const bench_void *voiding) {
    static bench_record record;
    bench_void_record(voiding, &record);
    return ledger_bench_send(&record);
}

evtest_rc bench_send_count(const bench_count *count) {
    static bench_record record;
    bench_count_record(count, &record);
    return ledger_bench_send(&record);
}

static void payload_at(uint32_t index, void *payload, uint32_t bytes) {
    static bench_record record;
    memset(payload, 0, bytes);
    if (bench_output_at(index, &record) && record.length >= bytes) memcpy(payload, record.bytes, bytes);
}

money_answered_cash_write ledger_bench_answered(void) {
    money_answered_cash_write answered;
    uint32_t count = ledger_bench_outputs();
    payload_at(count == 0u ? BENCH_RECORDS : count - 1u, &answered, sizeof answered);
    if (count == 0u || ledger_bench_kind(count - 1u) != MONEY_ANSWERED_CASH_WRITE) memset(&answered, 0, sizeof answered);
    return answered;
}

money_ledger_rejected ledger_bench_rejected(void) {
    money_ledger_rejected rejected;
    payload_at(0, &rejected, sizeof rejected);
    if (ledger_bench_kind(0) != MONEY_LEDGER_REJECTED) memset(&rejected, 0, sizeof rejected);
    return rejected;
}

money_ledger_entry_added bench_added_at(uint32_t index) {
    money_ledger_entry_added added;
    payload_at(index, &added, sizeof added);
    if (ledger_bench_kind(index) != MONEY_LEDGER_ENTRY_ADDED) memset(&added, 0, sizeof added);
    return added;
}

money_ledger_count_recorded bench_counted(void) {
    money_ledger_count_recorded counted;
    payload_at(0, &counted, sizeof counted);
    if (ledger_bench_kind(0) != MONEY_LEDGER_COUNT_RECORDED) memset(&counted, 0, sizeof counted);
    return counted;
}

money_ledger_entry_voided bench_voided(void) {
    money_ledger_entry_voided voided;
    payload_at(0, &voided, sizeof voided);
    if (ledger_bench_kind(0) != MONEY_LEDGER_ENTRY_VOIDED) memset(&voided, 0, sizeof voided);
    return voided;
}

static uint32_t changed_subject(evtest_rc sent) {
    money_answered_cash_write answered = ledger_bench_answered();
    if (sent != EVTEST_OK || answered.outcome != MONEY_WRITE_CHANGED) return 0;
    return answered.subject;
}

uint32_t bench_add(const bench_entry *entry) {
    return changed_subject(bench_send_entry(entry));
}

uint32_t bench_add_cash(uint8_t direction, int32_t amount_cents, int32_t night) {
    bench_entry entry = bench_cash(direction, amount_cents, night);
    return bench_add(&entry);
}

uint32_t bench_record_count(const bench_count *count) {
    return changed_subject(bench_send_count(count));
}

uint32_t bench_record_cash(int32_t night, int32_t counted_cents, bool settle) {
    bench_count count = bench_counting(night, counted_cents, settle);
    return bench_record_count(&count);
}

uint32_t bench_void_entry(uint32_t entry, uint8_t flags) {
    bench_void voiding = bench_voiding(entry, "entered twice");
    voiding.voiding.flags = flags;
    return changed_subject(bench_send_void(&voiding)) == entry ? bench_ledger()->n_voids : 0u;
}

uint8_t bench_last_reason(void) {
    money_answered_cash_write answered = ledger_bench_answered();
    return answered.outcome == MONEY_WRITE_REFUSED ? answered.reason : 0u;
}

uint8_t bench_entry_refusal(const bench_entry *entry) {
    return bench_send_entry(entry) == EVTEST_OK ? bench_last_reason() : 0xFFu;
}

uint8_t bench_count_refusal(const bench_count *count) {
    return bench_send_count(count) == EVTEST_OK ? bench_last_reason() : 0xFFu;
}

uint8_t bench_void_refusal(const bench_void *voiding) {
    return bench_send_void(voiding) == EVTEST_OK ? bench_last_reason() : 0xFFu;
}

const char *bench_repeat(const char *unit, uint32_t times) {
    static char text[BENCH_RECORD_BYTES];
    size_t used = 0;
    size_t length = strlen(unit);
    text[0] = 0;
    for (uint32_t round = 0; round < times && used + length < sizeof text; round++) {
        memcpy(text + used, unit, length);
        used += length;
    }
    text[used] = 0;
    return text;
}

bool ledger_bench_text_is(core_str_t text, const char *expected) {
    size_t length = strlen(expected);
    return text.len == length && (length == 0 || memcmp(text.ptr, expected, length) == 0);
}

const char *bench_order(void) {
    static char text[BENCH_RECORD_BYTES];
    const money_ledger_shared_ledger *ledger = bench_ledger();
    uint32_t lines = ledger->n_entries + ledger->n_counts;
    size_t used = 0;
    text[0] = 0;
    for (uint32_t slot = 0; slot < lines && slot < LEDGER_SHARED_LINES_CAP && used + 8u < sizeof text; slot++) {
        uint16_t line = ledger->order[slot];
        bool count = line >= LEDGER_SHARED_ORDER_COUNT_BASE;
        int written = snprintf(text + used, sizeof text - used, "%s%c%u", slot == 0 ? "" : " ", count ? 'c' : 'e',
                               (unsigned)(count ? line - LEDGER_SHARED_ORDER_COUNT_BASE + 1u : line + 1u));
        if (written < 0) break;
        used += (size_t)written;
    }
    return text;
}
