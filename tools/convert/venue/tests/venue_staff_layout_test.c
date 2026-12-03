#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/club/staff/contracts/contracts.h"
#include "systems/club/staff/shifts/shifts.h"
#include "tools/convert/venue/old/old_staff.h"

static void kinds(ctest_t *test) {
    CHECK_EQ_U64(test, OLD_SHIFTS_PUT_POSITION, SHIFTS_PUT_POSITION);
    CHECK_EQ_U64(test, OLD_SHIFTS_PUT_NOTE, SHIFTS_PUT_NOTE);
    CHECK_EQ_U64(test, OLD_SHIFTS_POSITION_SET, SHIFTS_POSITION_SET);
    CHECK_EQ_U64(test, OLD_SHIFTS_DEFAULTS_STAGED, SHIFTS_DEFAULTS_STAGED);
    CHECK_EQ_U64(test, OLD_SHIFTS_DEFAULTS_SET, SHIFTS_DEFAULTS_SET);
    CHECK_EQ_U64(test, OLD_SHIFTS_ROW_SET, SHIFTS_ROW_SET);
    CHECK_EQ_U64(test, OLD_SHIFTS_ROW_DROPPED, SHIFTS_ROW_DROPPED);
    CHECK_EQ_U64(test, OLD_SHIFTS_NOTE_SET, SHIFTS_NOTE_SET);
    CHECK_EQ_U64(test, OLD_SHIFTS_EVENT_FROZEN, SHIFTS_EVENT_FROZEN);
    CHECK_EQ_U64(test, OLD_SHIFTS_REJECTED, SHIFTS_REJECTED);
    CHECK_EQ_U64(test, OLD_CONTRACTS_PUT, CONTRACTS_PUT);
    CHECK_EQ_U64(test, OLD_CONTRACTS_PUT_PLANNED, CONTRACTS_PUT_PLANNED);
    CHECK_EQ_U64(test, OLD_CONTRACTS_CONTRACT_SET, CONTRACTS_CONTRACT_SET);
    CHECK_EQ_U64(test, OLD_CONTRACTS_ROLE_SET, CONTRACTS_ROLE_SET);
    CHECK_EQ_U64(test, OLD_CONTRACTS_APPROVED, CONTRACTS_APPROVED);
    CHECK_EQ_U64(test, OLD_CONTRACTS_REJECTED, CONTRACTS_REJECTED);
    CHECK_EQ_U64(test, OLD_CONTRACTS_PLANNED_SET, CONTRACTS_PLANNED_SET);
}

static void limits(ctest_t *test) {
    CHECK_EQ_U64(test, OLD_STAFF_ID_BYTES, CLUB_ID_BYTES);
    CHECK_EQ_U64(test, OLD_STAFF_NAME_BYTES, SHIFTS_NAME_BYTES);
    CHECK_EQ_U64(test, OLD_STAFF_NOTE_BYTES, SHIFTS_NOTE_BYTES);
    CHECK_EQ_U64(test, OLD_STAFF_STAGE_LINES, SHIFTS_STAGE_LINES);
    CHECK_EQ_U64(test, OLD_STAFF_LINES_CAP, SHIFTS_LINES_CAP);
    CHECK_EQ_U64(test, OLD_STAFF_PLANNED_ROWS, CONTRACTS_PLANNED_ROWS);
}

static void shift_positions(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(old_shifts_line_t), sizeof(shifts_line_t));
    CHECK_EQ_U64(test, offsetof(old_shifts_line_t, start_offset), offsetof(shifts_line_t, start_offset));
    CHECK_EQ_U64(test, offsetof(old_shifts_line_t, end_offset), offsetof(shifts_line_t, end_offset));
    CHECK_EQ_U64(test, sizeof(old_shifts_position_t), sizeof(shifts_position_t));
    CHECK_EQ_U64(test, offsetof(old_shifts_position_t, pay_cents), offsetof(shifts_position_t, pay_cents));
    CHECK_EQ_U64(test, offsetof(old_shifts_position_t, name), offsetof(shifts_position_t, name));
    CHECK_EQ_U64(test, sizeof(old_shifts_stage_t), sizeof(shifts_stage_t));
    CHECK_EQ_U64(test, offsetof(old_shifts_stage_t, first), offsetof(shifts_stage_t, first));
    CHECK_EQ_U64(test, offsetof(old_shifts_stage_t, count), offsetof(shifts_stage_t, n));
    CHECK_EQ_U64(test, offsetof(old_shifts_stage_t, total), offsetof(shifts_stage_t, total));
    CHECK_EQ_U64(test, offsetof(old_shifts_stage_t, line), offsetof(shifts_stage_t, line));
    CHECK_EQ_U64(test, offsetof(old_shifts_stage_t, reserved2), offsetof(shifts_stage_t, reserved2));
    CHECK_EQ_U64(test, sizeof(old_shifts_commit_t), sizeof(shifts_commit_t));
    CHECK_EQ_U64(test, offsetof(old_shifts_commit_t, since_utc), offsetof(shifts_commit_t, since_utc));
    CHECK_EQ_U64(test, offsetof(old_shifts_commit_t, total), offsetof(shifts_commit_t, total));
}

