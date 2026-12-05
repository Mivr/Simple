#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/labourwatch/src/labourwatch_inner.h"

enum { LABOURWATCH_BYTE_BITS = 8 };

static void put_word(uint8_t subject[NOTIFY_SUBJECT_BYTES], uint32_t offset, uint32_t value) {
    for (uint32_t index = 0; index < LABOURWATCH_DAY_BYTES; index++) {
        subject[offset + index] = (uint8_t)(value >> (LABOURWATCH_BYTE_BITS * index));
    }
}

static bool zero_from(const uint8_t subject[NOTIFY_SUBJECT_BYTES], uint32_t from) {
    for (uint32_t index = from; index < NOTIFY_SUBJECT_BYTES; index++) {
        if (subject[index] != 0) return false;
    }
    return true;
}

bool labourwatch_labour_kind(uint16_t kind) {
    return kind == NOTIFY_KIND_LABOUR_FINDING || kind == NOTIFY_KIND_SCHEDULE_UNAPPROVED ||
           kind == NOTIFY_KIND_COVERAGE;
}

bool labourwatch_subject_fits(uint16_t kind, const uint8_t subject[NOTIFY_SUBJECT_BYTES]) {
    if (!labourwatch_labour_kind(kind)) return false;
    return zero_from(subject, kind == NOTIFY_KIND_LABOUR_FINDING ? LABOURWATCH_FINDING_BYTES : LABOURWATCH_DAY_BYTES);
}

void labourwatch_finding_subject(const contracts_finding *finding, uint8_t subject[NOTIFY_SUBJECT_BYTES]) {
    memset(subject, 0, NOTIFY_SUBJECT_BYTES);
    put_word(subject, 0, finding->person);
    put_word(subject, LABOURWATCH_WEEK_AT, (uint32_t)eutime_week_monday(finding->night));
    subject[LABOURWATCH_RULE_AT] = finding->rule;
}

void labourwatch_day_subject(int32_t day, uint8_t subject[NOTIFY_SUBJECT_BYTES]) {
    memset(subject, 0, NOTIFY_SUBJECT_BYTES);
    put_word(subject, 0, (uint32_t)day);
}

bool labourwatch_pair_of(uint16_t kind, const uint8_t subject[NOTIFY_SUBJECT_BYTES], labourwatch_pair *pair) {
    memset(pair, 0, sizeof *pair);
    if (!labourwatch_subject_fits(kind, subject)) return false;
    pair->kind = kind;
    memcpy(pair->subject, subject, NOTIFY_SUBJECT_BYTES);
    return true;
}

static bool same_pair(const labourwatch_pair *left, const labourwatch_pair *right) {
    return left->kind == right->kind && memcmp(left->subject, right->subject, NOTIFY_SUBJECT_BYTES) == 0;
}

uint32_t labourwatch_raised_count(const labourwatch_raises *raises) {
    if (raises == NULL) return 0;
    return raises->n_raised < LABOURWATCH_RAISED_CAP ? raises->n_raised : LABOURWATCH_RAISED_CAP;
}

static bool pair_raised(const labourwatch_raises *raises, const labourwatch_pair *pair) {
    uint32_t count = labourwatch_raised_count(raises);
    for (uint32_t index = 0; index < count; index++) {
        if (same_pair(&raises->raised[index], pair)) return true;
    }
    return false;
}

static bool pair_waiting(const labourwatch_raises *raises, const labourwatch_pair *pair) {
    for (uint32_t slot = 0; slot < LABOURWATCH_PENDING_CAP; slot++) {
        if (raises->pending[slot].used != 0 && same_pair(&raises->pending[slot].pair, pair)) return true;
    }
    return false;
}

bool labourwatch_raised(const labourwatch_raises *raises, uint16_t kind, const uint8_t subject[NOTIFY_SUBJECT_BYTES]) {
    labourwatch_pair pair;
    if (raises == NULL || subject == NULL || !labourwatch_pair_of(kind, subject, &pair)) return false;
    return pair_raised(raises, &pair);
}

bool labourwatch_waiting(const labourwatch_raises *raises, uint16_t kind, const uint8_t subject[NOTIFY_SUBJECT_BYTES]) {
    labourwatch_pair pair;
    if (raises == NULL || subject == NULL || !labourwatch_pair_of(kind, subject, &pair)) return false;
    return pair_waiting(raises, &pair);
}

bool labourwatch_pair_free(const labourwatch_raises *raises, const labourwatch_pair *pair) {
    return !pair_raised(raises, pair) && !pair_waiting(raises, pair);
}

bool labourwatch_pending_room(const labourwatch_raises *raises) {
    for (uint32_t slot = 0; slot < LABOURWATCH_PENDING_CAP; slot++) {
        if (raises->pending[slot].used == 0) return true;
    }
    return false;
}

const labourwatch_pending *labourwatch_pending_by_seq(const labourwatch_raises *raises, uint64_t seq) {
    for (uint32_t slot = 0; slot < LABOURWATCH_PENDING_CAP; slot++) {
        const labourwatch_pending *pending = &raises->pending[slot];
        if (pending->used == 0 || pending->seq != seq) continue;
        if (labourwatch_subject_fits(pending->pair.kind, pending->pair.subject)) return pending;
    }
    return NULL;
}
