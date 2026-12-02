#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/demo/exit/tests/exit_damage_cases.h"

enum {
    FLIP = 0x01,
    KIND_FLIP = 0x08,
    LENGTH_FLIP = 0x08,
    ABSENT_SYSTEM = 9,
    GROUP_MAX_RAISED_FLIP = 0x06,
    GROUP_MAX_ZERO_FLIP = 0x02,
    GROUP_MAX_BYTE = 18,
    ASK_AMOUNT_AT = 8,
    ASK_RESERVED_AT = 14,
    HEAD_SEQ_AT = 8,
    HEAD_CAUSE_AT = 16,
    HEAD_TIME_AT = 24,
    HEAD_KIND_HIGH_AT = 5,
    HEAD_RESERVED_AT = 6,
    PICKS = 3
};

static const uint32_t record_bytes_hit[] = {0, 4, 8, 10, 11, 12};
static const uint32_t head_bytes_hit[] = {0, 4, 6, 8, 16, 24, EV_HEAD_BYTES};
static const uint32_t commit_bytes_hit[] = {0, 4, 8, 10, 12, 16, 20, 24, 32, 39};
static const uint32_t header_bytes_hit[] = {0, 8, 12, 16, 20, 24, 32, 59, 60, 63};

static void add(exit_case_list *list, exit_damage damage, exit_damage_expect expect) {
    if (list->count >= list->cap) return;
    list->cases[list->count].damage = damage;
    list->cases[list->count].expect = expect;
    list->count++;
}

static exit_damage_expect refused(evhost_rc host, evreplay_rc replay, uint64_t offset) {
    return (exit_damage_expect){.answer = EXIT_REFUSED, .host = host, .replay = replay, .replay_offset = offset};
}

static exit_damage_expect opens(evreplay_rc replay, uint64_t offset) {
    return (exit_damage_expect){.answer = EXIT_OPENS, .host = EVHOST_OK, .replay = replay, .replay_offset = offset};
}

static exit_damage_expect cut(uint64_t torn) {
    return (exit_damage_expect){.answer = EXIT_CUT, .host = EVHOST_OK, .replay = EVREPLAY_SAME, .torn_bytes = torn};
}

static exit_damage plain(uint64_t offset) {
    return (exit_damage){.offset = offset, .flip = FLIP, .seal = EXIT_NO_SEAL};
}

static exit_damage sealed(const exit_record *record, uint32_t byte, uint8_t flip) {
    return (exit_damage){.offset = record->offset + byte, .flip = flip, .seal = EXIT_SEAL_RECORD,
                         .record_at = record->offset, .record_bytes = record->size};
}

static uint32_t picked_group(uint32_t pick) {
    static const uint32_t which[PICKS] = {0, UINT32_MAX - 1u, UINT32_MAX};
    return exit_step_group(which[pick]);
}

static void unsealed_record(exit_case_list *list, const exit_record *record) {
    uint64_t head = record->offset + exit_head_at(record);
    for (uint32_t index = 0; index < sizeof record_bytes_hit / sizeof record_bytes_hit[0]; index++) {
        add(list, plain(record->offset + record_bytes_hit[index]), refused(EVHOST_CORRUPT, EVREPLAY_CORRUPT, 0));
    }
    for (uint32_t index = 0; index < sizeof head_bytes_hit / sizeof head_bytes_hit[0]; index++) {
        add(list, plain(head + head_bytes_hit[index]), refused(EVHOST_CORRUPT, EVREPLAY_CORRUPT, 0));
    }
    add(list, plain(record->offset + record->size - 1u), refused(EVHOST_CORRUPT, EVREPLAY_CORRUPT, 0));
}

void exit_cases_unsealed_records(exit_case_list *list) {
    for (uint32_t pick = 0; pick < PICKS; pick++) {
        uint32_t group = picked_group(pick);
        uint32_t records = exit_damage_base.groups[group].records;
        unsealed_record(list, &exit_base_records[exit_record_of(group, 0)]);
        unsealed_record(list, &exit_base_records[exit_record_of(group, records / 2u)]);
        unsealed_record(list, &exit_base_records[exit_record_of(group, records - 1u)]);
    }
}

