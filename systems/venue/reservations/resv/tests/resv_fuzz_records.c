#include <string.h>

#include "systems/venue/reservations/resv/tests/resv_fuzz.h"

enum { TAIL_CAP = 1600 };

_Alignas(8) unsigned char resv_fuzz_payload[FUZZ_PAYLOAD_CAP];
const uint32_t fuzz_changes[FUZZ_CHANGES] = {0, 1, 2, 3, 4, 5, 0x7FFFFFFFu, UINT32_MAX};

typedef uint32_t (*builder)(const uint8_t *seed);

void resv_fuzz_id(uint8_t index, uint8_t identity[16]) {
    index = (uint8_t)(index % FUZZ_IDS);
    memset(identity, index == 1 ? 0xFF : 0, 16);
    if (index >= 2) bench_id(identity, index - 1u);
}

uint8_t fuzz_id_index(const uint8_t identity[16]) {
    uint8_t probe[16];
    for (uint8_t index = 0; index < FUZZ_IDS; index++) {
        resv_fuzz_id(index, probe);
        if (memcmp(probe, identity, sizeof probe) == 0) return index;
    }
    return FUZZ_IDS;
}

uint8_t fuzz_change_index(uint32_t change) {
    for (uint8_t index = 0; index < FUZZ_CHANGES; index++) {
        if (fuzz_changes[index] == change) return index;
    }
    return FUZZ_CHANGES;
}

uint64_t resv_fuzz_u64(const uint8_t *bytes) {
    uint64_t value;
    memcpy(&value, bytes, sizeof value);
    return value;
}

int64_t resv_fuzz_time(uint8_t selector, uint64_t raw) {
    static const int64_t edges[6] = {INT64_MIN, INT64_MAX, 0, -1, 1, (int64_t)BENCH_NOW};
    if (selector % 8u < 6u) return edges[selector % 8u];
    return (int64_t)raw;
}

static uint16_t extreme_length(uint8_t selector) {
    static const uint16_t edges[8] = {0, 0, 1, 12, 64, RESERVATIONS_NOTES_MAX, RESERVATIONS_NOTES_MAX + 1, UINT16_MAX};
    return edges[selector % 8u];
}

