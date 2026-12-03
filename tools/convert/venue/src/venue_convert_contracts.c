#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/convert/venue/src/venue_convert_internal.h"

_Static_assert(offsetof(old_contracts_contract_t, reserved) == offsetof(staff_contract, reserved), "the contract is kept");
_Static_assert(sizeof(staff_contract) <= sizeof(old_contracts_contract_t), "a contract only loses reserved bytes");
_Static_assert(sizeof(old_contracts_row_t) == sizeof(staff_schedule_row), "an old row is a new row");
_Static_assert(offsetof(old_contracts_row_t, reserved2) == offsetof(staff_schedule_row, reserved_tail), "the row is kept");
_Static_assert(offsetof(old_contracts_row_t, event_first) == offsetof(staff_schedule_row, event_first), "the row is kept");
_Static_assert(sizeof(old_contracts_rejected_t) == sizeof(staff_contract_refusal), "a refusal keeps its layout");
_Static_assert(OLD_CONTRACTS_PUT_PLANNED - OLD_CONTRACTS_PUT + 1 == STAFF_CONTRACT_COMMAND_LAST, "the four commands");
_Static_assert(STAFF_PLANNED_ROWS_MAX >= OLD_STAFF_PLANNED_ROWS, "a batch holds an old pair");

static convert_rc map_contract(venue_convert *venue, const convert_old *record, convert *frame) {
    uint32_t used = (uint32_t)sizeof(staff_contract);
    if (!venue_convert_zero(record->payload + used, (uint32_t)sizeof(old_contracts_contract_t) - used)) return CONVERT_MAPPING;
    memcpy(venue->payload, record->payload, used);
    return venue_convert_rules(venue, frame, STAFF_CONTRACTS_CONTRACT_SET, used);
}

static convert_rc map_approved(venue_convert *venue, const convert_old *record, convert *frame) {
    old_contracts_approval_t old;
    staff_approval event;
    venue_convert_out out = {STAFF_CONTRACTS_APPROVED, sizeof event, CONVERT_TIME_WHEN, 0};
    memcpy(&old, record->payload, sizeof old);
    memset(&event, 0, sizeof event);
    event.hash = old.hash;
    event.month_day = old.month_day;
    event.person = old.person;
    event.shifts = old.shifts;
    event.minutes = old.minutes;
    event.late = old.late;
    memcpy(event.reserved, old.reserved, sizeof event.reserved);
    out.when = old.decided_utc;
    memcpy(venue->payload, &event, sizeof event);
    return venue_convert_emit(venue, frame, &out);
}

static uint16_t command_of(uint16_t old) {
    if (old < OLD_CONTRACTS_PUT || old > OLD_CONTRACTS_PUT_PLANNED) return 0;
    return (uint16_t)(old - OLD_CONTRACTS_PUT + STAFF_CONTRACT_COMMAND_PUT);
}

static convert_rc map_rejected(venue_convert *venue, const convert_old *record, convert *frame) {
    old_contracts_rejected_t old;
    staff_contract_refusal event;
    memcpy(&old, record->payload, sizeof old);
    memcpy(&event, &old, sizeof event);
    event.command = command_of(old.command);
    if (event.command == 0) return CONVERT_MAPPING;
    memcpy(venue->payload, &event, sizeof event);
    return venue_convert_rules(venue, frame, STAFF_CONTRACTS_REJECTED, sizeof event);
}

static bool planned_fits(const old_contracts_planned_t *old) {
    const unsigned char *rows = (const unsigned char *)old->rows;
    uint32_t used = (uint32_t)old->count * (uint32_t)sizeof old->rows[0];
    if (old->count > OLD_STAFF_PLANNED_ROWS || old->reserved != 0) return false;
    return venue_convert_zero(rows + used, (uint32_t)sizeof old->rows - used);
}

static convert_rc map_planned(venue_convert *venue, const convert_old *record, convert *frame) {
    old_contracts_planned_t old;
    staff_planned event;
    uint32_t rows;
    memcpy(&old, record->payload, sizeof old);
    if (!planned_fits(&old)) return CONVERT_MAPPING;
    rows = (uint32_t)old.count * (uint32_t)sizeof old.rows[0];
    memset(&event, 0, sizeof event);
    event.month_day = old.month_day;
    event.index = old.index;
    event.row_count = old.count;
    memcpy(venue->payload, &event, sizeof event);
    memcpy(venue->payload + sizeof event, old.rows, rows);
    return venue_convert_rules(venue, frame, STAFF_CONTRACTS_PLANNED_SET, (uint32_t)sizeof event + rows);
}

convert_rc venue_convert_contracts(venue_convert *venue, const convert_old *record, convert *frame) {
    switch (record->type) {
    case OLD_CONTRACTS_CONTRACT_SET: return map_contract(venue, record, frame);
    case OLD_CONTRACTS_APPROVED: return map_approved(venue, record, frame);
    case OLD_CONTRACTS_REJECTED: return map_rejected(venue, record, frame);
    case OLD_CONTRACTS_PLANNED_SET: return map_planned(venue, record, frame);
    default: return CONVERT_UNMAPPED;
    }
}
