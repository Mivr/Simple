#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/invoices/watch/tests/watch_fuzz.h"

enum { MICROS = 1000000, SMALL_IDS = 8, DAY_SPREAD = 90, WORD = 64, BYTE_BITS = 8, NUMBERS = 10, KINDS = 6 };

static const char *const numbers[NUMBERS] = {
    "0000004711", "Фактура №0000004711", "47\x01", "\xC3\x28", "4\0007", "47\0\0", "\x7F",
    "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789", "Ф", "",
};

static const uint8_t number_bytes[NUMBERS] = {10, 28, 3, 2, 3, 4, 1, 36, 2, 0};

uint8_t watch_fuzz_byte(fuzz_reader *input) {
    if (input->place >= input->size) return 0;
    return input->data[input->place++];
}

uint32_t watch_fuzz_u32(fuzz_reader *input) {
    uint32_t value = 0;
    for (uint32_t index = 0; index < sizeof value; index++) value |= (uint32_t)watch_fuzz_byte(input) << (BYTE_BITS * index);
    return value;
}

int64_t watch_fuzz_i64(fuzz_reader *input) {
    uint64_t value = (uint64_t)watch_fuzz_u32(input) | (uint64_t)watch_fuzz_u32(input) << 32;
    int64_t result;
    memcpy(&result, &value, sizeof result);
    return result;
}

int64_t watch_fuzz_time_us(fuzz_reader *input) {
    static const int64_t fixed[] = {INT64_MIN, 0, 999999, 1000000, (int64_t)UINT32_MAX * MICROS,
                                    ((int64_t)UINT32_MAX + 1) * MICROS, INT64_MAX};
    uint8_t choice = watch_fuzz_byte(input) % 16u;
    if (choice < 7u) return fixed[choice];
    if (choice == 7u) return watch_fuzz_i64(input);
    return (BENCH_NOW_S + ((int64_t)watch_fuzz_byte(input) - 128) * BENCH_DAY_S + watch_fuzz_u32(input) % BENCH_DAY_S) * MICROS;
}

uint16_t fuzz_kind(fuzz_reader *input) {
    static const uint16_t kinds[KINDS] = {INVOICES_NOTIFY_UNPAID, INVOICES_NOTIFY_UNPAID, INVOICES_NOTIFY_UNPAID,
                                          0x0C01, 0x0E02, 0};
    uint8_t choice = watch_fuzz_byte(input);
    return choice == 0xFF ? (uint16_t)watch_fuzz_u32(input) : kinds[choice % KINDS];
}

void watch_fuzz_subject(fuzz_reader *input, uint8_t subject[INVOICES_SUBJECT_BYTES]) {
    static const uint32_t fixed[] = {0, 1, WATCH_INVOICES_CAP, WATCH_INVOICES_CAP + 1u, UINT32_MAX};
    uint8_t choice = watch_fuzz_byte(input) % 8u;
    uint32_t invoice = choice < 5u ? fixed[choice] : watch_fuzz_byte(input) % SMALL_IDS + 1u;
    memset(subject, 0, INVOICES_SUBJECT_BYTES);
    memcpy(subject, &invoice, sizeof invoice);
    if (watch_fuzz_byte(input) % 8u == 7u) subject[4u + watch_fuzz_byte(input) % 12u] = watch_fuzz_byte(input) | 1u;
}

uint64_t watch_fuzz_seq(fuzz_reader *input) {
    uint8_t choice = watch_fuzz_byte(input) % 4u;
    if (choice == 3u) return (uint64_t)watch_fuzz_i64(input);
    return (uint64_t)(watch_fuzz_byte(input) % 4u + choice);
}

static uint32_t invoice_id(fuzz_reader *input) {
    return watch_fuzz_byte(input) % 8u == 0u ? WATCH_INVOICES_CAP : watch_fuzz_byte(input) % SMALL_IDS + 1u;
}

