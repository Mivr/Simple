#include "systems/money/invoices/view_list/tests/view_list_fuzz_world.h"

#include <string.h>

#include "lib/rt/evcat/evcat.h"

static const char *const texts[] = {"", "Supplier A", "Lemon Stall EOOD", "Zed Zinc EOOD", "N1", "N1", "x", "line\nbreak\xFF\x01", "owner's card",
                                    "0123456789012345678901234567890123456789012345678901234567890123456789012345678901234567890123456789"};
static const char *const eiks[] = {"204123454", "175032867", "204123455", "204123459", "", "12345678", "2041234541234"};
static const char *const bics[] = {"XMPLBGSF", "", "BAD", "XMPLBGSF123"};
static const char *const ibans[FUZZ_IBANS] = {"BG31XMPL96611012345678", "BG70XMPL96611087654321", "BG00XMPL00000000000000", "DE89370400440532013000"};
static const char *const names[FUZZ_PEOPLE] = {"Ana Petrova", "Boris\x01Kolev", "", "\xD0\x92\xD0\xB5\xD1\x80\xD0\xB0", "Zed"};
static const int32_t days[] = {0, 20770, 20775, 20780, 20788, 20790, 20800, 10957, 47481, INT32_MIN, INT32_MAX, -1, 84006};
static const int32_t cents[] = {0, 1, 4530, 10000, 5000, 195, -1250, 100, INT32_MIN, INT32_MAX, 99999999, -99999999};
static const uint16_t currencies[] = {978, 978, 978, 975, 840, 999, 0, 1000, 65535};

uint64_t view_list_fuzz_next(fuzz_random *random) {
    uint64_t mixed = (random->state += 0x9E3779B97F4A7C15u);
    mixed = (mixed ^ (mixed >> 30)) * 0xBF58476D1CE4E5B9u;
    mixed = (mixed ^ (mixed >> 27)) * 0x94D049BB133111EBu;
    return mixed ^ (mixed >> 31);
}

uint32_t fuzz_below(fuzz_random *random, uint32_t limit) {
    return limit == 0 ? 0u : (uint32_t)(view_list_fuzz_next(random) % limit);
}

uint32_t fuzz_skewed(fuzz_random *random, uint32_t rare, uint32_t wide, uint32_t narrow) {
    return fuzz_below(random, rare) == 0 ? fuzz_below(random, wide) : fuzz_below(random, narrow);
}

static int64_t pick_time(fuzz_random *random) {
    const int64_t picks[] = {0, INT64_MIN, INT64_MAX, 1780000000, 1780500000, 1796292900, -5, 86400, 7258118400};
    return picks[fuzz_below(random, sizeof picks / sizeof picks[0])];
}

int64_t fuzz_world_now(fuzz_random *random) {
    const int64_t picks[] = {INT64_MIN, 0, 1780000000000000, 1781000000000000, 1796292900000000, INT64_MAX, 7258118400000000};
    if (fuzz_below(random, 3) == 0) return picks[fuzz_below(random, sizeof picks / sizeof picks[0])];
    return 1780000000000000 + (int64_t)fuzz_below(random, 4000000) * 1000000;
}

static money_invoices_text put_text(fuzz_random *random, uint32_t *pool_used) {
    const char *text = texts[fuzz_below(random, sizeof texts / sizeof texts[0])];
    money_invoices_text ref = {.offset = *pool_used, .length = (uint16_t)strlen(text), .capacity = (uint16_t)strlen(text)};
    uint32_t pick = fuzz_below(random, 24);
    if (pick == 0) return (money_invoices_text){.offset = UINT32_MAX, .length = 5, .capacity = 5};
    if (pick == 1) return (money_invoices_text){.offset = MONEY_INVOICES_POOL_BYTES - 2u, .length = 9, .capacity = 9};
    if (pick == 2) return (money_invoices_text){.offset = 0, .length = UINT16_MAX, .capacity = 1};
    if (*pool_used + ref.length > 4096u) return (money_invoices_text){0};
    memcpy(&vlb_invoices()->pool[*pool_used], text, ref.length);
    *pool_used += ref.length;
    return ref;
}

static void raw_codes(fuzz_random *random, money_invoices_record *record, uint32_t known_ibans) {
    const char *eik = eiks[fuzz_below(random, sizeof eiks / sizeof eiks[0])];
    const char *bic = bics[fuzz_below(random, sizeof bics / sizeof bics[0])];
    memset(record->eik, 0, sizeof record->eik);
    memset(record->bic, 0, sizeof record->bic);
    memcpy(record->eik, eik, strlen(eik) < sizeof record->eik ? strlen(eik) : sizeof record->eik);
    memcpy(record->bic, bic, strlen(bic) < sizeof record->bic ? strlen(bic) : sizeof record->bic);
    record->iban = (uint16_t)(fuzz_below(random, 5) == 0 ? 0u : fuzz_below(random, known_ibans + 2u));
    if (fuzz_below(random, 64) == 0) record->iban = UINT16_MAX;
}