static void unsealed_commit(exit_case_list *list, uint32_t group) {
    const exit_group *chosen = &exit_damage_base.groups[group];
    bool last = group == exit_last_group();
    uint64_t torn = chosen->commit - chosen->start + RAWFILE_COMMIT_BYTES;
    for (uint32_t index = 0; index < sizeof commit_bytes_hit / sizeof commit_bytes_hit[0]; index++) {
        exit_damage damage = plain(chosen->commit + commit_bytes_hit[index]);
        add(list, damage, last ? cut(torn) : refused(EVHOST_CORRUPT, EVREPLAY_CORRUPT, 0));
    }
}

void exit_cases_unsealed_commits(exit_case_list *list, bool last) {
    if (last) {
        unsealed_commit(list, exit_last_group());
        return;
    }
    unsealed_commit(list, 0);
    unsealed_commit(list, picked_group(0));
    unsealed_commit(list, picked_group(1));
}

static exit_damage header_damage(uint32_t byte, uint8_t flip, uint8_t seal) {
    return (exit_damage){.offset = byte, .flip = flip, .seal = seal};
}

static exit_damage_expect file_value_changed(void) {
    uint64_t after_header = exit_damage_base.size - RAWFILE_HEADER_BYTES;
    if (after_header > (uint64_t)EXIT_GROUP_BYTES + RAWFILE_COMMIT_BYTES) {
        return refused(EVHOST_CORRUPT, EVREPLAY_CORRUPT, 0);
    }
    return cut(after_header);
}

void exit_cases_header(exit_case_list *list, uint8_t seal) {
    for (uint32_t index = 0; index < sizeof header_bytes_hit / sizeof header_bytes_hit[0]; index++) {
        uint32_t byte = header_bytes_hit[index];
        bool kept_by_seal = byte == 16u || byte == 24u || byte >= 60u;
        if (seal == EXIT_SEAL_HEADER && kept_by_seal) continue;
        add(list, header_damage(byte, FLIP, seal), refused(EVHOST_CORRUPT, EVREPLAY_CORRUPT, 0));
    }
    if (seal != EXIT_SEAL_HEADER) return;
    add(list, header_damage(GROUP_MAX_BYTE, GROUP_MAX_RAISED_FLIP, seal), refused(EVHOST_GROUP, EVREPLAY_ARG, 0));
    add(list, header_damage(GROUP_MAX_BYTE, GROUP_MAX_ZERO_FLIP, seal), refused(EVHOST_CORRUPT, EVREPLAY_CORRUPT, 0));
    add(list, header_damage(24, FLIP, seal), file_value_changed());
}

static bool is_event(const exit_record *record) {
    return record->type == RAWFILE_EVENT;
}

static uint32_t find_in_group(uint32_t group, bool from_end, bool (*wanted)(uint32_t index)) {
    const exit_group *chosen = &exit_damage_base.groups[group];
    for (uint32_t step = 0; step < chosen->records; step++) {
        uint32_t index = chosen->first + (from_end ? chosen->records - 1u - step : step);
        if (wanted(index)) return index;
    }
    return EXIT_NOT_FOUND;
}

static bool is_output(uint32_t index) {
    return is_event(&exit_base_records[index]) && exit_base_records[index].cause != 0;
}

static bool is_input_with_output(uint32_t index) {
    const exit_record *record = &exit_base_records[index];
    const exit_record *next;
    if (!is_event(record) || record->cause != 0 || index + 1u >= exit_damage_base.record_count) return false;
    next = &exit_base_records[index + 1u];
    return next->group == record->group && next->system == record->system && next->cause != 0;
}

static bool is_received(uint32_t index) {
    return exit_base_records[index].type == RAWFILE_RECEIVED;
}

static bool is_any_event(uint32_t index) {
    return is_event(&exit_base_records[index]);
}