static void shift_rows(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(old_shifts_row_t), sizeof(shifts_row_t));
    CHECK_EQ_U64(test, offsetof(old_shifts_row_t, person), offsetof(shifts_row_t, person));
    CHECK_EQ_U64(test, offsetof(old_shifts_row_t, start_offset), offsetof(shifts_row_t, start_offset));
    CHECK_EQ_U64(test, offsetof(old_shifts_row_t, pay_cents), offsetof(shifts_row_t, pay_cents));
    CHECK_EQ_U64(test, sizeof(old_shifts_row_set_t), sizeof(shifts_row_set_t));
    CHECK_EQ_U64(test, offsetof(old_shifts_row_set_t, row), offsetof(shifts_row_set_t, row));
    CHECK_EQ_U64(test, sizeof(old_shifts_key_t), sizeof(shifts_key_t));
    CHECK_EQ_U64(test, offsetof(old_shifts_key_t, position), offsetof(shifts_key_t, position));
    CHECK_EQ_U64(test, sizeof(old_shifts_note_t), sizeof(shifts_note_t));
    CHECK_EQ_U64(test, offsetof(old_shifts_note_t, text), offsetof(shifts_note_t, text));
    CHECK_EQ_U64(test, sizeof(old_shifts_frozen_t), sizeof(shifts_frozen_t));
    CHECK_EQ_U64(test, offsetof(old_shifts_frozen_t, start_utc), offsetof(shifts_frozen_t, start_utc));
    CHECK_EQ_U64(test, offsetof(old_shifts_frozen_t, end_utc), offsetof(shifts_frozen_t, end_utc));
    CHECK_EQ_U64(test, sizeof(old_shifts_rejected_t), sizeof(shifts_rejected_t));
    CHECK_EQ_U64(test, offsetof(old_shifts_rejected_t, command), offsetof(shifts_rejected_t, command));
    CHECK_EQ_U64(test, offsetof(old_shifts_rejected_t, person), offsetof(shifts_rejected_t, person));
}

static void contract_fields(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(old_contracts_contract_t), sizeof(contracts_contract_t));
    CHECK_EQ_U64(test, offsetof(old_contracts_contract_t, kind), offsetof(contracts_contract_t, kind));
    CHECK_EQ_U64(test, offsetof(old_contracts_contract_t, person), offsetof(contracts_contract_t, person));
    CHECK_EQ_U64(test, offsetof(old_contracts_contract_t, start_day), offsetof(contracts_contract_t, start_day));
    CHECK_EQ_U64(test, offsetof(old_contracts_contract_t, end_day), offsetof(contracts_contract_t, end_day));
    CHECK_EQ_U64(test, offsetof(old_contracts_contract_t, daily_minutes), offsetof(contracts_contract_t, daily_minutes));
    CHECK_EQ_U64(test, offsetof(old_contracts_contract_t, register_day), offsetof(contracts_contract_t, register_day));
    CHECK_EQ_U64(test, offsetof(old_contracts_contract_t, medical_day), offsetof(contracts_contract_t, medical_day));
    CHECK_EQ_U64(test, offsetof(old_contracts_contract_t, period_start_day), offsetof(contracts_contract_t, period_start_day));
    CHECK_EQ_U64(test, offsetof(old_contracts_contract_t, position), offsetof(contracts_contract_t, position));
    CHECK_EQ_U64(test, offsetof(old_contracts_contract_t, reserved), offsetof(contracts_contract_t, reserved));
    CHECK_EQ_U64(test, sizeof(old_contracts_role_t), sizeof(contracts_role_t));
}

static void contract_facts(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(old_contracts_approval_t), sizeof(contracts_approval_t));
    CHECK_EQ_U64(test, offsetof(old_contracts_approval_t, person), offsetof(contracts_approval_t, person));
    CHECK_EQ_U64(test, offsetof(old_contracts_approval_t, decided_utc), offsetof(contracts_approval_t, decided_utc));
    CHECK_EQ_U64(test, offsetof(old_contracts_approval_t, shifts), offsetof(contracts_approval_t, shifts));
    CHECK_EQ_U64(test, offsetof(old_contracts_approval_t, minutes), offsetof(contracts_approval_t, minutes));
    CHECK_EQ_U64(test, offsetof(old_contracts_approval_t, hash), offsetof(contracts_approval_t, hash));
    CHECK_EQ_U64(test, offsetof(old_contracts_approval_t, late), offsetof(contracts_approval_t, late));
    CHECK_EQ_U64(test, sizeof(old_contracts_row_t), sizeof(contracts_row_t));
    CHECK_EQ_U64(test, offsetof(old_contracts_row_t, person), offsetof(contracts_row_t, person));
    CHECK_EQ_U64(test, offsetof(old_contracts_row_t, event_first), offsetof(contracts_row_t, event_first));
    CHECK_EQ_U64(test, offsetof(old_contracts_row_t, reserved2), offsetof(contracts_row_t, reserved2));
    CHECK_EQ_U64(test, sizeof(old_contracts_planned_t), sizeof(contracts_planned_t));
    CHECK_EQ_U64(test, offsetof(old_contracts_planned_t, index), offsetof(contracts_planned_t, index));
    CHECK_EQ_U64(test, offsetof(old_contracts_planned_t, count), offsetof(contracts_planned_t, count));
    CHECK_EQ_U64(test, offsetof(old_contracts_planned_t, rows), offsetof(contracts_planned_t, rows));
    CHECK_EQ_U64(test, sizeof(old_contracts_rejected_t), sizeof(contracts_rejected_t));
    CHECK_EQ_U64(test, offsetof(old_contracts_rejected_t, command), offsetof(contracts_rejected_t, command));
    CHECK_EQ_U64(test, offsetof(old_contracts_rejected_t, person), offsetof(contracts_rejected_t, person));
    CHECK_EQ_U64(test, offsetof(old_contracts_rejected_t, reserved2), offsetof(contracts_rejected_t, reserved2));
}

static void t_vendored_staff_layouts_equal_old_headers(ctest_t *test) {
    kinds(test);
    limits(test);
    shift_positions(test);
    shift_rows(test);
    contract_fields(test);
    contract_facts(test);
}

CTEST_SUITE("venue_staff_layout", {"vendored_staff_layouts_equal_old_headers", t_vendored_staff_layouts_equal_old_headers})
