#include <string.h>

#include "systems/outside/viva/viva_sync/src/viva_sync_part.h"

enum { BYTE_BITS = 8, WORD_BYTES = 4 };

static const char failing_title[] = "Viva sync failing";

static void put_word(uint8_t *place, uint32_t value) {
    for (uint32_t index = 0; index < WORD_BYTES; index++) place[index] = (uint8_t)(value >> (BYTE_BITS * index));
}

static uint32_t get_word(const uint8_t *place) {
    uint32_t value = 0;
    for (uint32_t index = 0; index < WORD_BYTES; index++) value |= (uint32_t)place[index] << (BYTE_BITS * index);
    return value;
}

void viva_sync_failing_subject(int32_t night, uint8_t subject[NOTIFY_SUBJECT_BYTES]) {
    if (subject == NULL) return;
    memset(subject, 0, NOTIFY_SUBJECT_BYTES);
    put_word(subject, VIVA_SYNC_ADAPTER);
    put_word(subject + VIVA_SYNC_SUBJECT_NIGHT_AT, (uint32_t)night);
}

bool viva_sync_pair_ours(uint16_t kind, const uint8_t subject[NOTIFY_SUBJECT_BYTES], int32_t *night) {
    if (kind != VIVA_NOTIFY_ADAPTER_FAILING || get_word(subject) != VIVA_SYNC_ADAPTER) return false;
    for (uint32_t index = VIVA_SYNC_SUBJECT_USED_BYTES; index < NOTIFY_SUBJECT_BYTES; index++) {
        if (subject[index] != 0) return false;
    }
    *night = (int32_t)get_word(subject + VIVA_SYNC_SUBJECT_NIGHT_AT);
    return true;
}

bool viva_sync_raised(const viva_sync_sync *sync, int32_t night) {
    uint32_t count;
    if (sync == NULL) return false;
    count = sync->n_raised < VIVA_SYNC_RAISED_CAP ? sync->n_raised : VIVA_SYNC_RAISED_CAP;
    for (uint32_t index = 0; index < count; index++) {
        if (sync->raised[index] == night) return true;
    }
    return false;
}

static bool pending_or_full(const viva_sync_sync *sync, int32_t night) {
    bool room = false;
    for (uint32_t slot = 0; slot < VIVA_SYNC_PENDING_CAP; slot++) {
        if (sync->pending[slot].used == 0) room = true;
        else if (sync->pending[slot].night == night) return true;
    }
    return !room;
}

bool viva_sync_failing_due(const viva_sync_sync *sync) {
    if (sync == NULL || sync->failing == 0 || sync->night_known == 0) return false;
    return sync->failing_age_s >= VIVA_SYNC_FAILING_S;
}

void viva_sync_raise_if_due(const viva_sync_sync *sync, uint8_t note, const outcall_done *done, ev_out *out) {
    notify_raise raise = {.kind = VIVA_NOTIFY_ADAPTER_FAILING, .title_bytes = sizeof failing_title - 1u};
    unsigned char *tail;
    if (done->outcome == OUTCALL_OUTCOME_OK || note != VIVA_NOTE_NONE || !viva_sync_failing_due(sync)) return;
    if (viva_sync_raised(sync, sync->failing_night) || pending_or_full(sync, sync->failing_night)) return;
    viva_sync_failing_subject(sync->failing_night, raise.subject);
    tail = viva_sync_emit_raise(out, &raise, raise.title_bytes);
    if (tail == NULL) return;
    memcpy(tail, failing_title, raise.title_bytes);
    ev_commit(out);
    viva_sync_after_raise(out, &raise, (ev_bytes){.bytes = tail, .len = raise.title_bytes});
}

void viva_sync_refused_decide(const ev_view *view, const ev_head *head, const ev_step_refused *event, ev_out *out) {
    const viva_sync_sync *sync = viva_sync_read_sync(view);
    viva_raise_refused refused;
    (void)head;
    if (sync == NULL || event->origin_seq == 0u || event->origin_system != ev_view_system(view)) return;
    for (uint32_t slot = 0; slot < VIVA_SYNC_PENDING_CAP; slot++) {
        const viva_sync_pending *pending = &sync->pending[slot];
        if (pending->used == 0 || pending->seq != event->origin_seq) continue;
        memset(&refused, 0, sizeof refused);
        refused.kind = VIVA_NOTIFY_ADAPTER_FAILING;
        viva_sync_failing_subject(pending->night, refused.subject);
        if (viva_sync_emit_raise_refused(out, &refused)) viva_sync_after_refused(out, &refused);
        return;
    }
}
