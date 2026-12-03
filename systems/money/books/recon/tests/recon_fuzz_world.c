#include <string.h>

#include "systems/money/books/recon/recon.h"
#include "systems/money/books/recon/tests/recon_fuzz.h"

enum { ACCOUNT_EUR = 1, ACCOUNT_LEVA = 2, ACCOUNT_DOLLAR = 3, EURO = 978, ALPHABET = 26, SMALL_CENTS = 65536 };

static const int64_t AMOUNT_EDGE = 10000000000;
static const int64_t SECONDS = 1793966400;

const fuzz_line fuzz_lines[FUZZ_LINES] = {
    {.account = ACCOUNT_EUR, .has_euro = 1, .date = {2026, 10, 5}, .amount_cents = -24580, .euro_cents = -24580},
    {.account = ACCOUNT_LEVA, .has_euro = 1, .date = {2026, 10, 6}, .amount_cents = -48075, .euro_cents = -24580},
    {.account = ACCOUNT_DOLLAR, .has_euro = 0, .date = {2026, 10, 7}, .amount_cents = -5000, .euro_cents = 0},
    {.account = ACCOUNT_EUR, .has_euro = 1, .date = {2026, 11, 2}, .amount_cents = 70000, .euro_cents = 70000},
    {.account = ACCOUNT_EUR, .voided = 1, .has_euro = 1, .date = {2026, 10, 9}, .amount_cents = -900, .euro_cents = -900},
    {.account = ACCOUNT_EUR, .has_euro = 1, .date = {2026, 12, 3}, .amount_cents = 300, .euro_cents = 300},
};

const fuzz_entry fuzz_entries[FUZZ_ENTRIES] = {
    {.direction = LEDGER_SHARED_OUT, .date = {2026, 10, 9}, .amount_cents = 3250},
    {.direction = LEDGER_SHARED_IN, .date = {2026, 10, 14}, .amount_cents = 20000},
    {.direction = LEDGER_SHARED_OUT, .correction = 1, .date = {2026, 10, 20}, .amount_cents = 500},
    {.direction = LEDGER_SHARED_OUT, .voided = 1, .date = {2026, 10, 21}, .amount_cents = 120},
    {.direction = LEDGER_SHARED_OUT, .date = {2026, 11, 10}, .amount_cents = 8000},
};

const fuzz_invoice fuzz_invoices[FUZZ_INVOICES] = {
    {.kind = INVOICES_KIND_INVOICE, .read = 1, .currency = EURO, .gross_cents = 24580, .signed_gross = 24580},
    {.kind = INVOICES_KIND_CREDIT_NOTE, .read = 1, .currency = EURO, .gross_cents = 1500, .signed_gross = -1500},
    {.kind = INVOICES_KIND_INVOICE, .read = 0, .currency = EURO, .gross_cents = 900, .signed_gross = 0},
};

const fuzz_request fuzz_requests[FUZZ_REQUESTS] = {
    {.status = MONEY_BANK_REQUESTED, .usable = 1, .amount_cents = 30000},
    {.status = MONEY_BANK_PAID, .linked = 1, .usable = 1, .amount_cents = 60000},
    {.status = MONEY_BANK_CANCELLED, .amount_cents = 4000},
};

const fuzz_date fuzz_closable[FUZZ_CLOSED_MAX] = {{2026, 10, 1}, {2026, 11, 1}, {2026, 12, 1}};

int32_t fuzz_days(fuzz_date date) {
    int32_t year = (int32_t)date.year - (date.month <= 2 ? 1 : 0);
    int32_t era = year / 400;
    int32_t year_of_era = year - era * 400;
    int32_t shifted = date.month > 2 ? date.month - 3 : date.month + 9;
    int32_t day_of_year = (153 * shifted + 2) / 5 + date.day - 1;
    int32_t day_of_era = year_of_era * 365 + year_of_era / 4 - year_of_era / 100 + day_of_year;
    return era * 146097 + day_of_era - 719468;
}

