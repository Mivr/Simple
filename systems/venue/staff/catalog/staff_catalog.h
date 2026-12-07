#ifndef SYSTEMS_VENUE_STAFF_CATALOG_STAFF_CATALOG_H
#define SYSTEMS_VENUE_STAFF_CATALOG_STAFF_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/venue/staff/catalog/staff_kinds.h"

enum {
    STAFF_DEFAULT_LINE_BYTES = 6,
    STAFF_REQUEST_LINE_BYTES = 6,
    STAFF_SCHEDULE_ROW_BYTES = 32,
    STAFF_PUT_POSITION_BYTES = 64,
    STAFF_PUT_DEFAULTS_BYTES = 56,
    STAFF_PUT_SHIFT_BYTES = 72,
    STAFF_SHIFT_KEY_BYTES = 56,
    STAFF_PUT_CONTRACT_BYTES = 72,
    STAFF_PUT_ROLE_BYTES = 40,
    STAFF_APPROVE_BYTES = 56,
    STAFF_POSITION_BYTES = 32,
    STAFF_DEFAULTS_BYTES = 24,
    STAFF_SHIFT_ROW_BYTES = 32,
    STAFF_ROW_DROP_BYTES = 24,
    STAFF_NOTE_BYTES = 24,
    STAFF_FROZEN_BYTES = 48,
    STAFF_SHIFT_REFUSAL_BYTES = 32,
    STAFF_CONTRACT_BYTES = 40,
    STAFF_ROLE_BYTES = 8,
    STAFF_APPROVAL_BYTES = 32,
    STAFF_PLANNED_BYTES = 8,
    STAFF_CONTRACT_REFUSAL_BYTES = 16,
    STAFF_RAISE_REFUSAL_BYTES = 24,
    STAFF_ANSWERED_SHIFTS_BYTES = 96,
    STAFF_ANSWERED_REPORT_BYTES = 56,
    STAFF_ANSWERED_RECORDS_BYTES = 64
};

typedef struct staff_default_line {
    uint8_t position;
    uint8_t count;
    int16_t start_offset;
    int16_t end_offset;
} staff_default_line;

typedef struct staff_request_line {
    uint8_t position;
    uint8_t count;
    int16_t start_offset;
    int16_t end_offset;
} staff_request_line;

typedef struct staff_schedule_row {
    int64_t start_utc;
    int64_t end_utc;
    uint32_t person;
    uint8_t position;
    uint8_t slot;
    uint16_t reserved;
    uint32_t event_first;
    uint32_t reserved_tail;
} staff_schedule_row;

typedef struct staff_put_position {
    call_request call;
    uint8_t position;
    uint8_t reserved_position[3];
    int32_t pay_cents;
    char name[STAFF_NAME_BYTES];
} staff_put_position;

typedef struct staff_put_defaults {
    call_request call;
    uint8_t series[STAFF_ID_BYTES];
    uint16_t line_count;
    uint8_t reserved[6];
} staff_put_defaults;

typedef struct staff_put_shift {
    call_request call;
    uint8_t event[STAFF_ID_BYTES];
    uint32_t person;
    uint8_t position;
    uint8_t slot;
    uint8_t fix;
    uint8_t note_given;
    int16_t start_offset;
    int16_t end_offset;
    int32_t pay_cents;
    uint16_t note_bytes;
    uint8_t reserved[6];
} staff_put_shift;

typedef struct staff_shift_key {
    call_request call;
    uint8_t event[STAFF_ID_BYTES];
    uint8_t position;
    uint8_t slot;
    uint8_t reserved[6];
} staff_shift_key;

typedef struct staff_put_contract {
    call_request call;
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
    uint8_t reserved[7];
} staff_put_contract;

typedef struct staff_put_role {
    call_request call;
    uint8_t position;
    uint8_t role;
    uint8_t reserved[6];
} staff_put_role;

typedef struct staff_approve {
    call_request call;
    uint64_t hash;
    int32_t month_day;
    uint32_t shifts;
    uint32_t minutes;
    uint16_t row_count;
    uint8_t late;
    uint8_t reserved;
} staff_approve;

typedef struct staff_position {
    uint8_t position;
    uint8_t reserved[3];
    int32_t pay_cents;
    char name[STAFF_NAME_BYTES];
} staff_position;

typedef struct staff_defaults {
    uint8_t series[STAFF_ID_BYTES];
    uint16_t line_count;
    uint8_t reserved[6];
} staff_defaults;