static int32_t day_near(fuzz_reader *input, int32_t today) {
    static const int32_t fixed[] = {0, INT32_MIN, INT32_MAX, -14};
    uint8_t choice = watch_fuzz_byte(input) % 16u;
    return choice < 4u ? fixed[choice] : today - (int32_t)(watch_fuzz_byte(input) % DAY_SPREAD);
}

static int32_t today_of(int64_t time_us) {
    int64_t now_s = time_us >= MICROS && time_us != INT64_MIN ? time_us / MICROS : BENCH_NOW_S;
    return eutime_local_day(now_s, WATCH_UTC_OFFSET_S);
}

static money_invoices_record *record_at(fuzz_reader *input) {
    money_invoices_slice *slice = watch_direct_invoices();
    uint32_t invoice = invoice_id(input);
    if (slice->n_records < invoice) slice->n_records = invoice;
    return &slice->records[invoice - 1u];
}

static void place_payment(fuzz_reader *input, money_invoices_record *record) {
    record->gross_cents = watch_fuzz_byte(input) % 4u == 0u ? (int32_t)watch_fuzz_u32(input) : BENCH_GROSS;
    record->currency = watch_fuzz_byte(input) % 4u == 0u ? (uint16_t)watch_fuzz_u32(input) : MONEY_INVOICES_CURRENCY_EUR;
    record->paid_by = watch_fuzz_byte(input) % 5u;
    record->paid_ref = watch_fuzz_byte(input) % 8u == 0u ? watch_fuzz_u32(input) : watch_fuzz_byte(input) % SMALL_IDS;
    record->flags = watch_fuzz_byte(input) % 4u;
}

static void place_record(fuzz_reader *input, int64_t time_us) {
    money_invoices_record *record = record_at(input);
    int32_t today = today_of(time_us);
    record->verdict = watch_fuzz_byte(input) % 3u;
    record->corrected = watch_fuzz_byte(input) % 4u == 0u;
    record->reader_state = watch_fuzz_byte(input) % 6u;
    record->kind = watch_fuzz_byte(input) % 5u;
    record->due_day = day_near(input, today);
    record->issued_day = day_near(input, today);
    record->seen_utc = watch_fuzz_byte(input) % 8u == 0u ? watch_fuzz_i64(input) : time_us / MICROS - watch_fuzz_u32(input) % 8000000u;
    place_payment(input, record);
}

static void place_overdue(fuzz_reader *input, int64_t time_us) {
    money_invoices_record *record = record_at(input);
    int32_t due = today_of(time_us) - 1 - (int32_t)(watch_fuzz_byte(input) % 70u);
    record->verdict = MONEY_INVOICES_VERDICT_INVOICE;
    record->kind = watch_fuzz_byte(input) % 2u == 0u ? INVOICES_KIND_INVOICE : INVOICES_KIND_DEBIT_NOTE;
    record->due_day = watch_fuzz_byte(input) % 4u == 0u ? 0 : due;
    record->issued_day = due - (record->due_day == 0 ? 14 : 10);
    record->seen_utc = eutime_local_to_utc(due - 2 + (int32_t)(watch_fuzz_byte(input) % 4u), 0, WATCH_UTC_OFFSET_S);
    place_payment(input, record);
}

static void place_full_pending(fuzz_reader *input) {
    watch_raises *raises = &direct_watch()->raises;
    for (uint32_t slot = 0; slot < WATCH_PENDING_CAP; slot++) {
        raises->pending[slot] = (watch_pending){.seq = watch_fuzz_seq(input), .invoice = WATCH_INVOICES_CAP - slot,
                                                .kind = INVOICES_NOTIFY_UNPAID, .used = 1};
    }
    if (watch_fuzz_byte(input) % 2u == 0u) raises->n_pending_full = UINT32_MAX - watch_fuzz_byte(input) % 2u;
}