int32_t fuzz_month_first(int32_t day) {
    fuzz_date date = {0, 0, 1};
    int32_t shifted, era, day_of_era, year_of_era, day_of_year, month_index;
    if (day < BOOKS_DAY_MIN || day > BOOKS_DAY_MAX) return 0;
    shifted = day + 719468;
    era = shifted / 146097;
    day_of_era = shifted - era * 146097;
    year_of_era = (day_of_era - day_of_era / 1460 + day_of_era / 36524 - day_of_era / 146096) / 365;
    day_of_year = day_of_era - (365 * year_of_era + year_of_era / 4 - year_of_era / 100);
    month_index = (5 * day_of_year + 2) / 153;
    date.month = (uint8_t)(month_index < 10 ? month_index + 3 : month_index - 9);
    date.year = (uint16_t)(year_of_era + era * 400 + (date.month <= 2 ? 1 : 0));
    return fuzz_days(date);
}

static uint32_t pick_match(uint8_t byte, uint32_t used) {
    static const uint32_t fixed[] = {0, 1, 2, 3, 0, 0, 0, RECON_MATCHES_CAP, RECON_MATCHES_CAP + 1u, UINT32_MAX};
    uint8_t choice = (uint8_t)(byte % 10u);
    if (choice >= 4 && choice <= 6) return used + (uint32_t)(choice - 4u);
    return fixed[choice];
}

static uint32_t subject_cap(uint8_t kind) {
    switch (kind) {
    case BOOKS_MEMBER_LINE: return RECON_LINES_CAP;
    case BOOKS_MEMBER_CASH: return RECON_ENTRIES_CAP;
    case BOOKS_MEMBER_INVOICE: return RECON_INVOICES_CAP;
    case BOOKS_MEMBER_REQUEST: return RECON_REQUESTS_CAP;
    default: return 1;
    }
}

static uint32_t pick_ref(uint8_t kind, uint8_t byte) {
    uint8_t choice = (uint8_t)(byte % 8u);
    if (choice <= 5) return choice;
    return choice == 6 ? subject_cap(kind) + (byte >> 7) : UINT32_MAX;
}

static int64_t small_from(const uint8_t *bytes) {
    return (int64_t)bytes[0] | (int64_t)bytes[1] << 8;
}

static int64_t raw_from(const uint8_t *bytes) {
    uint64_t value = 0;
    memcpy(&value, bytes, sizeof value);
    return (int64_t)value;
}

static int64_t pick_amount(uint8_t byte, const uint8_t *bytes) {
    static const int64_t fixed[] = {0, 1, -1, AMOUNT_EDGE, -AMOUNT_EDGE, AMOUNT_EDGE + 1, -AMOUNT_EDGE - 1,
                                    INT64_MAX, INT64_MIN};
    uint8_t choice = (uint8_t)(byte % 12u);
    if (choice < sizeof fixed / sizeof fixed[0]) return fixed[choice];
    if (choice == 9) return raw_from(bytes);
    return choice == 10 ? small_from(bytes) + 1 : -small_from(bytes) - 1;
}

static int32_t pick_night(uint8_t byte) {
    static const fuzz_date october = {2026, 10, 5}, november = {2026, 11, 2};
    switch (byte % 9u) {
    case 0: return 0;
    case 1: return BOOKS_DAY_MIN - 1;
    case 2: return BOOKS_DAY_MIN;
    case 3: return fuzz_days(october);
    case 4: return fuzz_days(november);
    case 5: return BOOKS_DAY_MAX;
    case 6: return BOOKS_DAY_MAX + 1;
    case 7: return INT32_MIN;
    default: return INT32_MAX;
    }
}

static uint16_t pick_length(uint8_t byte) {
    static const uint16_t lengths[] = {0, 1, 5, RECON_NOTE_MAX, RECON_NOTE_MAX + 1u, 255, 300, UINT16_MAX};
    return lengths[byte % 8u];
}

static uint32_t fill_tail(char *tail, uint32_t declared, uint8_t variant) {
    uint32_t length = declared;
    if (variant % 3u == 1) length = declared > 0 ? declared - 1u : 0;
    if (variant % 3u == 2) length = declared + 3u;
    if (length > FUZZ_TEXT_BYTES) length = FUZZ_TEXT_BYTES;
    for (uint32_t position = 0; position < length; position++) {
        tail[position] = (char)('a' + (position + variant) % ALPHABET);
    }
    return length;
}