typedef struct staff_shift_row {
    uint8_t event[STAFF_ID_BYTES];
    uint8_t position;
    uint8_t slot;
    uint8_t flags;
    uint8_t reserved;
    uint32_t person;
    int16_t start_offset;
    int16_t end_offset;
    int32_t pay_cents;
} staff_shift_row;

typedef struct staff_row_drop {
    uint8_t event[STAFF_ID_BYTES];
    uint8_t position;
    uint8_t slot;
    uint8_t reserved[6];
} staff_row_drop;

typedef struct staff_note {
    uint8_t event[STAFF_ID_BYTES];
    uint8_t position;
    uint8_t slot;
    uint16_t note_bytes;
    uint32_t reserved;
} staff_note;

typedef struct staff_frozen {
    uint8_t event[STAFF_ID_BYTES];
    uint8_t series[STAFF_ID_BYTES];
    int64_t start_utc;
    int64_t end_utc;
} staff_frozen;

typedef struct staff_shift_refusal {
    uint8_t subject[STAFF_ID_BYTES];
    uint16_t command;
    uint8_t reason;
    uint8_t position;
    uint8_t slot;
    uint8_t reserved[3];
    uint32_t person;
    uint32_t reserved_tail;
} staff_shift_refusal;

typedef struct staff_contract {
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
    uint8_t reserved[7];
} staff_contract;

typedef struct staff_role {
    uint8_t position;
    uint8_t role;
    uint8_t reserved[6];
} staff_role;

typedef struct staff_approval {
    uint64_t hash;
    int32_t month_day;
    uint32_t person;
    uint32_t shifts;
    uint32_t minutes;
    uint8_t late;
    uint8_t reserved[7];
} staff_approval;

typedef struct staff_planned {
    int32_t month_day;
    uint16_t index;
    uint16_t row_count;
} staff_planned;

typedef struct staff_contract_refusal {
    uint32_t subject;
    uint16_t command;
    uint8_t reason;
    uint8_t reserved;
    uint32_t person;
    uint32_t reserved_tail;
} staff_contract_refusal;

typedef struct staff_raise_refusal {
    uint16_t kind;
    uint8_t reserved[6];
    uint8_t subject[STAFF_ID_BYTES];
} staff_raise_refusal;

typedef struct staff_answered_shifts {
    call_request call;
    uint8_t event[STAFF_ID_BYTES];
    uint8_t series[STAFF_ID_BYTES];
    uint32_t person;
    uint32_t holder;
    uint32_t offset;
    int32_t from_night;
    int32_t to_night;
    uint16_t text_bytes;
    uint8_t outcome;
    uint8_t reason;
    uint8_t position;
    uint8_t slot;
    uint8_t target;
    uint8_t note_outcome;
    uint8_t note_reason;
    uint8_t reserved[3];
} staff_answered_shifts;

typedef struct staff_answered_report {
    call_request call;
    int32_t from_day;
    int32_t to_day;
    uint32_t person;
    uint32_t offset;
    uint16_t text_bytes;
    uint8_t outcome;
    uint8_t reserved[5];
} staff_answered_report;

typedef struct staff_answered_records {
    call_request call;
    uint32_t person;
    int32_t month_day;
    uint32_t shifts;
    uint32_t minutes;
    uint32_t offset;
    uint16_t contract;
    uint16_t text_bytes;
    uint8_t position;
    uint8_t role;
    uint8_t part;
    uint8_t late;
    uint8_t outcome;
    uint8_t reason;
    uint8_t reserved[2];
} staff_answered_records;

