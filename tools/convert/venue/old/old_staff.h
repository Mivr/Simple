#ifndef TOOLS_CONVERT_VENUE_OLD_OLD_STAFF_H
#define TOOLS_CONVERT_VENUE_OLD_OLD_STAFF_H

#include <stddef.h>
#include <stdint.h>

enum {
    OLD_STAFF_ID_BYTES = 16,
    OLD_STAFF_NAME_BYTES = 24,
    OLD_STAFF_NOTE_BYTES = 52,
    OLD_STAFF_STAGE_LINES = 8,
    OLD_STAFF_LINES_CAP = 12,
    OLD_STAFF_PLANNED_ROWS = 2,
    OLD_STAFF_VERSION = 1
};

enum {
    OLD_SHIFTS_PUT_POSITION = 0x0600,
    OLD_SHIFTS_PUT_NOTE = 0x0607,
    OLD_SHIFTS_POSITION_SET = 0x0640,
    OLD_SHIFTS_DEFAULTS_STAGED = 0x0641,
    OLD_SHIFTS_DEFAULTS_SET = 0x0642,
    OLD_SHIFTS_ROW_SET = 0x0643,
    OLD_SHIFTS_ROW_DROPPED = 0x0644,
    OLD_SHIFTS_NOTE_SET = 0x0645,
    OLD_SHIFTS_EVENT_FROZEN = 0x0646,
    OLD_SHIFTS_REJECTED = 0x0647
};

enum {
    OLD_CONTRACTS_PUT = 0x0610,
    OLD_CONTRACTS_PUT_PLANNED = 0x0613,
    OLD_CONTRACTS_CONTRACT_SET = 0x0650,
    OLD_CONTRACTS_ROLE_SET = 0x0651,
    OLD_CONTRACTS_APPROVED = 0x0652,
    OLD_CONTRACTS_REJECTED = 0x0653,
    OLD_CONTRACTS_PLANNED_SET = 0x0654
};

typedef struct old_shifts_line_t {
    uint8_t position;
    uint8_t count;
    int16_t start_offset;
    int16_t end_offset;
} old_shifts_line_t;

typedef struct old_shifts_position_t {
    uint8_t position;
    uint8_t reserved[3];
    int32_t pay_cents;
    char name[OLD_STAFF_NAME_BYTES];
} old_shifts_position_t;

typedef struct old_shifts_stage_t {
    uint8_t series[OLD_STAFF_ID_BYTES];
    uint8_t first;
    uint8_t count;
    uint8_t total;
    uint8_t reserved;
    old_shifts_line_t line[OLD_STAFF_STAGE_LINES];
    uint8_t reserved2[4];
} old_shifts_stage_t;

typedef struct old_shifts_commit_t {
    uint8_t series[OLD_STAFF_ID_BYTES];
    int64_t since_utc;
    uint8_t total;
    uint8_t reserved[7];
} old_shifts_commit_t;

typedef struct old_shifts_row_t {
    uint8_t position;
    uint8_t slot;
    uint8_t flags;
    uint8_t reserved;
    uint32_t person;
    int16_t start_offset;
    int16_t end_offset;
    int32_t pay_cents;
} old_shifts_row_t;

typedef struct old_shifts_row_set_t {
    uint8_t event[OLD_STAFF_ID_BYTES];
    old_shifts_row_t row;
} old_shifts_row_set_t;

typedef struct old_shifts_key_t {
    uint8_t event[OLD_STAFF_ID_BYTES];
    uint8_t position;
    uint8_t slot;
    uint8_t reserved[2];
} old_shifts_key_t;

typedef struct old_shifts_note_t {
    uint8_t event[OLD_STAFF_ID_BYTES];
    uint8_t position;
    uint8_t slot;
    uint8_t reserved[2];
    char text[OLD_STAFF_NOTE_BYTES];
} old_shifts_note_t;

typedef struct old_shifts_frozen_t {
    uint8_t event[OLD_STAFF_ID_BYTES];
    uint8_t series[OLD_STAFF_ID_BYTES];
    int64_t start_utc;
    int64_t end_utc;
} old_shifts_frozen_t;

typedef struct old_shifts_rejected_t {
    uint8_t subject[OLD_STAFF_ID_BYTES];
    uint16_t command;
    uint8_t reason;
    uint8_t position;
    uint8_t slot;
    uint8_t reserved[3];
    uint32_t person;
} old_shifts_rejected_t;