static void read_stored_member(const uint8_t *seed, uint32_t used, fuzz_stored *record) {
    static const uint32_t payees[] = {0, 1, 17, UINT32_MAX};
    books_recon_member_added *member = &record->member;
    record->kind = BOOKS_RECON_MEMBER_ADDED;
    member->match = pick_match(seed[1], used);
    member->kind = (uint8_t)(seed[2] % 7u);
    member->ref = pick_ref(member->kind, seed[3]);
    member->amount_cents = pick_amount(seed[4], seed + 8);
    member->night = pick_night(seed[5]);
    member->reason = (uint8_t)(seed[6] % 14u);
    member->undocumented = (uint8_t)((seed[6] >> 4) % 5u);
    member->payee = payees[seed[7] % 4u];
    member->person = (uint32_t)(seed[7] >> 2);
    member->note_len = (uint8_t)pick_length(seed[12]);
    member->text_missing = (uint8_t)(seed[13] & 1u);
    member->reserved[0] = seed[14];
    record->tail_length = fill_tail(record->tail, member->note_len, (uint8_t)(seed[13] >> 1));
}

static void read_stored_dissolved(const uint8_t *seed, uint32_t used, fuzz_stored *record) {
    books_recon_dissolved *dissolved = &record->dissolved;
    record->kind = BOOKS_RECON_DISSOLVED;
    dissolved->match = pick_match(seed[1], used);
    dissolved->person = seed[2];
    dissolved->reason_len = (uint8_t)pick_length(seed[3]);
    dissolved->text_missing = (uint8_t)(seed[4] & 1u);
    record->tail_length = fill_tail(record->tail, dissolved->reason_len, (uint8_t)(seed[4] >> 1));
}

static void read_stored_text(const uint8_t *seed, uint32_t used, fuzz_stored *record) {
    books_recon_text_set *text = &record->text_set;
    record->kind = BOOKS_RECON_TEXT_SET;
    text->match = pick_match(seed[1], used);
    text->field = (uint8_t)(seed[2] % 4u);
    text->text_bytes = pick_length(seed[3]);
    record->tail_length = fill_tail(record->tail, text->text_bytes, seed[4]);
}

void fuzz_read_stored(const uint8_t *seed, uint32_t matches_used, fuzz_stored *record) {
    uint8_t choice = (uint8_t)(seed[0] % 8u);
    memset(record, 0, sizeof *record);
    if (choice <= 4) read_stored_member(seed, matches_used, record);
    else if (choice == 5) read_stored_dissolved(seed, matches_used, record);
    else if (choice == 6) read_stored_text(seed, matches_used, record);
    else {
        record->kind = BOOKS_RECON_REJECTED;
        memcpy(&record->rejected, seed + 1, FUZZ_SEED_BYTES - 1u);
    }
}

static uint32_t input_match(uint8_t byte, uint32_t used) {
    switch (byte % 8u) {
    case 0:
    case 1: return 0;
    case 6: return used + 1u;
    case 7: return UINT32_MAX;
    default: return (uint32_t)(byte % 8u) - 1u;
    }
}

static int64_t entry_bound(uint32_t ref) {
    const fuzz_entry *entry = &fuzz_entries[ref - 1u];
    return entry->direction == LEDGER_SHARED_OUT ? -(int64_t)entry->amount_cents : entry->amount_cents;
}

static int64_t fixture_bound(uint8_t kind, uint32_t ref) {
    if (ref == 0) return 100;
    if (kind == BOOKS_MEMBER_LINE && ref <= FUZZ_LINES) return fuzz_lines[ref - 1u].euro_cents;
    if (kind == BOOKS_MEMBER_CASH && ref <= FUZZ_ENTRIES) return entry_bound(ref);
    if (kind == BOOKS_MEMBER_INVOICE && ref <= FUZZ_INVOICES) return fuzz_invoices[ref - 1u].signed_gross;
    if (kind == BOOKS_MEMBER_REQUEST && ref <= FUZZ_REQUESTS) return fuzz_requests[ref - 1u].amount_cents;
    return 100;
}

