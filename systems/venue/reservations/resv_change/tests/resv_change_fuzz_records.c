#include <string.h>

#include "systems/venue/reservations/resv_change/tests/resv_change_fuzz.h"

enum { TAIL_CAP = 1600, NAME_AT = 0, PHONE_AT = 1, EMAIL_AT = 2, NOTES_AT = 3, REASON_AT = 4 };

_Alignas(8) unsigned char resv_change_fuzz_payload[FUZZ_PAYLOAD_CAP];
const uint32_t resv_change_fuzz_changes[FUZZ_CHANGES] = {0, 1, 2, 3, 4, 5, 0x7FFFFFFFu, UINT32_MAX};

typedef uint32_t (*builder)(const uint8_t *seed);

void fuzz_id(uint8_t index, uint8_t identity[16]) {
    index = (uint8_t)(index % FUZZ_IDS);
    memset(identity, index == 1 ? 0xFF : 0, 16);
    if (index >= 2) resv_change_bench_id(identity, index - 1u);
}

uint64_t resv_change_fuzz_u64(const uint8_t *bytes) {
    uint64_t value;
    memcpy(&value, bytes, sizeof value);
    return value;
}

int64_t resv_change_fuzz_time(uint8_t selector, uint64_t raw) {
    static const int64_t edges[6] = {INT64_MIN, INT64_MAX, 0, -1, 1, (int64_t)BENCH_NOW * 1000000};
    if (selector % 8u < 6u) return edges[selector % 8u];
    return (int64_t)raw;
}

static unsigned event_pick(uint8_t selector) {
    return selector % 8u < 5u ? 1u : 1u + selector % FUZZ_EVENTS;
}

static void table_of(char table[16], uint8_t selector) {
    static const char *const names[5] = {"booth-1", "booth-2", "terrace-2", "", "b2\0z"};
    memset(table, 0, 16);
    if (selector % 7u == 5u) table[0] = (char)0xC3;
    else if (selector % 7u == 6u) memset(table, 'x', 16);
    else memcpy(table, names[selector % 7u % 5u], selector % 7u == 4u ? 4u : strlen(names[selector % 7u]));
}

static uint16_t extreme_length(uint8_t selector) {
    static const uint16_t edges[8] = {0, 0, 1, 12, 64, RESERVATIONS_NOTES_MAX, RESERVATIONS_NOTES_MAX + 1, UINT16_MAX};
    return edges[selector % 8u];
}

static uint32_t fill_tail(uint32_t fixed, uint32_t wanted, uint8_t selector) {
    uint32_t count = wanted > TAIL_CAP ? TAIL_CAP : wanted;
    for (uint32_t index = 0; index < count; index++) {
        resv_change_fuzz_payload[fixed + index] = selector % 5u == 4u ? (unsigned char)0xFF : (unsigned char)('a' + index % 26u);
    }
    return fixed + count;
}

static uint32_t set_lengths(uint16_t *lengths[5], const uint8_t *seed) {
    uint32_t sum = 0;
    uint32_t bits = (uint32_t)seed[12] | ((uint32_t)seed[13] << 8) | ((uint32_t)seed[14] << 16);
    for (size_t field = 0; field < 5; field++) {
        *lengths[field] = seed[15] % 2u == 0u ? 0 : extreme_length((uint8_t)(bits >> (3u * field)));
        sum += *lengths[field];
    }
    return sum;
}

static uint32_t core_record(const uint8_t *seed) {
    reservations_core core;
    uint16_t *lengths[5] = {&core.name_bytes, &core.phone_bytes, &core.email_bytes, &core.notes_bytes, &core.reason_bytes};
    memset(&core, 0, sizeof core);
    fuzz_id(seed[1], core.reservation);
    resv_change_bench_event_id(core.event, event_pick(seed[2]));
    table_of(core.table, seed[3]);
    core.created_utc = resv_change_fuzz_time(seed[4], resv_change_fuzz_u64(seed + 8));
    core.updated_utc = resv_change_fuzz_time(seed[5], resv_change_fuzz_u64(seed + 8) + 1u);
    core.arrival_min = seed[6] % 2u == 0u ? UINT16_MAX : (uint16_t)(seed[6] * 7u);
    core.party = seed[7];
    core.status = seed[3] % 5u == 0u ? RESERVATIONS_STATUS_CANCELLED : (seed[3] % 11u == 0u ? seed[3] : RESERVATIONS_STATUS_ACTIVE);
    core.lang[0] = seed[6] % 3u == 0u ? (char)0xFF : 'e';
    core.lang[1] = 'n';
    core.texts = seed[2];
    memcpy(resv_change_fuzz_payload, &core, sizeof core);
    return fill_tail(sizeof core, set_lengths(lengths, seed), seed[11]);
}

