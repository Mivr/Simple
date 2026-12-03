#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/textparts/textparts.h"
#include "systems/club/calendar/cal/cal.h"
#include "systems/club/people/people/people.h"
#include "systems/club/reservations/resv/resv.h"
#include "tools/convert/venue/old/old_calendar.h"
#include "tools/convert/venue/old/old_people.h"
#include "tools/convert/venue/old/old_reservations.h"

static void calendar_kinds(ctest_t *test) {
    CHECK_EQ_U64(test, OLD_CAL_EVENT_SET, CAL_EVENT_SET);
    CHECK_EQ_U64(test, OLD_CAL_EVENT_NAMED, CAL_EVENT_NAMED);
    CHECK_EQ_U64(test, OLD_CAL_EVENT_SLUGGED, CAL_EVENT_SLUGGED);
    CHECK_EQ_U64(test, OLD_CAL_BRAND_SET, CAL_BRAND_SET);
    CHECK_EQ_U64(test, OLD_CAL_EVENT_REMOVED, CAL_EVENT_REMOVED);
    CHECK_EQ_U64(test, OLD_CAL_REJECTED, CAL_REJECTED);
    CHECK_EQ_U64(test, OLD_CAL_EVENT_SERIES_SET, CAL_EVENT_SERIES_SET);
    CHECK_EQ_U64(test, OLD_CAL_SERIES_SET, CAL_SERIES_SET);
    CHECK_EQ_U64(test, OLD_CAL_SERIES_REMOVED, CAL_SERIES_REMOVED);
    CHECK_EQ_U64(test, OLD_CAL_TEXT, CAL_TEXT);
}

static void calendar_structs(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(old_cal_event_core_t), sizeof(cal_event_core_t));
    CHECK_EQ_U64(test, offsetof(old_cal_event_core_t, start_utc), offsetof(cal_event_core_t, start_utc));
    CHECK_EQ_U64(test, offsetof(old_cal_event_core_t, end_utc), offsetof(cal_event_core_t, end_utc));
    CHECK_EQ_U64(test, offsetof(old_cal_event_core_t, brand), offsetof(cal_event_core_t, brand));
    CHECK_EQ_U64(test, offsetof(old_cal_event_core_t, extra_brands), offsetof(cal_event_core_t, extra_brands));
    CHECK_EQ_U64(test, offsetof(old_cal_event_core_t, status), offsetof(cal_event_core_t, status));
    CHECK_EQ_U64(test, offsetof(old_cal_event_core_t, kind), offsetof(cal_event_core_t, kind));
    CHECK_EQ_U64(test, offsetof(old_cal_event_core_t, flags), offsetof(cal_event_core_t, flags));
    CHECK_EQ_U64(test, offsetof(old_cal_event_core_t, reserved), offsetof(cal_event_core_t, reserved));
    CHECK_EQ_U64(test, sizeof(old_cal_event_text_t), sizeof(cal_event_text_t));
    CHECK_EQ_U64(test, offsetof(old_cal_event_text_t, text), offsetof(cal_event_text_t, text));
    CHECK_EQ_U64(test, sizeof(old_cal_brand_t), sizeof(cal_brand_t));
    CHECK_EQ_U64(test, offsetof(old_cal_brand_t, reserved), offsetof(cal_brand_t, reserved));
    CHECK_EQ_U64(test, offsetof(old_cal_brand_t, name), offsetof(cal_brand_t, name));
    CHECK_EQ_U64(test, offsetof(old_cal_brand_t, url_base), offsetof(cal_brand_t, url_base));
    CHECK_EQ_U64(test, sizeof(old_cal_event_id_t), sizeof(cal_event_id_t));
    CHECK_EQ_U64(test, sizeof(old_cal_rejected_t), sizeof(cal_rejected_t));
    CHECK_EQ_U64(test, offsetof(old_cal_rejected_t, reason), offsetof(cal_rejected_t, reason));
    CHECK_EQ_U64(test, sizeof(old_cal_event_series_t), sizeof(cal_event_series_t));
    CHECK_EQ_U64(test, offsetof(old_cal_event_series_t, series), offsetof(cal_event_series_t, series));
    CHECK_EQ_U64(test, sizeof(old_cal_series_t), sizeof(cal_series_t));
    CHECK_EQ_U64(test, offsetof(old_cal_series_t, name), offsetof(cal_series_t, name));
    CHECK_EQ_U64(test, sizeof(old_cal_series_id_t), sizeof(cal_series_id_t));
}