static uint32_t fill_tail(uint32_t fixed, uint32_t wanted, uint8_t selector) {
    uint32_t count = wanted > TAIL_CAP ? TAIL_CAP : wanted;
    if (selector % 4u == 3u && count > 0) count--;
    for (uint32_t index = 0; index < count; index++) {
        resv_fuzz_payload[fixed + index] = selector % 8u == 6u ? (unsigned char)0xFF : (unsigned char)('a' + index % 26u);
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

static void fill_core(reservations_core *core, const uint8_t *seed) {
    memset(core, 0, sizeof *core);
    resv_fuzz_id(seed[1], core->reservation);
    bench_event_id(core->event, 1u + seed[2] % 3u);
    if (seed[3] % 5u != 0u) resv_bench_table(core->table, seed[3] % 2u == 0u ? "booth-1" : "terrace-2");
    core->created_utc = resv_fuzz_time(seed[4], resv_fuzz_u64(seed + 8));
    core->updated_utc = resv_fuzz_time(seed[5], resv_fuzz_u64(seed + 8) + 1u);
    core->arrival_min = seed[6] % 2u == 0u ? UINT16_MAX : (uint16_t)(seed[6] * 7u);
    core->party = seed[7];
    core->status = (uint8_t)(seed[3] % 4u);
    core->lang[0] = seed[6] % 3u == 0u ? (char)0xFF : 'e';
    core->lang[1] = 'n';
    core->texts = seed[2];
}

static uint32_t core_record(const uint8_t *seed) {
    reservations_core core;
    uint16_t *lengths[5] = {&core.name_bytes, &core.phone_bytes, &core.email_bytes, &core.notes_bytes, &core.reason_bytes};
    uint32_t sum;
    fill_core(&core, seed);
    sum = set_lengths(lengths, seed);
    memcpy(resv_fuzz_payload, &core, sizeof core);
    return fill_tail(sizeof core, sum, seed[11]);
}

static uint32_t text_set_record(const uint8_t *seed) {
    reservations_text_set text;
    memset(&text, 0, sizeof text);
    resv_fuzz_id(seed[1], text.reservation);
    text.field = (uint8_t)(seed[3] % 8u);
    text.text_bytes = extreme_length(seed[12]);
    memcpy(resv_fuzz_payload, &text, sizeof text);
    return fill_tail(sizeof text, text.text_bytes, seed[11]);
}

static uint32_t cancelled_record(const uint8_t *seed) {
    reservations_cancelled cancelled;
    memset(&cancelled, 0, sizeof cancelled);
    resv_fuzz_id(seed[1], cancelled.reservation);
    cancelled.cancelled_utc = resv_fuzz_time(seed[4], resv_fuzz_u64(seed + 8));
    memcpy(resv_fuzz_payload, &cancelled, sizeof cancelled);
    return sizeof cancelled;
}

static uint32_t removal_record(const uint8_t *seed) {
    reservations_removal removal;
    resv_fuzz_id(seed[1], removal.reservation);
    memcpy(resv_fuzz_payload, &removal, sizeof removal);
    return sizeof removal;
}

static uint32_t outside_record(const uint8_t *seed) {
    reservations_outside outside;
    memset(&outside, 0, sizeof outside);
    resv_fuzz_id(seed[1], outside.reservation);
    outside.updated_utc = resv_fuzz_time(seed[4], resv_fuzz_u64(seed + 8));
    outside.fields = seed[6];
    memcpy(resv_fuzz_payload, &outside, sizeof outside);
    return sizeof outside;
}

static uint32_t requested_record(const uint8_t *seed) {
    reservations_requested made;
    uint16_t *lengths[5] = {&made.name_bytes, &made.phone_bytes, &made.email_bytes, &made.notes_bytes, &made.reason_bytes};
    uint32_t sum;
    memset(&made, 0, sizeof made);
    resv_fuzz_id(seed[1], made.resv);
    bench_event_id(made.event, 1u + seed[2] % 3u);
    if (seed[3] % 5u != 0u) resv_bench_table(made.table, "booth-1");
    made.change = fuzz_changes[seed[4] % FUZZ_CHANGES];
    made.kind = seed[5] % 2u == 0u ? (uint8_t)(1u + seed[5] / 2u % 4u) : seed[5];
    made.fields = seed[6];
    made.party = seed[7];
    made.texts = seed[2];
    made.arrival_min = (uint16_t)(seed[10] * 9u);
    sum = set_lengths(lengths, seed);
    memcpy(resv_fuzz_payload, &made, sizeof made);
    return fill_tail(sizeof made, sum, seed[11]);
}

static uint32_t outcome_record(const uint8_t *seed) {
    reservations_outcome outcome;
    memset(&outcome, 0, sizeof outcome);
    outcome.change = fuzz_changes[seed[4] % FUZZ_CHANGES];
    if (seed[5] % 3u == 0u) {
        outcome.kind = seed[6];
        outcome.fields = seed[7];
        outcome.texts = seed[2];
        outcome.applies = seed[10];
        resv_fuzz_id(seed[1], outcome.resv);
    }
    if (seed[3] % 3u != 0u) memcpy(outcome.reason, "website: busy", 13);
    if (seed[3] % 3u == 2u) outcome.reason[RESERVATIONS_OUTCOME_REASON_BYTES - 1] = (char)seed[11];
    memcpy(resv_fuzz_payload, &outcome, sizeof outcome);
    return sizeof outcome;
}

static uint32_t forgotten_record(const uint8_t *seed) {
    reservations_forgotten forgotten = {fuzz_changes[seed[4] % FUZZ_CHANGES], 0};
    memcpy(resv_fuzz_payload, &forgotten, sizeof forgotten);
    return sizeof forgotten;
}

static uint32_t rejected_record(const uint8_t *seed) {
    reservations_rejected rejected;
    memset(&rejected, 0, sizeof rejected);
    resv_fuzz_id(seed[1], rejected.reservation);
    rejected.command = seed[3];
    rejected.reason = seed[5];
    memcpy(resv_fuzz_payload, &rejected, sizeof rejected);
    return sizeof rejected;
}

static uint32_t tick_record(const uint8_t *seed) {
    clock_tick tick = {.missed = seed[5], .reserved = 0};
    memcpy(resv_fuzz_payload, &tick, sizeof tick);
    return sizeof tick;
}

fuzz_record resv_fuzz_fold_record(const uint8_t *seed) {
    static const uint16_t kinds[FUZZ_FOLD_KINDS] = {
        RESERVATIONS_SET,      RESERVATIONS_TEXT_SET, RESERVATIONS_CANCELLED_AT, RESERVATIONS_REMOVED,
        RESERVATIONS_CHANGED_OUTSIDE, RESERVATIONS_REQUESTED, RESERVATIONS_APPLIED, RESERVATIONS_FAILED,
        RESERVATIONS_CHANGE_FORGOTTEN, RESERVATIONS_REJECTED,
    };
    static const builder builders[FUZZ_FOLD_KINDS] = {
        core_record,      text_set_record, cancelled_record, removal_record,   outside_record,
        requested_record, outcome_record,  outcome_record,   forgotten_record, rejected_record,
    };
    uint8_t choice = (uint8_t)(seed[0] % FUZZ_FOLD_KINDS);
    return (fuzz_record){kinds[choice], builders[choice](seed)};
}

fuzz_record resv_fuzz_step_record(const uint8_t *seed) {
    static const uint16_t kinds[FUZZ_STEP_KINDS] = {
        RESERVATIONS_PUT,   RESERVATIONS_PUT_CANCELLED, RESERVATIONS_DROP,
        RESERVATIONS_APPLY, RESERVATIONS_FAIL,          RESERVATIONS_CLOCK_TICK,
    };
    static const builder builders[FUZZ_STEP_KINDS] = {
        core_record, cancelled_record, removal_record, outcome_record, outcome_record, tick_record,
    };
    uint8_t choice = (uint8_t)(seed[0] % FUZZ_STEP_KINDS);
    return (fuzz_record){kinds[choice], builders[choice](seed)};
}
