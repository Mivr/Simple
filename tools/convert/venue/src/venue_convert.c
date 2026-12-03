#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/convert/venue/src/venue_convert_internal.h"

static const venue_convert_row ROWS[] = {
    {OLD_CAL_EVENT_SET, sizeof(old_cal_event_core_t), CALENDAR_EVENT_SET},
    {OLD_CAL_EVENT_NAMED, sizeof(old_cal_event_text_t), 0},
    {OLD_CAL_EVENT_SLUGGED, sizeof(old_cal_event_text_t), 0},
    {OLD_CAL_BRAND_SET, sizeof(old_cal_brand_t), 0},
    {OLD_CAL_EVENT_REMOVED, sizeof(old_cal_event_id_t), CALENDAR_EVENT_REMOVED},
    {OLD_CAL_REJECTED, sizeof(old_cal_rejected_t), CALENDAR_REJECTED},
    {OLD_CAL_EVENT_SERIES_SET, sizeof(old_cal_event_series_t), CALENDAR_EVENT_SERIES_SET},
    {OLD_CAL_SERIES_SET, sizeof(old_cal_series_t), 0},
    {OLD_CAL_SERIES_REMOVED, sizeof(old_cal_series_id_t), CALENDAR_SERIES_REMOVED},
    {OLD_PEOPLE_ADDED, sizeof(old_people_text_t), 0},
    {OLD_PEOPLE_NAMED, sizeof(old_people_text_t), 0},
    {OLD_PEOPLE_EMAIL_SET, sizeof(old_people_text_t), 0},
    {OLD_PEOPLE_REMOVED, sizeof(old_people_ref_t), PEOPLE_REMOVED},
    {OLD_PEOPLE_REJECTED, sizeof(old_people_rejected_t), 0},
    {OLD_RESV_SET, sizeof(old_resv_core_t), 0},
    {OLD_RESV_CANCELLED_AT, sizeof(old_resv_cancelled_t), RESERVATIONS_CANCELLED_AT},
    {OLD_RESV_TEXT_SET, sizeof(old_resv_part_t), 0},
    {OLD_RESV_REMOVED, sizeof(old_resv_id_t), RESERVATIONS_REMOVED},
    {OLD_RESV_CHANGED_OUTSIDE, sizeof(old_resv_outside_t), 0},
    {OLD_RESV_REQUESTED, sizeof(old_resv_request_t), 0},
    {OLD_RESV_REQUEST_TEXT_SET, sizeof(old_resv_part_t), 0},
    {OLD_RESV_APPLIED, sizeof(old_resv_outcome_t), RESERVATIONS_APPLIED},
    {OLD_RESV_FAILED, sizeof(old_resv_outcome_t), RESERVATIONS_FAILED},
    {OLD_RESV_CHANGE_FORGOTTEN, sizeof(old_resv_change_id_t), RESERVATIONS_CHANGE_FORGOTTEN},
    {OLD_RESV_REJECTED, sizeof(old_resv_rejected_t), 0},
    {OLD_REQUESTS_OPENED, sizeof(old_requests_open_t), 0},
    {OLD_REQUESTS_TITLE_PART, sizeof(old_requests_part_t), 0},
    {OLD_REQUESTS_BODY_PART, sizeof(old_requests_part_t), 0},
    {OLD_REQUESTS_EDITED, sizeof(old_requests_edit_t), 0},
    {OLD_REQUESTS_STATUS_SET, sizeof(old_requests_status_t), 0},
    {OLD_REQUESTS_COMMENTED, sizeof(old_requests_comment_t), 0},
    {OLD_REQUESTS_COMMENT_PART, sizeof(old_requests_part_t), 0},
    {OLD_REQUESTS_REJECTED, sizeof(old_requests_rejected_t), 0},
    {OLD_SHIFTS_POSITION_SET, sizeof(old_shifts_position_t), STAFF_SHIFTS_POSITION_SET},
    {OLD_SHIFTS_DEFAULTS_STAGED, sizeof(old_shifts_stage_t), 0},
    {OLD_SHIFTS_DEFAULTS_SET, sizeof(old_shifts_commit_t), 0},
    {OLD_SHIFTS_ROW_SET, sizeof(old_shifts_row_set_t), STAFF_SHIFTS_ROW_SET},
    {OLD_SHIFTS_ROW_DROPPED, sizeof(old_shifts_key_t), 0},
    {OLD_SHIFTS_NOTE_SET, sizeof(old_shifts_note_t), 0},
    {OLD_SHIFTS_EVENT_FROZEN, sizeof(old_shifts_frozen_t), STAFF_SHIFTS_EVENT_FROZEN},
    {OLD_SHIFTS_REJECTED, sizeof(old_shifts_rejected_t), 0},
    {OLD_CONTRACTS_CONTRACT_SET, sizeof(old_contracts_contract_t), 0},
    {OLD_CONTRACTS_ROLE_SET, sizeof(old_contracts_role_t), STAFF_CONTRACTS_ROLE_SET},
    {OLD_CONTRACTS_APPROVED, sizeof(old_contracts_approval_t), 0},
    {OLD_CONTRACTS_REJECTED, sizeof(old_contracts_rejected_t), 0},
    {OLD_CONTRACTS_PLANNED_SET, sizeof(old_contracts_planned_t), 0},
};