_Static_assert(sizeof(staff_default_line) == STAFF_DEFAULT_LINE_BYTES, "staff_default_line is 6 bytes");
_Static_assert(sizeof(staff_request_line) == STAFF_REQUEST_LINE_BYTES, "staff_request_line is 6 bytes");
_Static_assert(sizeof(staff_schedule_row) == STAFF_SCHEDULE_ROW_BYTES, "staff_schedule_row is 32 bytes");
_Static_assert(sizeof(staff_put_position) == STAFF_PUT_POSITION_BYTES, "staff_put_position is 64 bytes");
_Static_assert(sizeof(staff_put_defaults) == STAFF_PUT_DEFAULTS_BYTES, "staff_put_defaults is 56 bytes");
_Static_assert(sizeof(staff_put_shift) == STAFF_PUT_SHIFT_BYTES, "staff_put_shift is 72 bytes");
_Static_assert(sizeof(staff_shift_key) == STAFF_SHIFT_KEY_BYTES, "staff_shift_key is 56 bytes");
_Static_assert(sizeof(staff_put_contract) == STAFF_PUT_CONTRACT_BYTES, "staff_put_contract is 72 bytes");
_Static_assert(sizeof(staff_put_role) == STAFF_PUT_ROLE_BYTES, "staff_put_role is 40 bytes");
_Static_assert(sizeof(staff_approve) == STAFF_APPROVE_BYTES, "staff_approve is 56 bytes");
_Static_assert(sizeof(staff_position) == STAFF_POSITION_BYTES, "staff_position is 32 bytes");
_Static_assert(sizeof(staff_defaults) == STAFF_DEFAULTS_BYTES, "staff_defaults is 24 bytes");
_Static_assert(sizeof(staff_shift_row) == STAFF_SHIFT_ROW_BYTES, "staff_shift_row is 32 bytes");
_Static_assert(sizeof(staff_row_drop) == STAFF_ROW_DROP_BYTES, "staff_row_drop is 24 bytes");
_Static_assert(sizeof(staff_note) == STAFF_NOTE_BYTES, "staff_note is 24 bytes");
_Static_assert(sizeof(staff_frozen) == STAFF_FROZEN_BYTES, "staff_frozen is 48 bytes");
_Static_assert(sizeof(staff_shift_refusal) == STAFF_SHIFT_REFUSAL_BYTES, "staff_shift_refusal is 32 bytes");
_Static_assert(sizeof(staff_contract) == STAFF_CONTRACT_BYTES, "staff_contract is 40 bytes");
_Static_assert(sizeof(staff_role) == STAFF_ROLE_BYTES, "staff_role is 8 bytes");
_Static_assert(sizeof(staff_approval) == STAFF_APPROVAL_BYTES, "staff_approval is 32 bytes");
_Static_assert(sizeof(staff_planned) == STAFF_PLANNED_BYTES, "staff_planned is 8 bytes");
_Static_assert(sizeof(staff_contract_refusal) == STAFF_CONTRACT_REFUSAL_BYTES, "staff_contract_refusal is 16 bytes");
_Static_assert(sizeof(staff_raise_refusal) == STAFF_RAISE_REFUSAL_BYTES, "staff_raise_refusal is 24 bytes");
_Static_assert(sizeof(staff_answered_shifts) == STAFF_ANSWERED_SHIFTS_BYTES, "staff_answered_shifts is 96 bytes");
_Static_assert(sizeof(staff_answered_report) == STAFF_ANSWERED_REPORT_BYTES, "staff_answered_report is 56 bytes");
_Static_assert(sizeof(staff_answered_records) == STAFF_ANSWERED_RECORDS_BYTES, "staff_answered_records is 64 bytes");

extern const ev_entry staff_shifts_put_position_entry;
extern const ev_entry staff_shifts_put_defaults_entry;
extern const ev_entry staff_shifts_assign_entry;
extern const ev_entry staff_shifts_unassign_entry;
extern const ev_entry staff_shifts_add_entry;
extern const ev_entry staff_shifts_remove_entry;
extern const ev_entry staff_contracts_put_entry;
extern const ev_entry staff_contracts_put_role_entry;
extern const ev_entry staff_contracts_approve_entry;
extern const ev_entry staff_shifts_position_set_entry;
extern const ev_entry staff_shifts_defaults_set_entry;
extern const ev_entry staff_shifts_row_set_entry;
extern const ev_entry staff_shifts_row_dropped_entry;
extern const ev_entry staff_shifts_note_set_entry;
extern const ev_entry staff_shifts_event_frozen_entry;
extern const ev_entry staff_shifts_rejected_entry;
extern const ev_entry staff_contracts_contract_set_entry;
extern const ev_entry staff_contracts_role_set_entry;
extern const ev_entry staff_contracts_approved_entry;
extern const ev_entry staff_contracts_planned_set_entry;
extern const ev_entry staff_contracts_rejected_entry;
extern const ev_entry staff_raise_refused_entry;
extern const ev_entry staff_answered_shifts_entry;
extern const ev_entry staff_answered_report_entry;
extern const ev_entry staff_answered_records_entry;
extern const ev_catalog staff_catalog;

#endif
