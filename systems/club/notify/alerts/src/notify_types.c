#include "systems/club/notify/alerts/alerts.h"

const ev_type_t notify_types[] = {
    {NOTIFY_MARK_DONE, NOTIFY_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(notify_done_t), "notify.mark_done"},
    {NOTIFY_PUT_NOTE, NOTIFY_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(textparts_part_t), "notify.put_note"},
    {NOTIFY_OPENED, NOTIFY_TYPE_VERSION, EV_DURABLE, 0, sizeof(notify_opened_t), "notify.opened"},
    {NOTIFY_DONE, NOTIFY_TYPE_VERSION, EV_DURABLE, 0, sizeof(notify_done_t), "notify.done"},
    {NOTIFY_NOTE_SET, NOTIFY_TYPE_VERSION, EV_DURABLE, 0, sizeof(textparts_part_t), "notify.note_set"},
    {NOTIFY_REJECTED, NOTIFY_TYPE_VERSION, EV_DURABLE, 0, sizeof(notify_rejected_t), "notify.rejected"},
    {NOTIFY_RAISE, NOTIFY_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(notify_raise_t), "notify.raise"},
};

const size_t notify_n_types = sizeof(notify_types) / sizeof(notify_types[0]);

_Static_assert(sizeof(notify_types) / sizeof(notify_types[0]) == 7, "two commands, four facts and one signal");
_Static_assert(sizeof(notify_types) / sizeof(notify_types[0]) <= 10, "notify stays within its budget of 10 types");

static const uint16_t notify_inputs[] = {NOTIFY_MARK_DONE, NOTIFY_PUT_NOTE, NOTIFY_RAISE};

static const uint16_t notify_facts[] = {NOTIFY_OPENED, NOTIFY_DONE, NOTIFY_NOTE_SET, NOTIFY_REJECTED};

static const uint16_t notify_records_in[] = {NOTIFY_OPENED, NOTIFY_DONE, NOTIFY_REJECTED};

static const uint16_t notify_notes_in[] = {NOTIFY_DONE, NOTIFY_NOTE_SET};

static const uint16_t notify_clock_in[] = {CLUB_TICK};

static const uint8_t notify_reads[] = {NOTIFY_SLICE, NOTIFY_NOTES_SLICE, NOTIFY_CLOCK_SLICE};

static const club_fold_t notify_folds[] = {
    {
        .slice = NOTIFY_SLICE,
        .bytes = sizeof(notify_slice_t),
        .fn = notify_fold,
        .in = notify_records_in,
        .n_in = sizeof notify_records_in / sizeof notify_records_in[0],
        .name = "notify.records",
    },
    {
        .slice = NOTIFY_NOTES_SLICE,
        .bytes = sizeof(notify_notes_t),
        .fn = notify_notes_fold,
        .in = notify_notes_in,
        .n_in = sizeof notify_notes_in / sizeof notify_notes_in[0],
        .name = "notify.notes",
    },
    {
        .slice = NOTIFY_CLOCK_SLICE,
        .bytes = sizeof(notify_clock_t),
        .fn = notify_clock_fold,
        .in = notify_clock_in,
        .n_in = sizeof notify_clock_in / sizeof notify_clock_in[0],
        .name = "notify.clock",
    },
};

static const club_reactor_t notify_reactors[] = {
    {
        .fn = notify_react,
        .in = notify_inputs,
        .n_in = sizeof notify_inputs / sizeof notify_inputs[0],
        .reads = notify_reads,
        .n_reads = sizeof notify_reads / sizeof notify_reads[0],
        .emits = notify_facts,
        .n_emits = sizeof notify_facts / sizeof notify_facts[0],
        .max_emit = NOTIFY_MAX_EMIT,
        .rank = NOTIFY_RANK,
        .name = "notify",
    },
};

const club_module_t alerts_module = {
    .name = "notify",
    .types = notify_types,
    .n_types = sizeof(notify_types) / sizeof(notify_types[0]),
    .folds = notify_folds,
    .n_folds = sizeof notify_folds / sizeof notify_folds[0],
    .reactors = notify_reactors,
    .n_reactors = sizeof notify_reactors / sizeof notify_reactors[0],
};
