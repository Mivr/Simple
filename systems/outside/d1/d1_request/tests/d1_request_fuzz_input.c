#include <string.h>

#include "systems/outside/d1/d1_request/tests/d1_request_fuzz_input.h"

enum { ID_POOL = 8, TEXT_POOL = 13, TABLE_POOL = 6, LANG_POOL = 5, TIME_POOL = 8, ARRIVAL_POOL = 5, BIG_TEXT = 1025,
       FOLD_KINDS = 4, CHANGES = 4, KINDS = 4 };

static const char *const id_texts[ID_POOL] = {
    "2b7e1516-28ae-4d2a-9f15-88094f3c4a01", "2b7e1516-28ae-4d2a-9f15-88094f3c4a02",
    "11111111-2222-4333-8444-000000000001", "00000000-0000-0000-0000-000000000000",
    "ffffffff-ffff-ffff-ffff-ffffffffffff", "80000000-0000-4000-8000-000000000000",
    "7fffffff-ffff-4fff-bfff-ffffffffffff", "00000000-0000-0000-0000-000000000001"};

static const char *const short_texts[TEXT_POOL - 3] = {
    NULL, "Иван Пример", " A.Na+club@GMail.com", "two@at@example.com", "\"quoted\\ back\"", "\x01\x1f\x7f",
    "ab\xff", "\xc3", "+000 000 000 002", "Mila.Ivanova+tag@Example.com"};

static const char *const tables[TABLE_POOL] = {"", "A1", "Тераса-1", "\xff", "B'3;--\"", "0123456789abcdef"};
static const char *const langs[LANG_POOL] = {"bg", "\0\0", "\xff\xfe", "e\0", "EN"};
static const int64_t times[TIME_POOL] = {INT64_MIN, INT64_MAX, -1, 0, 1796497200000000, 7258118399999999,
                                         7258118400000000, -1000000};
static const uint16_t arrivals[ARRIVAL_POOL] = {0, 1200, 1799, 1800, UINT16_MAX};

static uint8_t ids[ID_POOL][D1_ID_BYTES];
static char big[BIG_TEXT];

void fuzz_input_init(void) {
    static bool ready;
    if (ready) return;
    for (size_t index = 0; index < ID_POOL; index++) d1_request_fx_id(id_texts[index], ids[index]);
    memset(big, 'W', sizeof big);
    ready = true;
}

uint8_t d1_request_fuzz_byte(fuzz_input *input) { return input->place < input->size ? input->data[input->place++] : 0; }

uint16_t fuzz_u16(fuzz_input *input) {
    uint16_t low = d1_request_fuzz_byte(input);
    return (uint16_t)(low | (uint16_t)d1_request_fuzz_byte(input) << 8);
}

const uint8_t *d1_request_fuzz_id(uint8_t pick) { return ids[pick % ID_POOL]; }

int64_t d1_request_fuzz_time(uint8_t pick) { return times[pick % TIME_POOL]; }

static core_str_t text_of(uint8_t pick) {
    static char control[RESERVATIONS_NOTES_MAX];
    uint8_t slot = pick % TEXT_POOL;
    if (slot == TEXT_POOL - 3) return (core_str_t){big, RESERVATIONS_NAME_MAX};
    if (slot == TEXT_POOL - 2) return (core_str_t){big, BIG_TEXT};
    if (slot == TEXT_POOL - 1) {
        memset(control, 1, sizeof control);
        return (core_str_t){control, sizeof control};
    }
    if (short_texts[slot] == NULL) return (core_str_t){NULL, 0};
    return core_str_from_cstr(short_texts[slot]);
}

static void requested_fields(fuzz_input *input, reservations_requested *request) {
    uint8_t kind = d1_request_fuzz_byte(input);
    uint8_t arrival = d1_request_fuzz_byte(input);
    const char *table = tables[d1_request_fuzz_byte(input) % TABLE_POOL];
    request->change = 1u + d1_request_fuzz_byte(input) % CHANGES;
    request->kind = (kind & 0x80) != 0 ? kind : (uint8_t)(1u + kind % KINDS);
    request->fields = d1_request_fuzz_byte(input);
    request->texts = d1_request_fuzz_byte(input);
    request->party = d1_request_fuzz_byte(input);
    request->arrival_min = (arrival & 0x80) != 0 ? fuzz_u16(input) : arrivals[arrival % ARRIVAL_POOL];
    memcpy(request->table, table, strlen(table));
    memcpy(request->lang, langs[d1_request_fuzz_byte(input) % LANG_POOL], RESERVATIONS_LANG_BYTES);
    memcpy(request->resv, d1_request_fuzz_id(d1_request_fuzz_byte(input)), D1_ID_BYTES);
    memcpy(request->event, d1_request_fuzz_id(d1_request_fuzz_byte(input)), D1_ID_BYTES);
}