static void people_layouts(ctest_t *test) {
    CHECK_EQ_U64(test, OLD_PEOPLE_ADD, PEOPLE_ADD);
    CHECK_EQ_U64(test, OLD_PEOPLE_RENAME, PEOPLE_RENAME);
    CHECK_EQ_U64(test, OLD_PEOPLE_SET_EMAIL, PEOPLE_SET_EMAIL);
    CHECK_EQ_U64(test, OLD_PEOPLE_REMOVE, PEOPLE_REMOVE);
    CHECK_EQ_U64(test, OLD_PEOPLE_ADDED, PEOPLE_ADDED);
    CHECK_EQ_U64(test, OLD_PEOPLE_NAMED, PEOPLE_NAMED);
    CHECK_EQ_U64(test, OLD_PEOPLE_EMAIL_SET, PEOPLE_EMAIL_SET);
    CHECK_EQ_U64(test, OLD_PEOPLE_REMOVED, PEOPLE_REMOVED);
    CHECK_EQ_U64(test, OLD_PEOPLE_REJECTED, PEOPLE_REJECTED);
    CHECK_EQ_U64(test, OLD_PEOPLE_VERSION, PEOPLE_TYPE_VERSION);
    CHECK_EQ_U64(test, sizeof(old_people_text_t), sizeof(people_text_t));
    CHECK_EQ_U64(test, offsetof(old_people_text_t, reserved), offsetof(people_text_t, reserved));
    CHECK_EQ_U64(test, offsetof(old_people_text_t, text), offsetof(people_text_t, text));
    CHECK_EQ_U64(test, sizeof(old_people_ref_t), sizeof(people_ref_t));
    CHECK_EQ_U64(test, offsetof(old_people_ref_t, reserved), offsetof(people_ref_t, reserved));
    CHECK_EQ_U64(test, sizeof(old_people_rejected_t), sizeof(people_rejected_t));
    CHECK_EQ_U64(test, offsetof(old_people_rejected_t, holder), offsetof(people_rejected_t, holder));
    CHECK_EQ_U64(test, offsetof(old_people_rejected_t, command), offsetof(people_rejected_t, command));
    CHECK_EQ_U64(test, offsetof(old_people_rejected_t, reason), offsetof(people_rejected_t, reason));
    CHECK_EQ_U64(test, offsetof(old_people_rejected_t, reserved), offsetof(people_rejected_t, reserved));
}

static void reservations_kinds(ctest_t *test) {
    CHECK_EQ_U64(test, OLD_RESV_PUT, RESV_PUT);
    CHECK_EQ_U64(test, OLD_RESV_FAIL, RESV_FAIL);
    CHECK_EQ_U64(test, OLD_RESV_SET, RESV_SET);
    CHECK_EQ_U64(test, OLD_RESV_CANCELLED_AT, RESV_CANCELLED_AT);
    CHECK_EQ_U64(test, OLD_RESV_TEXT_SET, RESV_TEXT_SET);
    CHECK_EQ_U64(test, OLD_RESV_REMOVED, RESV_REMOVED);
    CHECK_EQ_U64(test, OLD_RESV_CHANGED_OUTSIDE, RESV_CHANGED_OUTSIDE);
    CHECK_EQ_U64(test, OLD_RESV_REQUESTED, RESV_REQUESTED);
    CHECK_EQ_U64(test, OLD_RESV_REQUEST_TEXT_SET, RESV_REQUEST_TEXT_SET);
    CHECK_EQ_U64(test, OLD_RESV_APPLIED, RESV_APPLIED);
    CHECK_EQ_U64(test, OLD_RESV_FAILED, RESV_FAILED);
    CHECK_EQ_U64(test, OLD_RESV_CHANGE_FORGOTTEN, RESV_CHANGE_FORGOTTEN);
    CHECK_EQ_U64(test, OLD_RESV_REJECTED, RESV_REJECTED);
}

static void reservations_core(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(old_resv_core_t), sizeof(resv_core_t));
    CHECK_EQ_U64(test, offsetof(old_resv_core_t, event), offsetof(resv_core_t, event));
    CHECK_EQ_U64(test, offsetof(old_resv_core_t, table), offsetof(resv_core_t, table));
    CHECK_EQ_U64(test, offsetof(old_resv_core_t, created_utc), offsetof(resv_core_t, created_utc));
    CHECK_EQ_U64(test, offsetof(old_resv_core_t, updated_utc), offsetof(resv_core_t, updated_utc));
    CHECK_EQ_U64(test, offsetof(old_resv_core_t, arrival_min), offsetof(resv_core_t, arrival_min));
    CHECK_EQ_U64(test, offsetof(old_resv_core_t, party), offsetof(resv_core_t, party));
    CHECK_EQ_U64(test, offsetof(old_resv_core_t, status), offsetof(resv_core_t, status));
    CHECK_EQ_U64(test, offsetof(old_resv_core_t, lang), offsetof(resv_core_t, lang));
    CHECK_EQ_U64(test, offsetof(old_resv_core_t, texts), offsetof(resv_core_t, texts));
    CHECK_EQ_U64(test, offsetof(old_resv_core_t, reserved), offsetof(resv_core_t, reserved));
    CHECK_EQ_U64(test, sizeof(old_resv_cancelled_t), sizeof(resv_cancelled_t));
    CHECK_EQ_U64(test, offsetof(old_resv_cancelled_t, cancelled_utc), offsetof(resv_cancelled_t, cancelled_utc));
    CHECK_EQ_U64(test, sizeof(old_resv_id_t), sizeof(resv_id_t));
    CHECK_EQ_U64(test, sizeof(old_resv_outside_t), sizeof(resv_outside_t));
    CHECK_EQ_U64(test, offsetof(old_resv_outside_t, updated_utc), offsetof(resv_outside_t, updated_utc));
    CHECK_EQ_U64(test, offsetof(old_resv_outside_t, fields), offsetof(resv_outside_t, fields));
    CHECK_EQ_U64(test, offsetof(old_resv_outside_t, reserved), offsetof(resv_outside_t, reserved));
    CHECK_EQ_U64(test, sizeof(old_resv_change_id_t), sizeof(resv_change_id_t));
    CHECK_EQ_U64(test, offsetof(old_resv_change_id_t, reserved), offsetof(resv_change_id_t, reserved));
}

