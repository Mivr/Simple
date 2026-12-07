#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/demo/exit/tests/exit.h"
#include "lib/mod/roll/catalog/roll_catalog.h"
#include "systems/demo_kiosk/foreign/kiosk_foreign.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"

enum { MODEL_REQUESTS = 256, MODEL_SYSTEMS = 2, MODEL_ROSTER = 16 };

typedef struct desk_model {
    bool seen[MODEL_REQUESTS];
    int64_t totals[COUNTS_COUNTERS];
    uint64_t changes;
} desk_model;

static bool model_fits(int64_t total) {
    return total >= -COUNTS_TOTAL_LIMIT && total <= COUNTS_TOTAL_LIMIT;
}

static exit_outcome model_counter(desk_model *model, const demo_load_ask *ask) {
    exit_outcome outcome = {.outcome = DESK_OUTCOME_UNKNOWN, .total = 0};
    int64_t held;
    if (ask->counter == 0 || ask->counter > COUNTS_COUNTERS) return outcome;
    held = model->totals[ask->counter - 1u];
    outcome.outcome = DESK_OUTCOME_FULL;
    if (!model_fits(held) || !model_fits(held + ask->amount)) return outcome;
    model->totals[ask->counter - 1u] = held + ask->amount;
    model->changes++;
    outcome.outcome = DESK_OUTCOME_ADDED;
    outcome.total = held + ask->amount;
    return outcome;
}

static exit_outcome model_ask(desk_model *model, const demo_load_ask *ask) {
    exit_outcome outcome = {.outcome = DESK_OUTCOME_DUPLICATE, .total = 0};
    bool valid = ask->counter >= 1u && ask->counter <= DESK_COUNTER_MAX && ask->amount >= -DESK_AMOUNT_LIMIT &&
                 ask->amount <= DESK_AMOUNT_LIMIT;
    if (ask->request >= MODEL_REQUESTS) return (exit_outcome){.outcome = 0, .total = 0};
    if (model->seen[ask->request]) return outcome;
    model->seen[ask->request] = true;
    if (!valid) return (exit_outcome){.outcome = DESK_OUTCOME_REJECTED, .total = 0};
    return model_counter(model, ask);
}

void exit_model_outcomes(const demo_load_ask *asks, uint32_t count, exit_outcome *outcomes, counter_totals *totals) {
    static desk_model model;
    memset(&model, 0, sizeof model);
    for (uint32_t index = 0; index < count; index++) outcomes[index] = model_ask(&model, &asks[index]);
    memset(totals, 0, sizeof *totals);
    memcpy(totals->total, model.totals, sizeof model.totals);
    totals->changes = model.changes;
}

static void mark(uint64_t *bitmap, uint32_t request) {
    bitmap[request / 64u] |= (uint64_t)1 << (request % 64u);
}

static void fold_answer(desk_book *book, const exit_record *record) {
    desk_answer answer = exit_answer_payload(record);
    bool lowers = answer.outcome == DESK_OUTCOME_ADDED || answer.outcome == DESK_OUTCOME_FULL ||
                  answer.outcome == DESK_OUTCOME_UNKNOWN || answer.outcome == DESK_OUTCOME_OTHER;
    if (answer.request >= MODEL_REQUESTS || answer.outcome == DESK_OUTCOME_DUPLICATE) return;
    mark(book->answered, answer.request);
    if (lowers && book->waiting > 0u) book->waiting--;
}

static void fold_waiting(desk_book *book, const exit_record *record) {
    desk_waiting waiting;
    memcpy(&waiting, record->payload, sizeof waiting);
    if (waiting.request >= MODEL_REQUESTS) return;
    mark(book->forwarded, waiting.request);
    if (book->waiting < UINT32_MAX) book->waiting++;
}

static void fold_counts_add(desk_book *book, const exit_record *record) {
    counts_add add;
    memcpy(&add, record->payload, sizeof add);
    if (add.ticket >= MODEL_REQUESTS) return;
    book->sent[add.ticket] = record->seq;
}

static void fold_kiosk(exit_states *states, const exit_record *record) {
    roll_present present;
    if (record->kind == DESK_WAITING) fold_waiting(&states->book, record);
    if (record->kind == KIOSK_FOREIGN_COUNTS_ADD) fold_counts_add(&states->book, record);
    if (record->kind == DESK_ANSWER) fold_answer(&states->book, record);
    memcpy(&present, record->payload, sizeof present);
    if (record->kind == DESK_ROLL_PRESENT && present.system >= 1u && present.system <= MODEL_ROSTER) {
        states->roster.presents[present.system - 1u]++;
    }
}

