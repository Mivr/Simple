#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/venue/staff/labourwatch/tests/labourwatch_fuzz.h"

enum { WINDOW_S = 50 * 86400, EARLY_S = 30 * 86400, SMALL_SEQS = 7, FILL_ONE_IN = 16, MICROSECONDS = 1000000 };

uint8_t labourwatch_fuzz_byte(fuzz_reader *input) {
    if (input->place >= input->size) return 0;
    return input->data[input->place++];
}

uint32_t labourwatch_fuzz_u32(fuzz_reader *input) {
    uint32_t value = 0;
    for (uint32_t index = 0; index < 4u; index++) value |= (uint32_t)labourwatch_fuzz_byte(input) << (8u * index);
    return value;
}

uint64_t labourwatch_fuzz_u64(fuzz_reader *input) {
    uint64_t low = labourwatch_fuzz_u32(input);
    return low | (uint64_t)labourwatch_fuzz_u32(input) << 32;
}

int64_t fuzz_time_us(fuzz_reader *input) {
    static const int64_t extremes[] = {INT64_MIN, 0, 999999, 1000000, (int64_t)UINT32_MAX * MICROSECONDS,
                                       ((int64_t)UINT32_MAX + 1) * MICROSECONDS, INT64_MAX, -1};
    uint8_t choice = labourwatch_fuzz_byte(input);
    if (choice % 8u == 0u) return extremes[choice / 8u % 8u];
    if (choice % 8u == 1u) return labourwatch_bench_us(bench_noon("2000-01-01") + (int64_t)(labourwatch_fuzz_u32(input) % EARLY_S));
    return labourwatch_bench_us(bench_noon("2026-11-14") + (int64_t)(labourwatch_fuzz_u32(input) % WINDOW_S));
}

uint16_t labourwatch_fuzz_kind(fuzz_reader *input) {
    static const uint16_t kinds[] = {NOTIFY_KIND_LABOUR_FINDING, NOTIFY_KIND_SCHEDULE_UNAPPROVED, NOTIFY_KIND_COVERAGE,
                                     NOTIFY_KIND_LABOUR_FINDING, NOTIFY_KIND_COVERAGE, NOTIFY_KIND_PAYMENT_OVERDUE,
                                     0, UINT16_MAX};
    uint8_t choice = labourwatch_fuzz_byte(input);
    if (choice / 8u % 4u == 3u) return (uint16_t)(labourwatch_fuzz_byte(input) | (uint16_t)labourwatch_fuzz_byte(input) << 8);
    return kinds[choice % 8u];
}

void labourwatch_fuzz_subject(fuzz_reader *input, uint16_t *kind, uint8_t subject[NOTIFY_SUBJECT_BYTES]) {
    uint8_t choice = labourwatch_fuzz_byte(input);
    if (choice % 4u == 3u) {
        *kind = labourwatch_fuzz_kind(input);
        for (uint32_t index = 0; index < NOTIFY_SUBJECT_BYTES; index++) subject[index] = labourwatch_fuzz_byte(input);
        return;
    }
    fuzz_world_subject(labourwatch_fuzz_byte(input), kind, subject);
    if (choice % 4u == 2u) subject[labourwatch_fuzz_byte(input) % NOTIFY_SUBJECT_BYTES] ^= (uint8_t)(1u + labourwatch_fuzz_byte(input) % 255u);
}

uint64_t fuzz_seq(fuzz_reader *input) {
    uint8_t choice = labourwatch_fuzz_byte(input);
    if (choice % 4u == 3u) return labourwatch_fuzz_u64(input);
    return choice / 4u % SMALL_SEQS;
}

void fuzz_fold_input(fuzz_reader *input, model_fold_input *fold) {
    memset(fold, 0, sizeof *fold);
    fold->record = (model_record)(labourwatch_fuzz_byte(input) % 4u);
    labourwatch_fuzz_subject(input, &fold->kind, fold->subject);
    fold->seq = fuzz_seq(input);
}

static void fill_raised(uint8_t choice, labourwatch_raises *raises) {
    static const uint32_t counts[] = {LABOURWATCH_RAISED_CAP - 1u, LABOURWATCH_RAISED_CAP, UINT32_MAX, 0};
    for (uint32_t index = 0; index < LABOURWATCH_RAISED_CAP; index++) {
        raises->raised[index].kind = NOTIFY_KIND_COVERAGE;
        labourwatch_day_subject((int32_t)index, raises->raised[index].subject);
    }
    raises->n_raised = counts[choice / FILL_ONE_IN % 4u];
    raises->n_ignored = choice % 2u == 0u ? UINT32_MAX : 0u;
    raises->n_raised_full = choice % 3u == 0u ? UINT32_MAX : 0u;
    raises->n_pending_full = choice % 5u == 0u ? UINT32_MAX : 0u;
}

static void fill_pending(fuzz_reader *input, labourwatch_raises *raises) {
    static const uint32_t marks[] = {1, 2, UINT32_MAX, 0x80000000u};
    for (uint32_t slot = 0; slot < LABOURWATCH_PENDING_CAP; slot++) {
        labourwatch_pending *pending = &raises->pending[slot];
        uint8_t choice = labourwatch_fuzz_byte(input);
        pending->used = marks[choice % 4u];
        pending->seq = slot % SMALL_SEQS;
        fuzz_world_subject((uint8_t)(slot + choice), &pending->pair.kind, pending->pair.subject);
        if (choice / 4u % 4u == 1u) pending->pair.subject[NOTIFY_SUBJECT_BYTES - 1u] = 1;
        if (choice / 4u % 4u == 2u) pending->pair.kind = NOTIFY_KIND_CARD_GAP;
        if (choice / 4u % 4u == 3u && slot % 2u == 0u) pending->used = 0;
    }
}

void fuzz_fill_raised(fuzz_reader *input, labourwatch_raises *raises) {
    uint8_t choice = labourwatch_fuzz_byte(input);
    if (choice % FILL_ONE_IN == 5u) fill_raised(choice, raises);
    if (choice % FILL_ONE_IN == 6u) fill_pending(input, raises);
}