static void reservations_request(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(old_resv_request_t), sizeof(resv_request_t));
    CHECK_EQ_U64(test, offsetof(old_resv_request_t, event), offsetof(resv_request_t, event));
    CHECK_EQ_U64(test, offsetof(old_resv_request_t, table), offsetof(resv_request_t, table));
    CHECK_EQ_U64(test, offsetof(old_resv_request_t, at_utc), offsetof(resv_request_t, at_utc));
    CHECK_EQ_U64(test, offsetof(old_resv_request_t, person), offsetof(resv_request_t, person));
    CHECK_EQ_U64(test, offsetof(old_resv_request_t, change), offsetof(resv_request_t, change));
    CHECK_EQ_U64(test, offsetof(old_resv_request_t, arrival_min), offsetof(resv_request_t, arrival_min));
    CHECK_EQ_U64(test, offsetof(old_resv_request_t, kind), offsetof(resv_request_t, kind));
    CHECK_EQ_U64(test, offsetof(old_resv_request_t, fields), offsetof(resv_request_t, fields));
    CHECK_EQ_U64(test, offsetof(old_resv_request_t, party), offsetof(resv_request_t, party));
    CHECK_EQ_U64(test, offsetof(old_resv_request_t, texts), offsetof(resv_request_t, texts));
    CHECK_EQ_U64(test, offsetof(old_resv_request_t, lang), offsetof(resv_request_t, lang));
}

static void reservations_outcomes(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(old_resv_outcome_t), sizeof(resv_outcome_t));
    CHECK_EQ_U64(test, offsetof(old_resv_outcome_t, kind), offsetof(resv_outcome_t, kind));
    CHECK_EQ_U64(test, offsetof(old_resv_outcome_t, fields), offsetof(resv_outcome_t, fields));
    CHECK_EQ_U64(test, offsetof(old_resv_outcome_t, texts), offsetof(resv_outcome_t, texts));
    CHECK_EQ_U64(test, offsetof(old_resv_outcome_t, applies), offsetof(resv_outcome_t, applies));
    CHECK_EQ_U64(test, offsetof(old_resv_outcome_t, resv), offsetof(resv_outcome_t, resv));
    CHECK_EQ_U64(test, offsetof(old_resv_outcome_t, reason), offsetof(resv_outcome_t, reason));
    CHECK_EQ_U64(test, sizeof(old_resv_rejected_t), sizeof(resv_rejected_t));
    CHECK_EQ_U64(test, offsetof(old_resv_rejected_t, change), offsetof(resv_rejected_t, change));
    CHECK_EQ_U64(test, offsetof(old_resv_rejected_t, command), offsetof(resv_rejected_t, command));
    CHECK_EQ_U64(test, offsetof(old_resv_rejected_t, reason), offsetof(resv_rejected_t, reason));
    CHECK_EQ_U64(test, offsetof(old_resv_rejected_t, field), offsetof(resv_rejected_t, field));
    CHECK_EQ_U64(test, sizeof(old_resv_part_t), sizeof(textparts_part_t));
    CHECK_EQ_U64(test, offsetof(old_resv_part_t, field), offsetof(textparts_part_t, field));
    CHECK_EQ_U64(test, offsetof(old_resv_part_t, part), offsetof(textparts_part_t, part));
    CHECK_EQ_U64(test, offsetof(old_resv_part_t, parts), offsetof(textparts_part_t, n_parts));
    CHECK_EQ_U64(test, offsetof(old_resv_part_t, length), offsetof(textparts_part_t, len));
    CHECK_EQ_U64(test, offsetof(old_resv_part_t, text), offsetof(textparts_part_t, text));
}

static void t_vendored_layouts_equal_old_headers(ctest_t *test) {
    calendar_kinds(test);
    calendar_structs(test);
    people_layouts(test);
    reservations_kinds(test);
    reservations_core(test);
    reservations_request(test);
    reservations_outcomes(test);
}

CTEST_SUITE("venue_layout", {"vendored_layouts_equal_old_headers", t_vendored_layouts_equal_old_headers})