static void raw_numbers(fuzz_random *random, money_invoices_record *record) {
    record->issued_day = days[fuzz_below(random, sizeof days / sizeof days[0])];
    record->tax_day = days[fuzz_below(random, sizeof days / sizeof days[0])];
    record->due_day = fuzz_below(random, 3) == 0 ? days[fuzz_below(random, sizeof days / sizeof days[0])] : 0;
    record->net_cents = cents[fuzz_below(random, sizeof cents / sizeof cents[0])];
    record->vat_cents = cents[fuzz_below(random, sizeof cents / sizeof cents[0])];
    record->gross_cents = cents[fuzz_below(random, sizeof cents / sizeof cents[0])];
    record->currency = currencies[fuzz_below(random, sizeof currencies / sizeof currencies[0])];
    record->size = (uint32_t)view_list_fuzz_next(random);
    record->seen_utc = pick_time(random);
    record->modified_utc = pick_time(random);
    record->decided_utc = pick_time(random);
}

static void raw_flags(fuzz_random *random, money_invoices_record *record) {
    const uint32_t refs[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, UINT32_MAX};
    record->reader_state = (uint8_t)(fuzz_below(random, 4) == 0 ? fuzz_below(random, 8) : INVOICES_READ);
    record->verdict = (uint8_t)(fuzz_skewed(random, 5, 4, 1));
    record->corrected = (uint16_t)(fuzz_skewed(random, 4, 65536, 1));
    record->kind = (uint8_t)(1u + fuzz_skewed(random, 6, 256, 4));
    record->method = (uint8_t)fuzz_skewed(random, 8, 256, 5);
    record->mime = (uint8_t)(1u + fuzz_skewed(random, 8, 256, 5));
    record->flags = (uint8_t)fuzz_skewed(random, 8, 256, 4);
    record->paid_by = (uint8_t)fuzz_skewed(random, 3, 6, 1);
    record->paid_ref = refs[fuzz_below(random, sizeof refs / sizeof refs[0])];
    record->decided_by = refs[fuzz_below(random, sizeof refs / sizeof refs[0])];
    record->review = (uint16_t)fuzz_skewed(random, 4, 65536, 1);
    record->text_missing = (uint16_t)fuzz_skewed(random, 6, 256, 1);
    for (size_t index = 0; index < INVOICES_FIELDS; index++) record->confidence[index] = (uint8_t)fuzz_skewed(random, 3, 256, 1);
}

static void raw_record(fuzz_random *random, uint32_t index, uint32_t *pool_used) {
    money_invoices_record *record = &vlb_invoices()->records[index];
    memset(record, 0, sizeof *record);
    raw_flags(random, record);
    raw_numbers(random, record);
    raw_codes(random, record, vlb_invoices()->n_ibans);
    for (size_t slot = 0; slot < MONEY_INVOICES_SLOTS; slot++) record->text[slot] = put_text(random, pool_used);
    for (size_t position = 0; position < sizeof record->checksum; position++) {
        record->checksum[position] = fuzz_below(random, 4) == 0 ? (uint8_t)view_list_fuzz_next(random) : (uint8_t)(index % 3u);
    }
}

static void raw_ledger(fuzz_random *random, fuzz_extent *extent) {
    for (uint32_t index = 0; index < extent->entries; index++) {
        money_ledger_shared_record *entry = &vlb_ledger()->entries[index];
        const char *name = texts[fuzz_below(random, 4)];
        entry->night = days[fuzz_below(random, 8)];
        entry->amount_cents = fuzz_below(random, 3) == 0 ? 4530 : cents[fuzz_below(random, sizeof cents / sizeof cents[0])];
        entry->direction = (uint8_t)(fuzz_below(random, 4) == 0 ? fuzz_below(random, 4) : 2);
        entry->kind = (uint8_t)(fuzz_below(random, 4) == 0 ? fuzz_below(random, 8) : 2);
        entry->flags = (uint8_t)(fuzz_below(random, 5) == 0 ? 16 : 0);
        vlb_ledger()->entry_text[index] = (money_ledger_shared_text){.offset = extent->ledger_pool, .counterparty_len = (uint8_t)strlen(name),
                                                                        .state = LEDGER_SHARED_TEXT_STORED};
        memcpy(&vlb_ledger()->pool[extent->ledger_pool], name, strlen(name));
        extent->ledger_pool += (uint32_t)strlen(name);
    }
    vlb_ledger()->n_entries = extent->entries;
    vlb_ledger()->pool_used = extent->ledger_pool;
}