typedef struct old_contracts_contract_t {
    uint16_t contract;
    uint8_t kind;
    uint8_t reference_months;
    uint32_t person;
    int32_t start_day;
    int32_t end_day;
    uint16_t daily_minutes;
    uint8_t break_minutes;
    uint8_t flags;
    int32_t register_day;
    int32_t medical_day;
    int32_t period_start_day;
    uint8_t position;
    uint8_t reserved[39];
} old_contracts_contract_t;

typedef struct old_contracts_role_t {
    uint8_t position;
    uint8_t role;
    uint8_t reserved[6];
} old_contracts_role_t;

typedef struct old_contracts_approval_t {
    int32_t month_day;
    uint32_t person;
    int64_t decided_utc;
    uint32_t shifts;
    uint32_t minutes;
    uint64_t hash;
    uint8_t late;
    uint8_t reserved[7];
} old_contracts_approval_t;

typedef struct old_contracts_row_t {
    int64_t start_utc;
    int64_t end_utc;
    uint32_t person;
    uint8_t position;
    uint8_t slot;
    uint16_t reserved;
    uint32_t event_first;
    uint32_t reserved2;
} old_contracts_row_t;

typedef struct old_contracts_planned_t {
    int32_t month_day;
    uint16_t index;
    uint8_t count;
    uint8_t reserved;
    old_contracts_row_t rows[OLD_STAFF_PLANNED_ROWS];
} old_contracts_planned_t;

typedef struct old_contracts_rejected_t {
    uint32_t subject;
    uint16_t command;
    uint8_t reason;
    uint8_t reserved;
    uint32_t person;
    uint32_t reserved2;
} old_contracts_rejected_t;

