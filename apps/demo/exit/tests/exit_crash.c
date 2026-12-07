#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/demo/exit/tests/exit_crash.h"

enum { KNOWN_OUTLETS = 64 };

typedef struct known_outlet {
    uint16_t system;
    uint64_t seq;
    int64_t time_us;
} known_outlet;

static known_outlet expected[KNOWN_OUTLETS];
static uint32_t expected_count;
static exit_states reopened_states;
static exit_states replay_states;
static exit_states final_states;
static exit_states folded_states;
static exit_outcome model_outcomes[EXIT_ASKS];
static exit_states repush_states;
static counter_totals model_totals;

evhost_rc exit_clean_run(void) {
    evhost_rc result;
    exit_reset();
    result = exit_open_app(&demo_application, NULL);
    if (result != EVHOST_OK) return result;
    if (exit_push_all(exit_scenario, EXIT_ASKS) != EXIT_ASKS) return EVHOST_FULL;
    return exit_run_idle(NULL);
}

void exit_run_to_failure(exit_failed_run *failed) {
    memset(failed, 0, sizeof *failed);
    failed->result = EVHOST_OK;
    for (uint32_t round = 0; failed->result == EVHOST_OK && round < EXIT_RECORDS; round++) {
        failed->synced_before = evhost_synced_end(&exit_host);
        failed->delivered_before = exit_outlet.count;
        failed->steps_before = simfs_steps(&exit_fs);
        failed->result = evhost_run(&exit_host, NULL);
        simclock_advance(&exit_clock, 1);
    }
    failed->steps_after = simfs_steps(&exit_fs);
    failed->file_size = exit_file_size();
}

uint64_t exit_clean_steps(void) {
    (void)exit_clean_run();
    evhost_close(&exit_host);
    return simfs_steps(&exit_fs);
}

void exit_first_process(void) {
    if (exit_open_app(&demo_application, NULL) == EVHOST_OK) {
        (void)exit_push_all(exit_scenario, EXIT_ASKS);
        (void)exit_run_idle(NULL);
    }
    evhost_close(&exit_host);
}

static bool is_repeat(uint32_t position) {
    for (uint32_t index = 0; index < position; index++) {
        if (exit_scenario[index].request == exit_scenario[position].request) return true;
    }
    return false;
}

static bool answer_delivered(uint32_t request, bool repeat) {
    for (uint32_t index = 0; index < exit_outlet.count && index < EXIT_DELIVERIES; index++) {
        const exit_delivery *seen = &exit_outlet.seen[index];
        if (seen->system != DEMO_KIOSK || seen->kind != DESK_ANSWER || seen->request != request) continue;
        if ((seen->outcome == DESK_OUTCOME_DUPLICATE) == repeat) return true;
    }
    return false;
}

static bool request_taken(const desk_book *book, uint32_t request) {
    uint64_t bit = (uint64_t)1 << (request % 64u);
    return request < 256u && ((book->forwarded[request / 64u] | book->answered[request / 64u]) & bit) != 0u;
}

uint32_t exit_repush(void) {
    uint32_t pushed = 0;
    if (!exit_host_states(&exit_host, &repush_states)) return 0;
    for (uint32_t index = 0; index < EXIT_ASKS; index++) {
        const demo_load_ask *ask = &exit_scenario[index];
        if (answer_delivered(ask->request, is_repeat(index)) || request_taken(&repush_states.book, ask->request)) continue;
        if (exit_push(ask) == EVHOST_OK) pushed++;
    }
    return pushed;
}

uint32_t exit_stand_ins_stored(uint32_t count, uint32_t from, uint32_t upto) {
    uint32_t stored = 0;
    for (uint32_t index = 0; index < count; index++) {
        const exit_record *record = &exit_records[index];
        uint32_t request;
        if (record->type != RAWFILE_EVENT || record->system != DEMO_KIOSK || record->kind != DESK_ASK) continue;
        request = exit_ask_payload(record).request;
        if (record->cause == 0 && request >= EXIT_STAND_IN_BASE + from && request < EXIT_STAND_IN_BASE + upto) stored++;
    }
    return stored;
}

