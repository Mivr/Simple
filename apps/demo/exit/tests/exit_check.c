#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/demo/exit/tests/exit_check.h"

static uint32_t matched_of[EXIT_RECORDS];
static uint32_t delivered_of[EXIT_RECORDS];
static uint32_t answer_index_of[EXIT_RECORDS];

static bool is_ask(const exit_record *record) {
    return record->type == RAWFILE_EVENT && record->system == DEMO_KIOSK && record->kind == DESK_ASK &&
           record->cause == 0;
}

static bool is_answer(const exit_record *record) {
    return record->type == RAWFILE_EVENT && record->system == DEMO_KIOSK && record->kind == DESK_ANSWER;
}

static void match_answers(uint32_t count, exit_answer_check *check) {
    for (uint32_t index = 0; index < count; index++) {
        uint32_t root;
        if (!is_answer(&exit_records[index])) continue;
        check->answers++;
        root = exit_root_ask(count, DEMO_KIOSK, exit_records[index].seq);
        if (root == EXIT_NOT_FOUND) {
            check->orphans++;
            continue;
        }
        matched_of[root]++;
        answer_index_of[root] = index;
    }
}

static void match_deliveries(uint32_t count) {
    for (uint32_t index = 0; index < exit_outlet.count && index < EXIT_DELIVERIES; index++) {
        const exit_delivery *seen = &exit_outlet.seen[index];
        uint32_t root;
        uint32_t record = exit_find(count, seen->system, seen->seq);
        if (seen->system != DEMO_KIOSK || seen->kind != DESK_ANSWER) continue;
        if (record == EXIT_NOT_FOUND || !is_answer(&exit_records[record])) continue;
        root = exit_root_ask(count, seen->system, seen->seq);
        if (root != EXIT_NOT_FOUND) delivered_of[root]++;
    }
}

void exit_check_answers(uint32_t count, exit_answer_check *check) {
    memset(check, 0, sizeof *check);
    memset(matched_of, 0, sizeof matched_of);
    memset(delivered_of, 0, sizeof delivered_of);
    memset(answer_index_of, 0xFF, sizeof answer_index_of);
    match_answers(count, check);
    match_deliveries(count);
    for (uint32_t index = 0; index < count; index++) {
        if (!is_ask(&exit_records[index])) continue;
        check->asks++;
        if (matched_of[index] != 1) check->not_once++;
        if (delivered_of[index] == 0) check->undelivered++;
    }
}

uint32_t exit_answer_of(uint32_t ask_index) {
    return ask_index < EXIT_RECORDS ? answer_index_of[ask_index] : EXIT_NOT_FOUND;
}

static bool outcome_matches(uint32_t ask_index, const exit_outcome *expected) {
    uint32_t answer_index = exit_answer_of(ask_index);
    desk_answer answer;
    if (answer_index == EXIT_NOT_FOUND || answer_index >= EXIT_RECORDS) return false;
    answer = exit_answer_payload(&exit_records[answer_index]);
    if (answer.outcome != expected->outcome) return false;
    return answer.outcome != DESK_OUTCOME_ADDED || answer.total == expected->total;
}

uint32_t exit_check_outcomes(uint32_t count, const exit_outcome *outcomes, uint32_t expected_asks) {
    uint32_t wrong = 0;
    uint32_t asks = 0;
    for (uint32_t index = 0; index < count; index++) {
        if (!is_ask(&exit_records[index]) || exit_ask_payload(&exit_records[index]).request >= EXIT_STAND_IN_BASE) {
            continue;
        }
        if (asks < expected_asks && !outcome_matches(index, &outcomes[asks])) wrong++;
        asks++;
    }
    return wrong + (asks != expected_asks ? 1u : 0u);
}

bool exit_is_outlet(const exit_record *record) {
    if (record->type != RAWFILE_EVENT && record->type != RAWFILE_RECEIVED) return false;
    if (record->kind == EV_KIND_STEP_REFUSED) return true;
    return is_answer(record);
}

static bool delivered_first_before(uint32_t upto, const exit_delivery *seen) {
    for (uint32_t index = 0; index < upto; index++) {
        const exit_delivery *earlier = &exit_outlet.seen[index];
        if (!earlier->again && earlier->system == seen->system && earlier->seq == seen->seq) return true;
    }
    return false;
}

static void check_one_delivery(uint32_t count, uint32_t position, exit_delivery_check *check) {
    const exit_delivery *seen = &exit_outlet.seen[position];
    uint32_t index = exit_find(count, seen->system, seen->seq);
    check->deliveries++;
    if (index == EXIT_NOT_FOUND || exit_records[index].kind != seen->kind) {
        check->missing++;
        return;
    }
    if (exit_records[index].offset + exit_records[index].size > seen->synced_end) check->unsynced++;
    if (exit_records[index].time_us != seen->time_us) check->missing++;
    if (seen->fsync_delta != 2) check->early++;
    if (seen->again != seen->opening) check->again_wrong++;
    if (!seen->again && delivered_first_before(position, seen)) check->doubled++;
}

static void check_effects(exit_delivery_check *check) {
    for (uint32_t index = 0; index < exit_outlet.effect_count; index++) {
        for (uint32_t later = index + 1u; later < exit_outlet.effect_count; later++) {
            if (exit_outlet.effects[later] == exit_outlet.effects[index]) check->effects_twice++;
        }
    }
}

void exit_check_deliveries(uint32_t count, exit_delivery_check *check) {
    memset(check, 0, sizeof *check);
    for (uint32_t position = 0; position < exit_outlet.count && position < EXIT_DELIVERIES; position++) {
        check_one_delivery(count, position, check);
    }
    for (uint32_t index = 0; index < count; index++) {
        const exit_record *record = &exit_records[index];
        if (!exit_is_outlet(record)) continue;
        check->outlets++;
        if (exit_deliveries_of(record->system, record->seq, NULL) == 0) check->undelivered++;
    }
    check_effects(check);
}

bool exit_deliveries_sound(const exit_delivery_check *check) {
    return check->missing == 0 && check->unsynced == 0 && check->early == 0 && check->doubled == 0 &&
           check->again_wrong == 0 && check->undelivered == 0 && check->effects_twice == 0;
}

static bool request_present(uint32_t count, uint32_t request) {
    for (uint32_t index = 0; index < count; index++) {
        if (is_ask(&exit_records[index]) && exit_ask_payload(&exit_records[index]).request == request) return true;
    }
    return false;
}

uint32_t exit_requests_missing(uint32_t count) {
    uint32_t missing = 0;
    for (uint32_t index = 0; index < EXIT_ASKS; index++) {
        if (!request_present(count, exit_scenario[index].request)) missing++;
    }
    return missing;
}