static void raw_others(fuzz_random *random, fuzz_extent *extent) {
    for (uint32_t index = 0; index < extent->requests; index++) {
        vlb_bank()->request[index].status = (uint8_t)(fuzz_below(random, 5) == 0 ? fuzz_below(random, 6) : 1u + fuzz_below(random, 3));
    }
    vlb_bank()->n_requests = extent->requests;
    for (uint32_t index = 0; index < extent->people; index++) {
        money_venue_person *person = &vlb_venue()->people.person[index];
        person->number = index + 1u;
        person->active = 1;
        memcpy(person->name, names[index], strlen(names[index]));
    }
    vlb_venue()->people.n_people = extent->people;
    for (uint32_t index = 0; index < extent->ibans; index++) {
        vlb_invoices()->ibans[index].length = (uint8_t)strlen(ibans[index]);
        memcpy(vlb_invoices()->ibans[index].iban, ibans[index], strlen(ibans[index]));
    }
    vlb_invoices()->n_ibans = extent->ibans;
}

fuzz_extent fuzz_world_records(fuzz_random *random) {
    fuzz_extent extent = {.records = fuzz_below(random, FUZZ_RECORDS + 1u), .entries = fuzz_below(random, FUZZ_ENTRIES + 1u),
                          .requests = fuzz_below(random, FUZZ_REQUESTS + 1u), .people = fuzz_below(random, FUZZ_PEOPLE + 1u),
                          .ibans = fuzz_below(random, FUZZ_IBANS + 1u)};
    uint32_t pool_used = 0;
    vlb_invoices()->n_ibans = extent.ibans;
    for (uint32_t index = 0; index < extent.records; index++) raw_record(random, index, &pool_used);
    extent.pool = pool_used;
    vlb_invoices()->n_records = extent.records;
    vlb_invoices()->text_used = pool_used;
    raw_ledger(random, &extent);
    raw_others(random, &extent);
    return extent;
}

static void count_extent(fuzz_extent *extent) {
    uint32_t used = vlb_invoices()->text_used;
    extent->records = vlb_invoices()->n_records < MONEY_INVOICES_CAP ? vlb_invoices()->n_records : MONEY_INVOICES_CAP;
    extent->ibans = vlb_invoices()->n_ibans < MONEY_INVOICES_IBANS_CAP ? vlb_invoices()->n_ibans : MONEY_INVOICES_IBANS_CAP;
    if (used > extent->pool) extent->pool = used < MONEY_INVOICES_POOL_BYTES ? used : MONEY_INVOICES_POOL_BYTES;
}

static void stretch(fuzz_random *random, uint32_t *count, uint32_t extreme) {
    if (fuzz_below(random, 16) == 0) *count = extreme;
}

void fuzz_world_extremes(fuzz_random *random, fuzz_extent *extent) {
    count_extent(extent);
    stretch(random, &vlb_invoices()->n_records, fuzz_below(random, 2) == 0 ? UINT32_MAX : 8192u + fuzz_below(random, 4));
    stretch(random, &vlb_invoices()->text_used, UINT32_MAX);
    stretch(random, &vlb_invoices()->n_ibans, UINT32_MAX);
    stretch(random, &vlb_ledger()->n_entries, UINT32_MAX);
    stretch(random, &vlb_bank()->n_requests, UINT32_MAX);
    stretch(random, &vlb_venue()->people.n_people, UINT32_MAX);
}

void fuzz_world_clear(const fuzz_extent *extent) {
    memset(vlb_invoices()->records, 0, (size_t)extent->records * sizeof vlb_invoices()->records[0]);
    memset(vlb_invoices()->ibans, 0, (size_t)extent->ibans * sizeof vlb_invoices()->ibans[0]);
    memset(vlb_invoices()->pool, 0, extent->pool);
    vlb_invoices()->n_records = 0;
    vlb_invoices()->n_ibans = 0;
    vlb_invoices()->text_used = 0;
    memset(vlb_ledger()->entries, 0, (size_t)extent->entries * sizeof vlb_ledger()->entries[0]);
    memset(vlb_ledger()->entry_text, 0, (size_t)extent->entries * sizeof vlb_ledger()->entry_text[0]);
    memset(vlb_ledger()->pool, 0, extent->ledger_pool);
    vlb_ledger()->n_entries = 0;
    vlb_ledger()->pool_used = 0;
    memset(vlb_bank()->request, 0, (size_t)extent->requests * sizeof vlb_bank()->request[0]);
    vlb_bank()->n_requests = 0;
    memset(vlb_venue()->people.person, 0, (size_t)extent->people * sizeof vlb_venue()->people.person[0]);
    vlb_venue()->people.n_people = 0;
}
