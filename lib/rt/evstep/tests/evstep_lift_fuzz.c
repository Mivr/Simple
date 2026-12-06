#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evstep/src/evstep_internal.h"
#include "lib/rt/evstep/tests/bulk.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum {
    HEAD_BYTES = 4,
    OP_BYTES = 8,
    MOST_OPS = 24,
    MOST_SCATTER = 64,
    OWNED_MOST = 40,
    TO_THE_END = 250,
    WHEN_NONE = 0,
    WHEN_BETWEEN = 1,
    WHEN_DURING = 2,
    WHEN_UNDONE = 3,
    LAST_BYTE = 0xFFFF,
    ZERO_ROOM = 3 * BULK_PAGE + 8
};

typedef struct {
    uint64_t total;
    uint64_t states;
    const unsigned char *owned;
    uint32_t owned_bytes;
    bool total_known;
} old_guard;

typedef struct {
    const unsigned char *bytes;
    uint32_t count;
    uint32_t owned_at;
    uint32_t owned_bytes;
    bool lifted;
} tally_case;

typedef struct {
    bool fold;
    uint8_t when;
    unsigned char *place;
    unsigned char mask;
    unsigned char *owned;
    uint32_t owned_bytes;
} guard_op;

static lab_kit *fuzz_kit;
static evstep_work work;
static old_guard reference;
static unsigned char *undo_place;
static unsigned char undo_mask;
static const _Alignas(8) unsigned char zeros[ZERO_ROOM];
static evstep_work plan_work;

static void require(bool holds) {
    if (!holds) abort();
}

static void old_before(const unsigned char *owned, uint32_t owned_bytes) {
    evstep_tally tally = {.owned = owned, .owned_bytes = owned_bytes, .whole = !reference.total_known, .kept = 0,
                          .owned_terms = 0, .words = 0, .bytes = 0, .lifted = false};
    uint64_t kept;
    evstep_states_tally(&fuzz_kit->plan, &tally);
    kept = tally.whole ? tally.kept : reference.total - tally.owned_terms;
    reference.owned = owned;
    reference.owned_bytes = owned_bytes;
    reference.states = evstep_word_close(kept, tally.bytes);
}

static bool old_hold(void) {
    evstep_tally tally = {.owned = reference.owned, .owned_bytes = reference.owned_bytes, .whole = true, .kept = 0,
                          .owned_terms = 0, .words = 0, .bytes = 0, .lifted = false};
    evstep_states_tally(&fuzz_kit->plan, &tally);
    reference.total_known = false;
    if (evstep_word_close(tally.kept, tally.bytes) != reference.states) return false;
    reference.total = tally.kept + tally.owned_terms;
    reference.total_known = true;
    return true;
}

static void open_guards(void) {
    evstep_begin(&work, &fuzz_kit->engine, &fuzz_kit->area, 0);
    evstep_guard_open(&work, 0, NULL, 0);
    work.turn.first = 0;
    work.end = 0;
    memset(&reference, 0, sizeof reference);
    undo_place = NULL;
}

static uint32_t pair_of(const uint8_t *bytes) {
    return (uint32_t)bytes[0] | (uint32_t)bytes[1] << 8;
}

static unsigned char *place_of(const uint8_t *bytes) {
    const bulk_state *state = &bulk_small.states[bytes[0] % BULK_STATES];
    uint32_t offset = pair_of(bytes + 1);
    return state->bytes + (offset == LAST_BYTE ? state->count - 1u : offset % state->count);
}

static guard_op op_of(const uint8_t *bytes) {
    guard_op operation = {.fold = (bytes[0] & 1u) != 0, .when = (uint8_t)((bytes[0] >> 1) % 4u),
                          .place = place_of(bytes + 1), .mask = (unsigned char)(bytes[4] | 1u),
                          .owned = place_of(bytes + 5), .owned_bytes = 1u + bytes[4] % OWNED_MOST};
    if (bytes[4] >= TO_THE_END) operation.owned_bytes = UINT32_MAX;
    return operation;
}

static void during(const guard_op *operation) {
    if (undo_place != NULL) *undo_place ^= undo_mask;
    undo_place = NULL;
    if (operation->when == WHEN_DURING || operation->when == WHEN_UNDONE) *operation->place ^= operation->mask;
    if (operation->when != WHEN_UNDONE) return;
    undo_place = operation->place;
    undo_mask = operation->mask;
}

static void guard_step(const guard_op *operation) {
    ev_refusal found;
    bool old_refused;
    if (operation->when == WHEN_BETWEEN) *operation->place ^= operation->mask;
    old_before(operation->fold ? operation->owned : NULL, operation->fold ? operation->owned_bytes : 0);
    if (operation->fold) evstep_guard_fold_before(&work, operation->owned, operation->owned_bytes);
    else evstep_guard_before(&work);
    during(operation);
    old_refused = !old_hold();
    found = operation->fold ? evstep_guard_fold_after(&work) : evstep_guard_after(&work);
    require(found == (old_refused ? EV_REFUSED_STATE_CHANGED : EV_REFUSED_NONE));
    if (!old_refused) return;
    open_guards();
}

