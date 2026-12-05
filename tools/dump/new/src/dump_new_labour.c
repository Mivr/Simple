#include <string.h>

#include "systems/venue/staff/labourwatch/labourwatch.h"
#include "tools/dump/new/dump_new.h"

static bool pair_before(const labourwatch_pair *left, const labourwatch_pair *right) {
    if (left->kind != right->kind) return left->kind < right->kind;
    return memcmp(left->subject, right->subject, NOTIFY_SUBJECT_BYTES) < 0;
}

static bool pair_after(const labourwatch_pair *candidate, const labourwatch_pair *previous) {
    return previous == NULL || pair_before(previous, candidate);
}

static const labourwatch_pair *next_pair(const labourwatch_raises *raises, const labourwatch_pair *previous) {
    const labourwatch_pair *best = NULL;
    uint32_t count = labourwatch_raised_count(raises);
    for (uint32_t index = 0; index < count; index++) {
        const labourwatch_pair *pair = &raises->raised[index];
        if (pair_after(pair, previous) && (best == NULL || pair_before(pair, best))) best = pair;
    }
    return best;
}

static uint32_t pending_count(const labourwatch_raises *raises) {
    uint32_t pending = 0;
    for (size_t index = 0; index < LABOURWATCH_PENDING_CAP; index++) {
        if (raises->pending[index].used != 0) pending++;
    }
    return pending;
}

void dump_new_labour(dump_new_writer *writer) {
    const labourwatch_raises *raises = dump_new_state_of(writer, "staff.labourwatch_raises", sizeof(labourwatch_raises));
    const labourwatch_pair *pair;
    if (raises == NULL) return;
    pair = next_pair(raises, NULL);
    while (pair != NULL && dump_new_status(writer) == DUMP_NEW_OK) {
        dump_new_begin(writer, "labour.raised");
        dump_new_unsigned(writer, "kind", pair->kind);
        dump_new_hex(writer, "subject", pair->subject, NOTIFY_SUBJECT_BYTES);
        dump_new_end(writer);
        pair = next_pair(raises, pair);
    }
    dump_new_begin(writer, "labour.counts");
    dump_new_unsigned(writer, "raised", labourwatch_raised_count(raises));
    dump_new_unsigned(writer, "pending", pending_count(raises));
    dump_new_unsigned(writer, "raised_full", raises->n_raised_full);
    dump_new_unsigned(writer, "pending_full", raises->n_pending_full);
    dump_new_unsigned(writer, "ignored", raises->n_ignored);
    dump_new_end(writer);
}