static uint32_t requested_record(const uint8_t *seed) {
    reservations_requested made;
    uint16_t *lengths[5] = {&made.name_bytes, &made.phone_bytes, &made.email_bytes, &made.notes_bytes, &made.reason_bytes};
    memset(&made, 0, sizeof made);
    fuzz_id(seed[1], made.resv);
    resv_change_bench_event_id(made.event, event_pick(seed[2]));
    table_of(made.table, seed[3]);
    made.change = resv_change_fuzz_changes[seed[4] % FUZZ_CHANGES];
    made.kind = seed[5] % 2u == 0u ? (uint8_t)(1u + seed[5] / 2u % 4u) : seed[5];
    made.fields = seed[6];
    made.party = seed[7];
    made.texts = seed[2];
    made.arrival_min = (uint16_t)(seed[10] * 9u);
    made.person = seed[9];
    return fill_tail(sizeof made, set_lengths(lengths, seed), seed[11]);
}

static uint32_t outcome_record(const uint8_t *seed) {
    reservations_outcome outcome;
    memset(&outcome, 0, sizeof outcome);
    outcome.change = resv_change_fuzz_changes[seed[4] % FUZZ_CHANGES];
    if (seed[5] % 3u == 0u) {
        outcome.kind = seed[6];
        outcome.fields = seed[7];
        outcome.texts = seed[2];
        outcome.applies = seed[10];
        fuzz_id(seed[1], outcome.resv);
    }
    if (seed[3] % 3u != 0u) memcpy(outcome.reason, "website: busy", 13);
    memcpy(resv_change_fuzz_payload, &outcome, sizeof outcome);
    return sizeof outcome;
}

static uint32_t forgotten_record(const uint8_t *seed) {
    reservations_forgotten forgotten = {resv_change_fuzz_changes[seed[4] % FUZZ_CHANGES], 0};
    memcpy(resv_change_fuzz_payload, &forgotten, sizeof forgotten);
    return sizeof forgotten;
}

fuzz_record resv_change_fuzz_fold_record(const uint8_t *seed) {
    static const uint16_t kinds[FUZZ_FOLD_KINDS] = {
        RESERVATIONS_SET,     RESERVATIONS_SET,     RESERVATIONS_REQUESTED, RESERVATIONS_REQUESTED,
        RESERVATIONS_APPLIED, RESERVATIONS_FAILED,  RESERVATIONS_CHANGE_FORGOTTEN,
    };
    static const builder builders[FUZZ_FOLD_KINDS] = {
        core_record, core_record, requested_record, requested_record, outcome_record, outcome_record, forgotten_record,
    };
    uint8_t choice = (uint8_t)(seed[0] % FUZZ_FOLD_KINDS);
    return (fuzz_record){kinds[choice], builders[choice](seed)};
}

static call_request call_of(const uint8_t *seed, uint16_t tool, bool *holds) {
    call_request call = resv_change_bench_call(tool);
    uint8_t flaw = seed[9] % 32u;
    switch (flaw) {
    case 1: call.ticket.tool = CALL_TOOL_MAX + 1; break;
    case 2: call.ticket.caller = 0; break;
    case 3: call.address.system = CALL_SYSTEM_MAX + 1; break;
    case 4: call.address.slot = 0; break;
    case 5: call.args_bytes = CALL_ARGS_MAX + 1u; break;
    default: break;
    }
    *holds = flaw == 0 || flaw > 5;
    return call;
}

static void ask_common(fuzz_ask *ask, const uint8_t *seed) {
    static const uint16_t arrivals[8] = {0, 1, 1290, 1439, 1440, 5999, 6000, UINT16_MAX};
    memset(ask, 0, sizeof *ask);
    fuzz_id(seed[1], ask->resv);
    resv_change_bench_event_id(ask->event, event_pick(seed[2]));
    table_of(ask->table, seed[4]);
    ask->party = seed[5] % 4u == 0u ? seed[5] : (uint8_t)(2u + seed[5] % 5u);
    ask->arrival = arrivals[seed[6] % 8u];
    ask->time_us = seed[10] % 4u == 0u ? resv_change_fuzz_time(seed[10] / 4u, resv_change_fuzz_u64(seed + 8))
            : (int64_t)BENCH_NOW * 1000000 + seed[10] % 4u - 1;
    ask->tail = resv_change_fuzz_payload;
}