static void place_number(fuzz_reader *input) {
    money_invoices_slice *slice = watch_direct_invoices();
    money_invoices_record *record = &slice->records[invoice_id(input) - 1u];
    uint8_t choice = watch_fuzz_byte(input) % (NUMBERS + 2u);
    uint32_t offset = slice->text_used < MONEY_INVOICES_POOL_BYTES - WORD ? slice->text_used : 0u;
    if (choice == NUMBERS) {
        record->text[MONEY_INVOICES_SLOT_NUMBER] = (money_invoices_text){MONEY_INVOICES_POOL_BYTES - 2u, 9, 9};
        return;
    }
    if (choice > NUMBERS) {
        record->text[MONEY_INVOICES_SLOT_NUMBER] = (money_invoices_text){watch_fuzz_u32(input), (uint16_t)watch_fuzz_u32(input), 0};
        return;
    }
    memcpy(slice->pool + offset, numbers[choice], number_bytes[choice]);
    record->text[MONEY_INVOICES_SLOT_NUMBER] = (money_invoices_text){offset, number_bytes[choice], number_bytes[choice]};
    slice->text_used = offset + number_bytes[choice];
}

static void place_counts(fuzz_reader *input) {
    static const uint32_t counts[] = {0, 1, WATCH_INVOICES_CAP, UINT32_MAX};
    watch_direct_invoices()->n_records = counts[watch_fuzz_byte(input) % 4u];
    watch_direct_bank()->n_requests = watch_fuzz_byte(input) % 2u == 0u ? UINT32_MAX : watch_fuzz_byte(input) % SMALL_IDS;
    watch_direct_ledger()->n_entries = watch_fuzz_byte(input) % 2u == 0u ? UINT32_MAX : watch_fuzz_byte(input) % SMALL_IDS;
}

static void place_books(fuzz_reader *input) {
    uint32_t request = watch_fuzz_byte(input) % SMALL_IDS + 1u;
    uint32_t entry = watch_fuzz_byte(input) % SMALL_IDS + 1u;
    money_bank_bank *bank = watch_direct_bank();
    money_ledger_shared_ledger *ledger = watch_direct_ledger();
    bank->request[request - 1u].request = request;
    bank->request[request - 1u].status = watch_fuzz_byte(input) % 6u;
    if (bank->n_requests < request) bank->n_requests = request;
    ledger->entries[entry - 1u].flags = watch_fuzz_byte(input) % 2u == 0u ? LEDGER_SHARED_FLAG_VOIDED : 0u;
    if (ledger->n_entries < entry) ledger->n_entries = entry;
}

static void place_raises(fuzz_reader *input) {
    watch_raises *raises = &direct_watch()->raises;
    watch_pending *pending = &raises->pending[watch_fuzz_byte(input) % WATCH_PENDING_CAP];
    uint8_t subject[INVOICES_SUBJECT_BYTES];
    uint32_t invoice = 0;
    pending->kind = fuzz_kind(input);
    watch_fuzz_subject(input, subject);
    memcpy(&invoice, subject, sizeof invoice);
    pending->invoice = invoice;
    pending->seq = watch_fuzz_seq(input);
    pending->used = watch_fuzz_byte(input) % 4u == 3u ? 0u : (uint16_t)(watch_fuzz_byte(input) | 1u);
    raises->raised[watch_fuzz_byte(input) % WATCH_INVOICE_WORDS] |= (uint64_t)1 << (watch_fuzz_byte(input) % WORD);
    if (watch_fuzz_byte(input) % 8u == 0u) raises->n_ignored = UINT32_MAX - watch_fuzz_byte(input) % 2u;
    if (watch_fuzz_byte(input) % 8u == 0u) raises->n_pending_full = UINT32_MAX - watch_fuzz_byte(input) % 2u;
}

void fuzz_place(fuzz_reader *input, int64_t time_us) {
    switch (watch_fuzz_byte(input) % 8u) {
    case 0: place_number(input); break;
    case 1: place_counts(input); break;
    case 2: place_books(input); break;
    case 3: place_raises(input); break;
    case 4: place_full_pending(input); break;
    case 5: place_record(input, time_us); break;
    default: place_overdue(input, time_us); break;
    }
}