static void read_requested(fuzz_input *input, fuzz_fold *fold) {
    memset(&fold->request, 0, sizeof fold->request);
    requested_fields(input, &fold->request);
    fold->raw_texts = (fold->request.texts & 0x80) != 0;
    fold->request.texts = fold->raw_texts ? (uint8_t)(fold->request.texts & 0x7F) : 0;
    for (size_t field = 0; field < BENCH_TEXT_FIELDS; field++) fold->texts[field] = text_of(d1_request_fuzz_byte(input));
    fold->time_us = d1_request_fuzz_time(d1_request_fuzz_byte(input));
}

static void read_core(fuzz_input *input, fuzz_fold *fold) {
    memset(&fold->core, 0, sizeof fold->core);
    memcpy(fold->core.reservation, d1_request_fuzz_id(d1_request_fuzz_byte(input)), D1_ID_BYTES);
    memcpy(fold->core.event, d1_request_fuzz_id(d1_request_fuzz_byte(input)), D1_ID_BYTES);
    fold->core.status = d1_request_fuzz_byte(input);
    fold->core.party = d1_request_fuzz_byte(input);
    fold->core.arrival_min = fuzz_u16(input);
    fold->core.created_utc = d1_request_fuzz_time(d1_request_fuzz_byte(input));
    fold->time_us = d1_request_fuzz_time(d1_request_fuzz_byte(input));
}

static void read_outcome(fuzz_input *input, fuzz_fold *fold) {
    memset(&fold->outcome, 0, sizeof fold->outcome);
    fold->outcome.change = 1u + d1_request_fuzz_byte(input) % CHANGES;
    fold->outcome.applies = d1_request_fuzz_byte(input) & 1u;
    memcpy(fold->outcome.resv, d1_request_fuzz_id(d1_request_fuzz_byte(input)), D1_ID_BYTES);
    fold->time_us = d1_request_fuzz_time(d1_request_fuzz_byte(input));
}

void fuzz_read_fold(fuzz_input *input, fuzz_fold *fold) {
    uint8_t kind = d1_request_fuzz_byte(input) % FOLD_KINDS;
    if (kind == 0) {
        fold->kind = OUTSIDE_FOREIGN_RESERVATIONS_SET;
        read_core(input, fold);
    } else if (kind == 1 || kind == 2) {
        fold->kind = OUTSIDE_FOREIGN_RESERVATIONS_REQUESTED;
        read_requested(input, fold);
    } else {
        fold->kind = (d1_request_fuzz_byte(input) & 1u) != 0 ? OUTSIDE_FOREIGN_RESERVATIONS_APPLIED : OUTSIDE_FOREIGN_RESERVATIONS_FAILED;
        read_outcome(input, fold);
    }
}

static uint32_t requested_payload(const fuzz_fold *fold, unsigned char *room, uint32_t cap) {
    reservations_requested request = fold->request;
    uint16_t *lengths[BENCH_TEXT_FIELDS] = {&request.name_bytes, &request.phone_bytes, &request.email_bytes,
                                             &request.notes_bytes, &request.reason_bytes};
    uint32_t length = sizeof request;
    for (size_t field = 0; field < BENCH_TEXT_FIELDS; field++) {
        size_t len = fold->texts[field].len;
        *lengths[field] = (uint16_t)len;
        if (len == 0) continue;
        if (length + len <= cap) memcpy(room + length, fold->texts[field].ptr, len);
        if (!fold->raw_texts) request.texts |= (uint8_t)(1u << field);
        length += (uint32_t)len;
    }
    memcpy(room, &request, sizeof request);
    return length <= cap ? length : 0;
}

uint32_t fuzz_fold_payload(const fuzz_fold *fold, unsigned char *room, uint32_t cap) {
    if (fold->kind == OUTSIDE_FOREIGN_RESERVATIONS_REQUESTED) return requested_payload(fold, room, cap);
    if (fold->kind == OUTSIDE_FOREIGN_RESERVATIONS_SET) {
        memcpy(room, &fold->core, sizeof fold->core);
        return sizeof fold->core;
    }
    memcpy(room, &fold->outcome, sizeof fold->outcome);
    return sizeof fold->outcome;
}
