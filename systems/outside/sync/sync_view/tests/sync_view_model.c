#include <stdlib.h>
#include <string.h>

#include "systems/outside/sync/sync_view/tests/sync_view_model.h"

typedef struct model_counts {
    uint64_t waiting;
    uint64_t failed;
} model_counts;

static const char *const names[SYNC_VIEW_ADAPTERS] = {"pos", "access", "website", "viva"};

static void require(bool holds) {
    if (!holds) abort();
}

void sync_view_model_put(model *out, const char *bytes, size_t length) {
    require(out->used + length < MODEL_CAP);
    if (length > 0) memcpy(out->text + out->used, bytes, length);
    out->used += length;
}

void sync_view_model_put_text(model *out, const char *text) {
    sync_view_model_put(out, text, strlen(text));
}

void sync_view_model_put_number(model *out, uint64_t value) {
    char digits[24];
    size_t length = 0;
    do {
        digits[length++] = (char)('0' + value % 10u);
        value /= 10u;
    } while (value > 0u);
    while (length > 0u) sync_view_model_put(out, &digits[--length], 1);
}

static bool same_id(const outside_venue_entry *left, const outside_venue_entry *right) {
    return memcmp(left->request.resv, right->request.resv, sizeof left->request.resv) == 0;
}

static bool failed_mark(const outside_venue_reservations *book, const outside_venue_entry *entry) {
    uint8_t waiting_fields = 0;
    if (entry->state != OUTSIDE_VENUE_ENTRY_FAILED) return false;
    for (uint32_t index = 0; index < OUTSIDE_VENUE_ENTRIES_CAP; index++) {
        const outside_venue_entry *other = &book->entries[index];
        if (other->state != OUTSIDE_VENUE_ENTRY_FREE && other->request.change > entry->request.change && same_id(other, entry)) {
            return false;
        }
        if (other->state == OUTSIDE_VENUE_ENTRY_WAITING && same_id(other, entry)) waiting_fields |= other->request.fields;
    }
    return waiting_fields == 0u;
}

static model_counts website_counts(const outside_venue_venue *venue) {
    model_counts counts = {0, 0};
    for (uint32_t index = 0; index < OUTSIDE_VENUE_ENTRIES_CAP; index++) {
        const outside_venue_entry *entry = &venue->reservations.entries[index];
        if (entry->state == OUTSIDE_VENUE_ENTRY_WAITING) counts.waiting++;
        if (failed_mark(&venue->reservations, entry)) counts.failed++;
    }
    return counts;
}

static model_counts pos_counts(const outside_money_money *money) {
    model_counts counts = {0, 0};
    for (uint32_t slot = 0; slot < POS_CHANGES_CAP; slot++) {
        if (money->pos.changes[slot].change == 0u) continue;
        counts.waiting += money->pos.changes[slot].state == POS_STATE_WAITING ? 1u : 0u;
        counts.failed += money->pos.changes[slot].state == POS_STATE_FAILED ? 1u : 0u;
    }
    for (uint32_t slot = 0; slot < POS_GROUPS_CAP; slot++) {
        if (money->pos.groups[slot].group == 0u || money->pos.categories[slot].change == 0u) continue;
        counts.waiting += money->pos.categories[slot].state == POS_STATE_WAITING ? 1u : 0u;
        counts.failed += money->pos.categories[slot].state == POS_STATE_FAILED ? 1u : 0u;
    }
    return counts;
}

static void put_outcome(model *out, uint8_t outcome) {
    static const char *const words[] = {NULL, "refused by the outside system", "could not reach the outside system", "timed out",
                                        "the answer could not be read", "the answer was too large",
                                        "the credentials were refused", "the outside system asked to slow down",
                                        "not configured"};
    if (outcome >= 1u && outcome <= 8u) {
        sync_view_model_put_text(out, words[outcome]);
    } else {
        sync_view_model_put_text(out, "unknown outcome ");
        sync_view_model_put_number(out, outcome);
    }
}

static void put_failure(model *out, const outside_status_adapter *adapter) {
    sync_view_model_put_text(out, "; last failure ");
    if (adapter->last_failure_s == 0 && adapter->last_outcome != 8u) {
        sync_view_model_put_text(out, "none");
        return;
    }
    if (adapter->last_failure_s != 0) {
        sync_view_model_put_time(out, adapter->last_failure_s);
        sync_view_model_put_text(out, ": ");
    }
    put_outcome(out, adapter->last_outcome);
}

static void put_line(model *out, const model_case *current, unsigned index) {
    const outside_status_adapter *adapter = &view_bench_status()->adapters[index];
    model_counts counts = {0, 0};
    uint32_t skipped = adapter->skipped < 65535u ? adapter->skipped : 65535u;
    if (index == 0u) counts = pos_counts(view_bench_money());
    if (index == 2u) counts = website_counts(view_bench_venue());
    (void)current;
    sync_view_model_put_text(out, names[index]);
    sync_view_model_put_text(out, ": last successful pull ");
    if (adapter->last_ok_s == 0) sync_view_model_put_text(out, "never");
    else sync_view_model_put_time(out, adapter->last_ok_s);
    put_failure(out, adapter);
    sync_view_model_put_text(out, "; waiting changes ");
    sync_view_model_put_number(out, counts.waiting);
    sync_view_model_put_text(out, "; failed changes ");
    sync_view_model_put_number(out, counts.failed);
    if (skipped != 0u) {
        sync_view_model_put_text(out, "; skipped records ");
        sync_view_model_put_number(out, skipped);
    }
    sync_view_model_put_text(out, adapter->call != 0u ? "; a call is running now.\n" : "; idle.\n");
}

static void put_names(model *out, uint8_t systems) {
    bool first = true;
    for (unsigned index = 0; index < SYNC_VIEW_ADAPTERS; index++) {
        if ((systems & (1u << index)) == 0u) continue;
        if (!first) sync_view_model_put_text(out, ", ");
        sync_view_model_put_text(out, names[index]);
        first = false;
    }
}

static void model_requested(model *out, const model_case *current) {
    sync_view_model_put_text(out, "Requested a sync of ");
    put_names(out, current->answered.systems);
    sync_view_model_put_text(out, "; it runs in the background.\n");
    for (unsigned index = 0; index < SYNC_VIEW_ADAPTERS; index++) {
        if ((current->answered.systems & (1u << index)) != 0u) put_line(out, current, index);
    }
}

static void model_status(model *out, const model_case *current) {
    sync_view_model_put_text(out, "4 outside systems.\n");
    for (unsigned index = 0; index < SYNC_VIEW_ADAPTERS; index++) put_line(out, current, index);
}

void sync_view_model_reply(model *out, const model_case *current) {
    const sync_answered *answered = &current->answered;
    memset(out, 0, sizeof *out);
    if (!current->agree || answered->call.ticket.tool > 1u) {
        out->is_error = true;
        sync_view_model_put_text(out, "Failed: the sync status is not available.");
    } else if (answered->outcome == SYNC_OUTCOME_BAD_ARGUMENTS) {
        out->is_error = true;
        sync_view_model_put(out, (const char *)current->tail, current->tail_bytes);
    } else if (answered->outcome == SYNC_OUTCOME_STATUS && answered->call.ticket.tool == 0u) {
        model_status(out, current);
    } else if (answered->outcome == SYNC_OUTCOME_REQUESTED && answered->call.ticket.tool == 1u &&
               answered->systems >= 1u && answered->systems <= 15u) {
        model_requested(out, current);
    } else {
        out->is_error = true;
        sync_view_model_put_text(out, "Failed: the sync status is not available.");
    }
}