static void fold_tally(exit_states *states, const exit_record *record) {
    counts_added added;
    if (record->type != RAWFILE_EVENT || record->kind != COUNTS_ADDED) return;
    memcpy(&added, record->payload, sizeof added);
    if (added.counter == 0u || added.counter > COUNTS_COUNTERS) return;
    states->totals.total[added.counter - 1u] = added.total;
    states->totals.changes++;
}

static void fold_labels(exit_states *states) {
    static const char kiosk[] = "kiosk desk";
    static const char tally[] = "tally";
    states->kiosk_label.len = sizeof kiosk - 1u;
    memcpy(states->kiosk_label.text, kiosk, sizeof kiosk - 1u);
    states->tally_label.len = sizeof tally - 1u;
    memcpy(states->tally_label.text, tally, sizeof tally - 1u);
}

void exit_fold(uint32_t count, exit_states *states) {
    memset(states, 0, sizeof *states);
    fold_labels(states);
    states->next_seq[0] = 1;
    states->next_seq[1] = 1;
    for (uint32_t index = 0; index < count && index < EXIT_RECORDS; index++) {
        const exit_record *record = &exit_records[index];
        if (record->type != RAWFILE_EVENT && record->type != RAWFILE_RECEIVED) continue;
        if (record->system >= MODEL_SYSTEMS) continue;
        states->next_seq[record->system] = record->seq + 1u;
        if (record->system == DEMO_KIOSK) fold_kiosk(states, record);
        if (record->system == DEMO_TALLY) fold_tally(states, record);
    }
}

typedef struct state_part {
    uint16_t system;
    const char *name;
    void *into;
    uint32_t bytes;
} state_part;

enum { STATE_PARTS = 5 };

static void parts_of(exit_states *states, state_part *parts) {
    parts[0] = (state_part){DEMO_KIOSK, "desk.book", &states->book, sizeof states->book};
    parts[1] = (state_part){DEMO_KIOSK, "desk.roster", &states->roster, sizeof states->roster};
    parts[2] = (state_part){DEMO_KIOSK, "roll.label", &states->kiosk_label, sizeof states->kiosk_label};
    parts[3] = (state_part){DEMO_TALLY, "counts.totals", &states->totals, sizeof states->totals};
    parts[4] = (state_part){DEMO_TALLY, "roll.label", &states->tally_label, sizeof states->tally_label};
}

static bool copy_part(const state_part *part, const void *state, uint32_t size) {
    if (state == NULL || size != part->bytes) return false;
    memcpy(part->into, state, part->bytes);
    return true;
}

bool exit_host_states(const evhost *host, exit_states *states) {
    state_part parts[STATE_PARTS];
    bool copied = true;
    memset(states, 0, sizeof *states);
    parts_of(states, parts);
    for (uint32_t index = 0; index < STATE_PARTS; index++) {
        uint32_t size = 0;
        uint16_t selector = evhost_selector(host, parts[index].system, parts[index].name);
        const void *state = evhost_state(host, parts[index].system, selector, &size);
        copied = copy_part(&parts[index], state, size) && copied;
    }
    states->next_seq[0] = evhost_next_seq(host, DEMO_KIOSK);
    states->next_seq[1] = evhost_next_seq(host, DEMO_TALLY);
    return copied;
}

bool exit_replay_states(const evreplay *replay, exit_states *states) {
    state_part parts[STATE_PARTS];
    bool copied = true;
    memset(states, 0, sizeof *states);
    parts_of(states, parts);
    for (uint32_t index = 0; index < STATE_PARTS; index++) {
        uint32_t size = 0;
        uint16_t selector = evreplay_selector(replay, parts[index].system, parts[index].name);
        const void *state = evreplay_state(replay, parts[index].system, selector, &size);
        copied = copy_part(&parts[index], state, size) && copied;
    }
    states->next_seq[0] = evreplay_next_seq(replay, DEMO_KIOSK);
    states->next_seq[1] = evreplay_next_seq(replay, DEMO_TALLY);
    return copied;
}

uint32_t exit_states_differ(const exit_states *left, const exit_states *right) {
    uint32_t parts = 0;
    parts |= memcmp(&left->book, &right->book, sizeof left->book) != 0 ? 1u : 0u;
    parts |= memcmp(&left->roster, &right->roster, sizeof left->roster) != 0 ? 2u : 0u;
    parts |= memcmp(&left->kiosk_label, &right->kiosk_label, sizeof left->kiosk_label) != 0 ? 4u : 0u;
    parts |= memcmp(&left->totals, &right->totals, sizeof left->totals) != 0 ? 8u : 0u;
    parts |= memcmp(&left->tally_label, &right->tally_label, sizeof left->tally_label) != 0 ? 16u : 0u;
    parts |= memcmp(left->next_seq, right->next_seq, sizeof left->next_seq) != 0 ? 32u : 0u;
    return parts;
}