static void resealed_output(exit_case_list *list, uint32_t index) {
    const exit_record *record;
    uint32_t head;
    if (index == EXIT_NOT_FOUND) return;
    record = &exit_base_records[index];
    head = (uint32_t)exit_head_at(record);
    add(list, sealed(record, head + EV_HEAD_BYTES, FLIP), opens(EVREPLAY_DIFFERENT, record->offset));
    add(list, sealed(record, head + HEAD_CAUSE_AT, FLIP), opens(EVREPLAY_DIFFERENT, record->offset));
    add(list, sealed(record, head + HEAD_TIME_AT, FLIP), opens(EVREPLAY_DIFFERENT, record->offset));
}

void exit_cases_resealed_outputs(exit_case_list *list) {
    for (uint32_t pick = 0; pick < PICKS; pick++) {
        uint32_t group = picked_group(pick);
        resealed_output(list, find_in_group(group, false, is_output));
        resealed_output(list, find_in_group(group, true, is_output));
    }
}

static void resealed_input(exit_case_list *list, uint32_t index) {
    const exit_record *record;
    uint64_t output_at;
    if (index == EXIT_NOT_FOUND) return;
    record = &exit_base_records[index];
    output_at = exit_base_records[index + 1u].offset;
    add(list, sealed(record, RAWFILE_EVENT_HEAD_AT + EV_HEAD_BYTES, FLIP), opens(EVREPLAY_DIFFERENT, output_at));
    add(list, sealed(record, RAWFILE_EVENT_HEAD_AT + HEAD_TIME_AT, FLIP), opens(EVREPLAY_DIFFERENT, output_at));
    add(list, sealed(record, RAWFILE_EVENT_HEAD_AT + HEAD_CAUSE_AT, FLIP), opens(EVREPLAY_ORPHAN, record->offset));
}

static void resealed_received(exit_case_list *list, uint32_t index) {
    const exit_record *record;
    if (index == EXIT_NOT_FOUND) return;
    record = &exit_base_records[index];
    add(list, sealed(record, RAWFILE_RECEIVED_HEAD_AT + EV_HEAD_BYTES, FLIP), opens(EVREPLAY_LINK, record->offset));
}

void exit_cases_resealed_inputs(exit_case_list *list) {
    for (uint32_t pick = 0; pick < PICKS; pick++) {
        uint32_t group = picked_group(pick);
        resealed_input(list, find_in_group(group, false, is_input_with_output));
        resealed_input(list, find_in_group(group, true, is_input_with_output));
        resealed_received(list, find_in_group(group, false, is_received));
        resealed_received(list, find_in_group(group, true, is_received));
    }
}

static void resealed_head_values(exit_case_list *list, const exit_record *record) {
    uint8_t system_flip = (uint8_t)(exit_byte_of_base(record->offset + 8u) ^ ABSENT_SYSTEM);
    add(list, sealed(record, RAWFILE_EVENT_HEAD_AT + HEAD_SEQ_AT, FLIP), refused(EVHOST_SEQUENCE, EVREPLAY_SEQUENCE, record->offset));
    add(list, sealed(record, RAWFILE_EVENT_HEAD_AT + HEAD_KIND_HIGH_AT, KIND_FLIP),
        refused(EVHOST_SEQUENCE, EVREPLAY_SEQUENCE, record->offset));
    add(list, sealed(record, 8u, system_flip), refused(EVHOST_SYSTEMS, EVREPLAY_SYSTEMS, record->offset));
}

static void resealed_head_framing(exit_case_list *list, const exit_record *record) {
    add(list, sealed(record, RAWFILE_EVENT_HEAD_AT + HEAD_RESERVED_AT, FLIP), refused(EVHOST_CORRUPT, EVREPLAY_CORRUPT, 0));
    add(list, sealed(record, RAWFILE_EVENT_HEAD_AT, LENGTH_FLIP), refused(EVHOST_CORRUPT, EVREPLAY_CORRUPT, 0));
    add(list, sealed(record, 11u, FLIP), refused(EVHOST_CORRUPT, EVREPLAY_CORRUPT, 0));
    add(list, sealed(record, 12u, FLIP), refused(EVHOST_CORRUPT, EVREPLAY_CORRUPT, 0));
}

