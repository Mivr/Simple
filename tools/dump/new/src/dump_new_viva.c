#include <stddef.h>

#include "systems/outside/viva/viva_sync/viva_sync.h"
#include "tools/dump/new/dump_new.h"

static uint32_t raised_count(const viva_sync_sync *sync) {
    return sync->n_raised < VIVA_SYNC_RAISED_CAP ? sync->n_raised : VIVA_SYNC_RAISED_CAP;
}

static const int32_t *next_night(const viva_sync_sync *sync, const int32_t *previous) {
    const int32_t *best = NULL;
    for (uint32_t index = 0; index < raised_count(sync); index++) {
        const int32_t *night = &sync->raised[index];
        if (previous != NULL && *night <= *previous) continue;
        if (best == NULL || *night < *best) best = night;
    }
    return best;
}

static uint32_t pending_count(const viva_sync_sync *sync) {
    uint32_t pending = 0;
    for (size_t index = 0; index < VIVA_SYNC_PENDING_CAP; index++) {
        if (sync->pending[index].used != 0) pending++;
    }
    return pending;
}

static bool zero_between(const viva_sync_sync *sync, size_t from, size_t until) {
    const void *raw = sync;
    const unsigned char *bytes = raw;
    for (size_t index = from; index < until; index++) {
        if (bytes[index] != 0) return false;
    }
    return true;
}

static bool rest_initial(const viva_sync_sync *sync) {
    return zero_between(sync, 0, offsetof(viva_sync_sync, n_raised)) &&
           zero_between(sync, offsetof(viva_sync_sync, failing_night), offsetof(viva_sync_sync, pending));
}

static void print_raised(dump_new_writer *writer, int32_t night) {
    uint8_t subject[NOTIFY_SUBJECT_BYTES];
    viva_sync_failing_subject(night, subject);
    dump_new_begin(writer, "viva_sync.raised");
    dump_new_unsigned(writer, "kind", VIVA_NOTIFY_ADAPTER_FAILING);
    dump_new_hex(writer, "subject", subject, NOTIFY_SUBJECT_BYTES);
    dump_new_end(writer);
}

void dump_new_viva(dump_new_writer *writer) {
    const viva_sync_sync *sync = dump_new_state_of(writer, "viva.sync", sizeof(viva_sync_sync));
    const int32_t *night;
    if (sync == NULL) return;
    for (night = next_night(sync, NULL); night != NULL && dump_new_status(writer) == DUMP_NEW_OK; night = next_night(sync, night)) {
        print_raised(writer, *night);
    }
    dump_new_begin(writer, "viva_sync.counts");
    dump_new_unsigned(writer, "raised", raised_count(sync));
    dump_new_unsigned(writer, "pending", pending_count(sync));
    dump_new_unsigned(writer, "ignored", sync->n_ignored);
    dump_new_unsigned(writer, "rest_initial", rest_initial(sync) ? 1u : 0u);
    dump_new_end(writer);
}