static void check_reopen(exit_crash_findings *findings) {
    static evreplay_report report;
    uint32_t count;
    (void)exit_host_states(&exit_host, &reopened_states);
    findings->replayed = exit_replay(&demo_application, false, &report);
    if (findings->replayed == EVREPLAY_SAME) {
        (void)exit_replay_states(exit_replayed(), &replay_states);
        findings->replay_states_differ = exit_states_differ(&reopened_states, &replay_states);
    }
    count = exit_walk();
    exit_fold(count, &folded_states);
    findings->reopen_states_differ = exit_states_differ(&reopened_states, &folded_states);
}

static void check_final(exit_crash_findings *findings) {
    uint32_t count = exit_walk();
    findings->records = count;
    (void)exit_host_states(&exit_host, &final_states);
    exit_fold(count, &folded_states);
    findings->final_states_differ = exit_states_differ(&final_states, &folded_states);
    exit_model_outcomes(exit_scenario, EXIT_ASKS, model_outcomes, &model_totals);
    model_totals.changes += exit_stand_ins_stored(count, 0, EXIT_STAND_IN_SLOTS);
    findings->totals_differ = memcmp(&final_states.totals, &model_totals, sizeof model_totals) != 0 ? 1u : 0u;
    findings->requests_missing = exit_requests_missing(count);
    exit_check_answers(count, &findings->answers);
    exit_check_deliveries(count, &findings->deliveries);
    exit_check_links(count, &demo_application, &findings->links);
}

void exit_second_process(exit_crash_findings *findings) {
    static evhost_report report;
    memset(findings, 0, sizeof *findings);
    findings->reopened = exit_open_app(&demo_application, &report) == EVHOST_OK;
    findings->torn_bytes = report.torn_bytes;
    findings->redelivered = report.redelivered;
    if (!findings->reopened) return;
    check_reopen(findings);
    findings->repushed = exit_repush();
    (void)exit_run_idle(NULL);
    check_final(findings);
    evhost_close(&exit_host);
}

void exit_middle_process(exit_crash_findings *findings) {
    static evhost_report report;
    memset(findings, 0, sizeof *findings);
    findings->reopened = exit_open_app(&demo_application, &report) == EVHOST_OK;
    findings->torn_bytes = report.torn_bytes;
    findings->redelivered = report.redelivered;
    if (findings->reopened) {
        check_reopen(findings);
        findings->repushed = exit_repush();
        (void)exit_run_idle(NULL);
    }
    evhost_close(&exit_host);
}

static bool states_sound(const exit_crash_findings *findings) {
    return findings->replay_states_differ == 0 && findings->reopen_states_differ == 0 &&
           findings->final_states_differ == 0 && findings->totals_differ == 0;
}

static bool answers_sound(const exit_crash_findings *findings) {
    return findings->answers.not_once == 0 && findings->answers.undelivered == 0 && findings->answers.orphans == 0 &&
           findings->requests_missing == 0;
}

static bool links_sound(const exit_crash_findings *findings) {
    return findings->links.mismatched == 0 && findings->links.pending == 0 && findings->links.route_counts_off == 0;
}

bool exit_crash_sound(const exit_crash_findings *findings) {
    bool replayed = findings->reopened && findings->replayed == EVREPLAY_SAME;
    return replayed && states_sound(findings) && answers_sound(findings) && links_sound(findings) &&
           exit_deliveries_sound(&findings->deliveries);
}

static bool group_records(uint32_t count, uint64_t group, exit_group_layout *layout) {
    uint64_t start = 0;
    uint64_t end = 0;
    layout->boundary_count = 0;
    for (uint32_t index = 0; index < count; index++) {
        const exit_record *record = &exit_records[index];
        if (record->group != group) continue;
        if (layout->boundary_count == 0) start = record->offset;
        layout->boundaries[layout->boundary_count++] = (uint32_t)(record->offset - start);
        end = record->offset + record->size;
    }
    layout->records_bytes = (uint32_t)(end - start);
    return layout->boundary_count > 0;
}