static uint64_t reference_table(uint64_t digest, const void *table, uint64_t bytes) {
    if (bytes == 0) return evstep_word_chain(digest, 0);
    return evstep_word_chain(digest, evstep_word_digest(table, (uint32_t)bytes));
}

static uint64_t reference_plan(const evstep_work *chosen) {
    const evplan *plan = chosen->plan;
    const evplan_counts *used = &chosen->guard.used;
    uint64_t digest = reference_table(0, plan, sizeof *plan);
    digest = reference_table(digest, plan->tables.kinds, (uint64_t)used->kinds * sizeof(evplan_kind));
    digest = reference_table(digest, plan->tables.refs, (uint64_t)used->refs * sizeof(evplan_ref));
    return reference_table(digest, plan->tables.instances, (uint64_t)used->instances * sizeof(evplan_instance));
}

static void check_plan(void) {
    memcpy(&plan_work, &work, sizeof plan_work);
    require(evstep_plan_digest(&plan_work) == reference_plan(&plan_work));
    require(evstep_plan_now(&plan_work) == reference_plan(&plan_work));
    plan_work.guard.used.instances = 0;
    require(evstep_plan_digest(&plan_work) == reference_plan(&plan_work));
    require(evstep_plan_now(&plan_work) == reference_plan(&plan_work));
}

static void check_sums(void) {
    for (uint32_t index = 0; index < BULK_STATES; index++) {
        const bulk_state *state = &bulk_small.states[index];
        uint64_t first = (uint64_t)index * 4099u;
        uint64_t expected = evstep_word_sum(state->bytes, state->count, first) - evstep_word_sum(zeros, state->count, first);
        require(state->count <= sizeof zeros);
        require(evstep_lifted_sum(state->bytes, state->count, first) == expected);
    }
}

static evstep_tally tally_of(const tally_case *chosen) {
    evstep_tally tally = {.owned = chosen->owned_bytes == 0 ? NULL : chosen->bytes + chosen->owned_at,
                          .owned_bytes = chosen->owned_bytes, .whole = true, .kept = 0, .owned_terms = 0, .words = 5,
                          .bytes = 0, .lifted = chosen->lifted};
    evstep_state_tally(&tally, chosen->bytes, chosen->count);
    return tally;
}

static void check_tallies(const guard_op *operation) {
    for (uint32_t index = 0; index < BULK_STATES; index++) {
        const bulk_state *state = &bulk_small.states[index];
        bool inside = operation->owned >= state->bytes && operation->owned < state->bytes + state->count;
        tally_case chosen = {.bytes = state->bytes, .count = state->count, .owned_at = 0, .owned_bytes = 0, .lifted = true};
        evstep_tally lifted;
        evstep_tally old_tally;
        evstep_tally zero_tally;
        if (inside) chosen.owned_at = (uint32_t)(operation->owned - state->bytes);
        if (inside) chosen.owned_bytes = operation->owned_bytes;
        lifted = tally_of(&chosen);
        chosen.lifted = false;
        old_tally = tally_of(&chosen);
        chosen.bytes = zeros;
        zero_tally = tally_of(&chosen);
        require(lifted.kept == old_tally.kept - zero_tally.kept);
        require(lifted.owned_terms == old_tally.owned_terms - zero_tally.owned_terms);
    }
}

static void scatter(const uint8_t *head) {
    uint64_t stream = (uint64_t)head[1] << 8 | head[2];
    uint32_t count = head[0] % MOST_SCATTER;
    for (uint32_t index = 0; index < count; index++) {
        const bulk_state *state = &bulk_small.states[index % BULK_STATES];
        stream = stream * 6364136223846793005u + 1442695040888963407u;
        state->bytes[(stream >> 24) % state->count] = (unsigned char)(stream >> 56 | head[3]);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t operations;
    if (size < HEAD_BYTES) return 0;
    if (fuzz_kit == NULL) fuzz_kit = bulk_open(&bulk_small);
    require(fuzz_kit->built == EVPLAN_OK);
    bulk_prepare(fuzz_kit, 41);
    scatter(data);
    open_guards();
    check_plan();
    operations = (size - HEAD_BYTES) / OP_BYTES;
    for (size_t index = 0; index < operations && index < MOST_OPS; index++) {
        guard_op operation = op_of(data + HEAD_BYTES + index * OP_BYTES);
        guard_step(&operation);
        check_sums();
        check_tallies(&operation);
    }
    return 0;
}