static int64_t input_amount(uint8_t byte, int64_t bound, const uint8_t *bytes) {
    int64_t sign = bound < 0 ? -1 : 1;
    switch (byte % 8u) {
    case 0: return bound;
    case 1: return bound / 2;
    case 2: return bound + sign;
    case 3: return -bound;
    case 4: return 1;
    case 5: return -1;
    case 6: return 0;
    default: return (small_from(bytes) % 3000) - 1500;
    }
}

static uint32_t fill_text(char *text, uint8_t length_byte, uint8_t variant) {
    static const uint32_t lengths[] = {0, 0, 5, RECON_NOTE_MAX, 9};
    uint32_t length = lengths[length_byte % 5u];
    for (uint32_t position = 0; position < length; position++) text[position] = (char)('A' + position % ALPHABET);
    if (length > 0 && variant % 4u == 1) text[length / 2u] = '\t';
    if (length > 0 && variant % 4u == 2) text[0] = (char)0x7F;
    if (variant % 4u == 3 && length < FUZZ_TEXT_BYTES) text[length++] = 'x';
    return length;
}

static void subject_extras(const uint8_t *seed, books_recon_member_added *member) {
    static const uint32_t payees[] = {0, 17, 23, UINT32_MAX};
    static const fuzz_date october = {2026, 10, 3}, november = {2026, 11, 10};
    int32_t nights[] = {0, fuzz_days(october), fuzz_days(november), BOOKS_DAY_MIN - 1, BOOKS_DAY_MAX, INT32_MIN};
    bool extras = member->kind == BOOKS_MEMBER_REASON || (seed[13] & 0x80u) != 0;
    if (!extras) return;
    member->reason = (uint8_t)(seed[5] % 13u);
    member->undocumented = (uint8_t)((seed[5] >> 4) % 4u);
    member->night = nights[seed[6] % 6u];
    member->payee = payees[seed[7] % 4u];
}

static void spoil_member(uint8_t byte, fuzz_input *record) {
    switch (byte % 4u) {
    case 0: record->member.person = 0; break;
    case 1: record->seconds = 0; break;
    case 2: record->member.reserved[0] = 1; break;
    default: record->member.text_missing = 1; break;
    }
}

static void read_input_member(const uint8_t *seed, uint32_t used, fuzz_input *record) {
    books_recon_member_added *member = &record->member;
    bool spoiled = seed[0] % 8u == 7;
    member->match = input_match(seed[1], used);
    member->kind = spoiled ? (uint8_t)(seed[2] % 7u) : (uint8_t)(seed[2] % 5u + 1u);
    member->ref = member->kind == BOOKS_MEMBER_REASON ? 0 : (uint32_t)(seed[3] % 8u);
    member->person = FUZZ_PERSON;
    member->amount_cents = input_amount(seed[4], fixture_bound(member->kind, member->ref), seed + 8);
    if (member->kind == BOOKS_MEMBER_REASON && seed[4] % 8u <= 3) member->amount_cents = small_from(seed + 8) - 1000;
    subject_extras(seed, member);
    record->text_length = fill_text(record->text, seed[12], seed[13]);
    member->note_len = (uint8_t)(seed[13] % 4u == 3 ? record->text_length - 1u : record->text_length);
    if (spoiled) spoil_member(seed[14], record);
}

static void read_input_dissolve(const uint8_t *seed, uint32_t used, fuzz_input *record) {
    books_recon_dissolved *dissolved = &record->dissolved;
    record->dissolve = true;
    dissolved->match = input_match(seed[1], used);
    dissolved->person = FUZZ_PERSON;
    record->text_length = fill_text(record->text, (uint8_t)(seed[12] | 2u), seed[13]);
    dissolved->reason_len = (uint8_t)(seed[13] % 4u == 3 ? record->text_length - 1u : record->text_length);
    switch (seed[14] % 6u) {
    case 1: dissolved->person = 0; break;
    case 2: record->seconds = -1; break;
    case 3: dissolved->reserved[0] = 1; break;
    case 4: dissolved->text_missing = 1; break;
    default: break;
    }
}

void fuzz_read_input(const uint8_t *seed, uint32_t matches_used, fuzz_input *record) {
    memset(record, 0, sizeof *record);
    record->seconds = SECONDS;
    if (seed[0] % 8u == 6) read_input_dissolve(seed, matches_used, record);
    else read_input_member(seed, matches_used, record);
}
