#include "systems/club/staff/shifts/src/shifts_internal.h"

enum { SHIFTS_TYPE_VERSION = 1 };

const ev_type_t shifts_types[] = {
    {SHIFTS_PUT_POSITION, SHIFTS_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(shifts_position_t), "shifts.put_position"},
    {SHIFTS_STAGE_DEFAULTS, SHIFTS_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(shifts_stage_t), "shifts.stage_defaults"},
    {SHIFTS_COMMIT_DEFAULTS, SHIFTS_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(shifts_commit_t), "shifts.commit_defaults"},
    {SHIFTS_ASSIGN, SHIFTS_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(shifts_put_t), "shifts.assign"},
    {SHIFTS_UNASSIGN, SHIFTS_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(shifts_key_t), "shifts.unassign"},
    {SHIFTS_ADD, SHIFTS_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(shifts_put_t), "shifts.add"},
    {SHIFTS_REMOVE, SHIFTS_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(shifts_key_t), "shifts.remove"},
    {SHIFTS_PUT_NOTE, SHIFTS_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(shifts_note_t), "shifts.put_note"},
    {SHIFTS_POSITION_SET, SHIFTS_TYPE_VERSION, EV_DURABLE, 0, sizeof(shifts_position_t), "shifts.position_set"},
    {SHIFTS_DEFAULTS_STAGED, SHIFTS_TYPE_VERSION, EV_DURABLE, 0, sizeof(shifts_stage_t), "shifts.defaults_staged"},
    {SHIFTS_DEFAULTS_SET, SHIFTS_TYPE_VERSION, EV_DURABLE, 0, sizeof(shifts_commit_t), "shifts.defaults_set"},
    {SHIFTS_ROW_SET, SHIFTS_TYPE_VERSION, EV_DURABLE, 0, sizeof(shifts_row_set_t), "shifts.row_set"},
    {SHIFTS_ROW_DROPPED, SHIFTS_TYPE_VERSION, EV_DURABLE, 0, sizeof(shifts_key_t), "shifts.row_dropped"},
    {SHIFTS_NOTE_SET, SHIFTS_TYPE_VERSION, EV_DURABLE, 0, sizeof(shifts_note_t), "shifts.note_set"},
    {SHIFTS_EVENT_FROZEN, SHIFTS_TYPE_VERSION, EV_DURABLE, 0, sizeof(shifts_frozen_t), "shifts.event_frozen"},
    {SHIFTS_REJECTED, SHIFTS_TYPE_VERSION, EV_DURABLE, 0, sizeof(shifts_rejected_t), "shifts.rejected"},
};

const size_t shifts_n_types = sizeof(shifts_types) / sizeof(shifts_types[0]);

_Static_assert(sizeof(shifts_types) / sizeof(shifts_types[0]) == 16, "eight commands and eight facts");

const ev_type_t *shifts_row_of(uint16_t type) {
    size_t i;
    for (i = 0; i < shifts_n_types; i++) {
        if (shifts_types[i].id == type) return &shifts_types[i];
    }
    return NULL;
}

static const uint16_t fold_in[] = {
    SHIFTS_POSITION_SET, SHIFTS_DEFAULTS_STAGED, SHIFTS_DEFAULTS_SET, SHIFTS_ROW_SET,
    SHIFTS_ROW_DROPPED,  SHIFTS_NOTE_SET,        SHIFTS_EVENT_FROZEN, SHIFTS_REJECTED,
};

static const uint16_t command_in[] = {
    SHIFTS_PUT_POSITION, SHIFTS_STAGE_DEFAULTS, SHIFTS_COMMIT_DEFAULTS, SHIFTS_ASSIGN,
    SHIFTS_UNASSIGN,     SHIFTS_ADD,            SHIFTS_REMOVE,          SHIFTS_PUT_NOTE,
};

static const uint16_t command_emits[] = {
    SHIFTS_POSITION_SET, SHIFTS_DEFAULTS_STAGED, SHIFTS_DEFAULTS_SET, SHIFTS_ROW_SET,
    SHIFTS_ROW_DROPPED,  SHIFTS_NOTE_SET,        SHIFTS_REJECTED,
};

static const uint8_t command_reads[] = {CLUB_SLICE_STAFF, CLUB_SLICE_CALENDAR, CLUB_SLICE_PEOPLE};

static const uint16_t freeze_in[] = {CLUB_TICK};

static const uint16_t freeze_emits[] = {SHIFTS_EVENT_FROZEN};

static const uint8_t freeze_reads[] = {CLUB_SLICE_STAFF, CLUB_SLICE_CALENDAR};

static const club_fold_t shifts_folds[] = {
    {CLUB_SLICE_STAFF, sizeof(shifts_slice_t), shifts_fold, fold_in, sizeof fold_in / sizeof fold_in[0], "shifts"},
};

static const club_reactor_t shifts_reactors[] = {
    {shifts_react, command_in, sizeof command_in / sizeof command_in[0], command_reads,
     sizeof command_reads / sizeof command_reads[0], command_emits, sizeof command_emits / sizeof command_emits[0], 2,
     CLUB_RANK_DOMAIN, "shifts.commands"},
    {shifts_freeze_react, freeze_in, sizeof freeze_in / sizeof freeze_in[0], freeze_reads,
     sizeof freeze_reads / sizeof freeze_reads[0], freeze_emits, sizeof freeze_emits / sizeof freeze_emits[0],
     SHIFTS_FREEZE_PER_TICK, CLUB_RANK_DOMAIN, "shifts.freeze"},
};

const club_module_t shifts_module = {
    "shifts",
    shifts_types,
    sizeof(shifts_types) / sizeof(shifts_types[0]),
    shifts_folds,
    sizeof shifts_folds / sizeof shifts_folds[0],
    shifts_reactors,
    sizeof shifts_reactors / sizeof shifts_reactors[0],
};