static uint32_t book_record(const uint8_t *seed, fuzz_ask *ask) {
    reservations_book book = {.party = ask->party, .arrival_min = ask->arrival};
    book.call = call_of(seed, RESERVATIONS_TOOL_BOOK, &ask->call_holds);
    memset(ask->resv, 0, 16);
    memcpy(book.event, ask->event, 16);
    memcpy(book.table, ask->table, 16);
    memcpy(book.lang, seed[3] % 4u == 0u ? "E\xFF" : "en", 2);
    memcpy(ask->lang, book.lang, 2);
    book.name_bytes = (uint16_t)(seed[12] % 3u);
    book.phone_bytes = (uint16_t)(seed[13] % 3u * 11u);
    book.email_bytes = (uint16_t)(seed[14] % 3u * 7u);
    book.notes_bytes = seed[15] % 5u == 0u ? RESERVATIONS_NOTES_MAX : (uint16_t)(seed[15] % 4u);
    ask->lengths[NAME_AT] = book.name_bytes;
    ask->lengths[PHONE_AT] = book.phone_bytes;
    ask->lengths[EMAIL_AT] = book.email_bytes;
    ask->lengths[NOTES_AT] = book.notes_bytes;
    ask->fields = RESERVATIONS_CHANGE_FIELDS_ALL;
    memcpy(resv_change_fuzz_payload, &book, sizeof book);
    ask->tail = resv_change_fuzz_payload + sizeof book;
    return fill_tail(sizeof book, (uint32_t)book.name_bytes + book.phone_bytes + book.email_bytes + book.notes_bytes, seed[11]);
}

static void clear_unused(reservations_update *update) {
    if ((update->fields & RESERVATIONS_CHANGE_TABLE) == 0) memset(update->table, 0, sizeof update->table);
    if ((update->fields & RESERVATIONS_CHANGE_PARTY) == 0) update->party = 0;
    if ((update->fields & RESERVATIONS_CHANGE_ARRIVAL) == 0) update->arrival_min = 0;
    if ((update->fields & RESERVATIONS_CHANGE_NOTES) == 0) update->notes_bytes = 0;
}

static uint32_t update_record(const uint8_t *seed, fuzz_ask *ask) {
    reservations_update update = {.party = ask->party, .arrival_min = ask->arrival,
                                  .fields = seed[3] % 4u == 0u ? seed[3] : (uint8_t)(1u + seed[3] % 15u)};
    update.call = call_of(seed, RESERVATIONS_TOOL_UPDATE, &ask->call_holds);
    memcpy(update.reservation, ask->resv, 16);
    memcpy(update.table, ask->table, 16);
    update.notes_bytes = seed[15] % 3u == 0u ? 0u : (uint16_t)(seed[15] % 7u * 5u);
    if (seed[7] % 4u != 0u) clear_unused(&update);
    ask->fields = update.fields;
    ask->party = update.party;
    ask->arrival = update.arrival_min;
    memcpy(ask->table, update.table, 16);
    ask->lengths[NOTES_AT] = update.notes_bytes;
    memcpy(resv_change_fuzz_payload, &update, sizeof update);
    ask->tail = resv_change_fuzz_payload + sizeof update;
    return fill_tail(sizeof update, update.notes_bytes, seed[11]);
}

static uint32_t cancel_record(const uint8_t *seed, fuzz_ask *ask) {
    reservations_cancel cancel = {.reason_bytes = seed[15] % 3u == 0u ? 0u : (uint16_t)(seed[15] % 9u * 13u)};
    cancel.call = call_of(seed, RESERVATIONS_TOOL_CANCEL, &ask->call_holds);
    memcpy(cancel.reservation, ask->resv, 16);
    ask->fields = RESERVATIONS_CHANGE_STATUS;
    ask->lengths[REASON_AT] = cancel.reason_bytes;
    memcpy(resv_change_fuzz_payload, &cancel, sizeof cancel);
    ask->tail = resv_change_fuzz_payload + sizeof cancel;
    return fill_tail(sizeof cancel, cancel.reason_bytes, seed[11]);
}

static uint32_t reinstate_record(const uint8_t *seed, fuzz_ask *ask) {
    reservations_reinstate reinstate;
    memset(&reinstate, 0, sizeof reinstate);
    reinstate.call = call_of(seed, RESERVATIONS_TOOL_REINSTATE, &ask->call_holds);
    memcpy(reinstate.reservation, ask->resv, 16);
    ask->fields = RESERVATIONS_CHANGE_STATUS;
    memcpy(resv_change_fuzz_payload, &reinstate, sizeof reinstate);
    return sizeof reinstate;
}

fuzz_record resv_change_fuzz_step_record(const uint8_t *seed, fuzz_ask *ask) {
    static const uint16_t kinds[4] = {RESERVATIONS_BOOK, RESERVATIONS_UPDATE, RESERVATIONS_CANCEL, RESERVATIONS_REINSTATE};
    uint8_t choice = (uint8_t)(seed[0] % 4u);
    ask_common(ask, seed);
    ask->kind = kinds[choice];
    if (choice == 0) return (fuzz_record){kinds[choice], book_record(seed, ask)};
    if (choice == 1) return (fuzz_record){kinds[choice], update_record(seed, ask)};
    if (choice == 2) return (fuzz_record){kinds[choice], cancel_record(seed, ask)};
    return (fuzz_record){kinds[choice], reinstate_record(seed, ask)};
}