static void resealed_head(exit_case_list *list, uint32_t index) {
    if (index == EXIT_NOT_FOUND) return;
    resealed_head_values(list, &exit_base_records[index]);
    resealed_head_framing(list, &exit_base_records[index]);
}

void exit_cases_resealed_heads(exit_case_list *list) {
    for (uint32_t pick = 0; pick < PICKS; pick++) {
        uint32_t group = picked_group(pick);
        resealed_head(list, find_in_group(group, false, is_any_event));
        resealed_head(list, find_in_group(group, true, is_any_event));
    }
}

static exit_record commit_of(uint32_t group) {
    const exit_group *chosen = &exit_damage_base.groups[group];
    return (exit_record){.offset = chosen->commit, .size = RAWFILE_COMMIT_BYTES};
}

static void resealed_commit_counts(exit_case_list *list, uint32_t group) {
    exit_record commit = commit_of(group);
    add(list, sealed(&commit, 16u, LENGTH_FLIP), refused(EVHOST_CORRUPT, EVREPLAY_CORRUPT, 0));
    add(list, sealed(&commit, 20u, FLIP), refused(EVHOST_CORRUPT, EVREPLAY_CORRUPT, 0));
    add(list, sealed(&commit, 24u, FLIP), refused(EVHOST_CORRUPT, EVREPLAY_CORRUPT, 0));
}

void exit_cases_resealed_commits(exit_case_list *list) {
    const uint32_t groups[] = {0, picked_group(0), picked_group(1)};
    for (uint32_t index = 0; index < sizeof groups / sizeof groups[0]; index++) {
        exit_record commit = commit_of(groups[index]);
        resealed_commit_counts(list, groups[index]);
        add(list, sealed(&commit, 32u, FLIP), refused(EVHOST_CORRUPT, EVREPLAY_CORRUPT, 0));
    }
    resealed_commit_counts(list, exit_last_group());
}

void exit_cases_last_commit_value(exit_case_list *list) {
    const exit_group *last = &exit_damage_base.groups[exit_last_group()];
    exit_record commit = commit_of(exit_last_group());
    add(list, sealed(&commit, 32u, FLIP), cut(last->commit - last->start + RAWFILE_COMMIT_BYTES));
}

static bool request_seen_before(uint32_t index) {
    uint32_t request = exit_ask_payload(&exit_base_records[index]).request;
    for (uint32_t earlier = 0; earlier < index; earlier++) {
        const exit_record *record = &exit_base_records[earlier];
        bool ask = is_event(record) && record->system == DEMO_KIOSK && record->kind == DESK_ASK;
        if (ask && exit_ask_payload(record).request == request) return true;
    }
    return false;
}

static uint32_t duplicate_ask(void) {
    for (uint32_t index = 0; index < exit_damage_base.record_count; index++) {
        const exit_record *record = &exit_base_records[index];
        bool ask = is_event(record) && record->system == DEMO_KIOSK && record->kind == DESK_ASK;
        if (ask && record->cause == 0 && request_seen_before(index)) return index;
    }
    return EXIT_NOT_FOUND;
}

void exit_case_duplicate_amount(exit_case_list *list) {
    uint32_t index = duplicate_ask();
    const exit_record *record;
    if (index == EXIT_NOT_FOUND) return;
    record = &exit_base_records[index];
    add(list, sealed(record, RAWFILE_EVENT_HEAD_AT + EV_HEAD_BYTES + ASK_AMOUNT_AT, FLIP), opens(EVREPLAY_SAME, 0));
}

void exit_case_reserved_payload(exit_case_list *list) {
    uint32_t index = duplicate_ask();
    const exit_record *record;
    if (index == EXIT_NOT_FOUND) return;
    record = &exit_base_records[index];
    add(list, sealed(record, RAWFILE_EVENT_HEAD_AT + EV_HEAD_BYTES + ASK_RESERVED_AT, FLIP),
        refused(EVHOST_SEQUENCE, EVREPLAY_SEQUENCE, record->offset));
}