_Static_assert(sizeof ROWS / sizeof ROWS[0] == 46, "9 calendar, 5 people, 11 reservations, 8 feedback and 13 staff kinds");
_Static_assert(sizeof(old_cal_event_core_t) == sizeof(calendar_event_set), "an event fact keeps its layout");
_Static_assert(sizeof(old_cal_event_id_t) == sizeof(calendar_drop_event), "a removal keeps its layout");
_Static_assert(sizeof(old_cal_rejected_t) == sizeof(calendar_rejected), "a calendar rejection keeps its layout");
_Static_assert(sizeof(old_cal_event_series_t) == sizeof(calendar_put_event_series), "an event series keeps its layout");
_Static_assert(sizeof(old_cal_series_id_t) == sizeof(calendar_drop_series), "a series removal keeps its layout");
_Static_assert(sizeof(old_people_ref_t) == sizeof(people_removed), "a person removal keeps its layout");
_Static_assert(sizeof(old_resv_cancelled_t) == sizeof(reservations_cancelled), "a cancellation keeps its layout");
_Static_assert(sizeof(old_resv_id_t) == sizeof(reservations_removal), "a reservation removal keeps its layout");
_Static_assert(sizeof(old_resv_outcome_t) == sizeof(reservations_outcome), "an outcome keeps its layout");
_Static_assert(sizeof(old_resv_change_id_t) == sizeof(reservations_forgotten), "a forgotten change keeps its layout");
_Static_assert(sizeof(old_shifts_position_t) == sizeof(staff_position), "a position keeps its layout");
_Static_assert(sizeof(old_shifts_row_set_t) == sizeof(staff_shift_row), "a shift row keeps its layout");
_Static_assert(sizeof(old_shifts_frozen_t) == sizeof(staff_frozen), "a frozen event keeps its layout");
_Static_assert(sizeof(old_contracts_role_t) == sizeof(staff_role), "a role keeps its layout");

const venue_convert_row *venue_convert_row_of(uint16_t type) {
    for (size_t index = 0; index < sizeof ROWS / sizeof ROWS[0]; index++) {
        if (ROWS[index].old_type == type) return &ROWS[index];
    }
    return NULL;
}

bool venue_convert_claims(uint16_t type) {
    return venue_convert_row_of(type) != NULL;
}

void venue_convert_reset(venue_convert *venue) {
    if (venue != NULL) memset(venue, 0, sizeof *venue);
}

static convert_rc dispatch(venue_convert *venue, const convert_old *record, convert *frame) {
    uint16_t family = (uint16_t)(record->type & VENUE_CONVERT_FAMILY_MASK);
    if (family == VENUE_CONVERT_CALENDAR) return venue_convert_calendar(venue, record, frame);
    if (family == VENUE_CONVERT_PEOPLE) return venue_convert_people(venue, record, frame);
    if (family == VENUE_CONVERT_FEEDBACK) return venue_convert_feedback(venue, record, frame);
    if (family == VENUE_CONVERT_STAFF) return venue_convert_staff(venue, record, frame);
    return venue_convert_reservations(venue, record, frame);
}

static convert_rc map_record(void *context, const convert_old *record, convert *frame) {
    venue_convert *venue = context;
    const venue_convert_row *row = venue_convert_row_of(record->type);
    convert_rc result = CONVERT_OK;
    if (row == NULL || record->version != VENUE_CONVERT_OLD_VERSION) return CONVERT_UNMAPPED;
    if (!venue_convert_zero(record->payload + row->old_bytes, CONVERT_OLD_PAYLOAD_BYTES - row->old_bytes)) {
        return CONVERT_MAPPING;
    }
    if (!venue_convert_keeps(venue, record)) result = venue_convert_flush(venue, frame);
    if (result != CONVERT_OK) return result;
    if (row->copy_kind == 0) return dispatch(venue, record, frame);
    memcpy(venue->payload, record->payload, row->old_bytes);
    return venue_convert_rules(venue, frame, row->copy_kind, row->old_bytes);
}

static convert_rc map_flush(void *context, convert *frame) {
    return venue_convert_flush(context, frame);
}

convert_mapping venue_convert_mapping(venue_convert *venue) {
    convert_mapping mapping = {venue_convert_claims, map_record, map_flush, NULL, venue};
    return mapping;
}