_Static_assert(sizeof(old_shifts_line_t) == 6, "an old default line is 6 bytes");
_Static_assert(offsetof(old_shifts_line_t, start_offset) == 2, "old_shifts_line_t.start_offset is at 2");
_Static_assert(offsetof(old_shifts_line_t, end_offset) == 4, "old_shifts_line_t.end_offset is at 4");
_Static_assert(sizeof(old_shifts_position_t) == 32, "the old position payload is 32 bytes");
_Static_assert(offsetof(old_shifts_position_t, pay_cents) == 4, "old_shifts_position_t.pay_cents is at 4");
_Static_assert(offsetof(old_shifts_position_t, name) == 8, "old_shifts_position_t.name is at 8");
_Static_assert(sizeof(old_shifts_stage_t) == 72, "the old stage payload is 72 bytes");
_Static_assert(offsetof(old_shifts_stage_t, first) == 16, "old_shifts_stage_t.first is at 16");
_Static_assert(offsetof(old_shifts_stage_t, line) == 20, "old_shifts_stage_t.line is at 20");
_Static_assert(offsetof(old_shifts_stage_t, reserved2) == 68, "old_shifts_stage_t.reserved2 is at 68");
_Static_assert(sizeof(old_shifts_commit_t) == 32, "the old commit payload is 32 bytes");
_Static_assert(offsetof(old_shifts_commit_t, since_utc) == 16, "old_shifts_commit_t.since_utc is at 16");
_Static_assert(offsetof(old_shifts_commit_t, total) == 24, "old_shifts_commit_t.total is at 24");
_Static_assert(sizeof(old_shifts_row_t) == 16, "an old shift row is 16 bytes");
_Static_assert(offsetof(old_shifts_row_t, person) == 4, "old_shifts_row_t.person is at 4");
_Static_assert(offsetof(old_shifts_row_t, start_offset) == 8, "old_shifts_row_t.start_offset is at 8");
_Static_assert(offsetof(old_shifts_row_t, pay_cents) == 12, "old_shifts_row_t.pay_cents is at 12");
_Static_assert(sizeof(old_shifts_row_set_t) == 32, "the old row payload is 32 bytes");
_Static_assert(offsetof(old_shifts_row_set_t, row) == 16, "old_shifts_row_set_t.row is at 16");
_Static_assert(sizeof(old_shifts_key_t) == 20, "the old key payload is 20 bytes");
_Static_assert(offsetof(old_shifts_key_t, position) == 16, "old_shifts_key_t.position is at 16");
_Static_assert(sizeof(old_shifts_note_t) == 72, "the old note payload is 72 bytes");
_Static_assert(offsetof(old_shifts_note_t, text) == 20, "old_shifts_note_t.text is at 20");
_Static_assert(sizeof(old_shifts_frozen_t) == 48, "the old frozen payload is 48 bytes");
_Static_assert(offsetof(old_shifts_frozen_t, start_utc) == 32, "old_shifts_frozen_t.start_utc is at 32");
_Static_assert(offsetof(old_shifts_frozen_t, end_utc) == 40, "old_shifts_frozen_t.end_utc is at 40");
_Static_assert(sizeof(old_shifts_rejected_t) == 28, "the old shifts rejection is 28 bytes");
_Static_assert(offsetof(old_shifts_rejected_t, command) == 16, "old_shifts_rejected_t.command is at 16");
_Static_assert(offsetof(old_shifts_rejected_t, reserved) == 21, "old_shifts_rejected_t.reserved is at 21");
_Static_assert(offsetof(old_shifts_rejected_t, person) == 24, "old_shifts_rejected_t.person is at 24");
_Static_assert(sizeof(old_contracts_contract_t) == 72, "the old contract payload is 72 bytes");
_Static_assert(offsetof(old_contracts_contract_t, kind) == 2, "old_contracts_contract_t.kind is at 2");
_Static_assert(offsetof(old_contracts_contract_t, person) == 4, "old_contracts_contract_t.person is at 4");
_Static_assert(offsetof(old_contracts_contract_t, start_day) == 8, "old_contracts_contract_t.start_day is at 8");
_Static_assert(offsetof(old_contracts_contract_t, end_day) == 12, "old_contracts_contract_t.end_day is at 12");
_Static_assert(offsetof(old_contracts_contract_t, daily_minutes) == 16, "old_contracts_contract_t.daily_minutes is at 16");
_Static_assert(offsetof(old_contracts_contract_t, register_day) == 20, "old_contracts_contract_t.register_day is at 20");
_Static_assert(offsetof(old_contracts_contract_t, medical_day) == 24, "old_contracts_contract_t.medical_day is at 24");
_Static_assert(offsetof(old_contracts_contract_t, period_start_day) == 28, "old_contracts_contract_t.period_start_day is at 28");
_Static_assert(offsetof(old_contracts_contract_t, position) == 32, "old_contracts_contract_t.position is at 32");
_Static_assert(offsetof(old_contracts_contract_t, reserved) == 33, "old_contracts_contract_t.reserved is at 33");
_Static_assert(sizeof(old_contracts_role_t) == 8, "the old role payload is 8 bytes");
_Static_assert(sizeof(old_contracts_approval_t) == 40, "the old approval payload is 40 bytes");
_Static_assert(offsetof(old_contracts_approval_t, person) == 4, "old_contracts_approval_t.person is at 4");
_Static_assert(offsetof(old_contracts_approval_t, decided_utc) == 8, "old_contracts_approval_t.decided_utc is at 8");
_Static_assert(offsetof(old_contracts_approval_t, shifts) == 16, "old_contracts_approval_t.shifts is at 16");
_Static_assert(offsetof(old_contracts_approval_t, minutes) == 20, "old_contracts_approval_t.minutes is at 20");
_Static_assert(offsetof(old_contracts_approval_t, hash) == 24, "old_contracts_approval_t.hash is at 24");
_Static_assert(offsetof(old_contracts_approval_t, late) == 32, "old_contracts_approval_t.late is at 32");
_Static_assert(sizeof(old_contracts_row_t) == 32, "an old schedule row is 32 bytes");
_Static_assert(offsetof(old_contracts_row_t, person) == 16, "old_contracts_row_t.person is at 16");
_Static_assert(offsetof(old_contracts_row_t, position) == 20, "old_contracts_row_t.position is at 20");
_Static_assert(offsetof(old_contracts_row_t, event_first) == 24, "old_contracts_row_t.event_first is at 24");
_Static_assert(offsetof(old_contracts_row_t, reserved2) == 28, "old_contracts_row_t.reserved2 is at 28");
_Static_assert(sizeof(old_contracts_planned_t) == 72, "the old planned payload is 72 bytes");
_Static_assert(offsetof(old_contracts_planned_t, index) == 4, "old_contracts_planned_t.index is at 4");
_Static_assert(offsetof(old_contracts_planned_t, count) == 6, "old_contracts_planned_t.count is at 6");
_Static_assert(offsetof(old_contracts_planned_t, rows) == 8, "old_contracts_planned_t.rows is at 8");
_Static_assert(sizeof(old_contracts_rejected_t) == 16, "the old contracts rejection is 16 bytes");
_Static_assert(offsetof(old_contracts_rejected_t, command) == 4, "old_contracts_rejected_t.command is at 4");
_Static_assert(offsetof(old_contracts_rejected_t, person) == 8, "old_contracts_rejected_t.person is at 8");
_Static_assert(offsetof(old_contracts_rejected_t, reserved2) == 12, "old_contracts_rejected_t.reserved2 is at 12");

#endif