bool exit_step_group_layout(uint32_t step_group, exit_group_layout *layout) {
    uint32_t count = exit_walk();
    uint64_t group = 0;
    uint32_t seen = 0;
    memset(layout, 0, sizeof *layout);
    if (count == EXIT_NOT_FOUND) return false;
    for (uint32_t index = 0; index < count && seen <= step_group; index++) {
        if (exit_records[index].group == group) continue;
        group = exit_records[index].group;
        seen++;
    }
    if (seen != step_group + 1u) return false;
    layout->records_append = 2u * step_group + 1u;
    layout->commit_append = 2u * step_group + 2u;
    return group_records(count, group, layout);
}

bool exit_last_step_group_outlets(uint32_t count, uint32_t *first, uint32_t *outlets) {
    uint64_t group = UINT64_MAX;
    *first = EXIT_NOT_FOUND;
    *outlets = 0;
    for (uint32_t index = count; index > 0; index--) {
        const exit_record *record = &exit_records[index - 1u];
        if (record->type == RAWFILE_EVENT || record->type == RAWFILE_RECEIVED) {
            group = record->group;
            break;
        }
    }
    for (uint32_t index = 0; index < count; index++) {
        if (exit_records[index].group != group || !exit_is_outlet(&exit_records[index])) continue;
        if (*first == EXIT_NOT_FOUND) *first = index;
        (*outlets)++;
    }
    return group != UINT64_MAX;
}

uint32_t exit_expect_redelivery(void) {
    uint32_t count = exit_walk();
    uint32_t first = EXIT_NOT_FOUND;
    uint32_t outlets = 0;
    expected_count = 0;
    if (count == EXIT_NOT_FOUND || !exit_last_step_group_outlets(count, &first, &outlets)) return 0;
    for (uint32_t index = first; index < count && expected_count < outlets && expected_count < KNOWN_OUTLETS; index++) {
        const exit_record *record = &exit_records[index];
        if (record->group != exit_records[first].group || !exit_is_outlet(record)) continue;
        expected[expected_count++] = (known_outlet){record->system, record->seq, record->time_us};
    }
    return expected_count;
}

static bool same_outlet(const exit_delivery *seen, const known_outlet *known) {
    return seen->system == known->system && seen->seq == known->seq && seen->time_us == known->time_us;
}

uint32_t exit_redelivery_mismatches(uint32_t process) {
    uint32_t matched = 0;
    uint32_t wrong = 0;
    for (uint32_t index = 0; index < exit_outlet.count && index < EXIT_DELIVERIES; index++) {
        const exit_delivery *seen = &exit_outlet.seen[index];
        if (seen->process != process || !seen->opening) continue;
        if (matched >= expected_count || !seen->again || !same_outlet(seen, &expected[matched])) wrong++;
        matched++;
    }
    return wrong + (matched != expected_count ? 1u : 0u);
}

uint32_t exit_redelivery_prefix_mismatches(uint32_t process, uint32_t delivered) {
    uint32_t matched = 0;
    uint32_t wrong = 0;
    for (uint32_t index = 0; index < exit_outlet.count && index < EXIT_DELIVERIES; index++) {
        const exit_delivery *seen = &exit_outlet.seen[index];
        if (seen->process != process || !seen->opening) continue;
        if (matched >= delivered || matched >= expected_count || !seen->again || !same_outlet(seen, &expected[matched])) wrong++;
        matched++;
    }
    return wrong + (matched != delivered ? 1u : 0u);
}

static bool effect_counted(uint64_t seq) {
    for (uint32_t index = 0; index < exit_outlet.effect_count; index++) {
        if (exit_outlet.effects[index] == seq) return true;
    }
    return false;
}

uint32_t exit_expected_already_delivered(void) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < expected_count; index++) {
        if (expected[index].system == DEMO_KIOSK && effect_counted(expected[index].seq)) found++;
    }
    return found;
}
