#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/d1/joint/tests/d1joint.h"

enum {
    COLD_EXCHANGES = 5,
    FULL_PULL_EXCHANGES = 6,
    EDITED_TAG = 7,
    DELETED_TAG = 12,
    DELETED_EVENT_TAG = 29,
    CASCADED_ROWS = 2,
    EDITED_PARTY = 5
};

static bool cold_start(void) {
    if (!dj_open(DJ_CONFIG_FULL)) return false;
    dj_seed();
    return dj_tick(DJ_NOW) == COLD_EXCHANGES;
}

static void t_a_cold_start_fills_the_mirror_from_the_website(ctest_t *t) {
    club_sync_status_t status;
    CHECK(t, dj_open(DJ_CONFIG_FULL));
    dj_seed();
    CHECK_EQ_U64(t, dj_tick(DJ_NOW), COLD_EXCHANGES);
    CHECK_EQ_U64(t, dj_site.exchanges, COLD_EXCHANGES);
    CHECK_EQ_U64(t, dj_site.served[DJ_SQL_CHANGED], 2);
    CHECK_EQ_U64(t, dj_site.served[DJ_SQL_EVENTS], 1);
    CHECK_EQ_U64(t, dj_site.served[DJ_SQL_SERIES], 1);
    CHECK_EQ_U64(t, dj_site.served[DJ_SQL_MISSING], 1);
    CHECK_EQ_U64(t, dj_site.errors, 0);
    CHECK_EQ_U64(t, dj_row_mismatches(), 0);
    CHECK_EQ_U64(t, dj_calendar_mismatches(), 0);
    CHECK(t, d1_adapter.status(dj_sync(), &status));
    CHECK_EQ_I64(t, status.last_ok_utc, DJ_NOW);
    CHECK_EQ_U64(t, status.skipped_records, 0);
    CHECK_EQ_U64(t, status.in_flight, 0);
    CHECK(t, dj_quiet());
}

static void t_a_second_full_pull_changes_nothing_and_appends_no_fact(ctest_t *t) {
    size_t facts;
    CHECK(t, cold_start());
    facts = dj_facts();
    dj_sync_now();
    CHECK_EQ_U64(t, dj_tick(DJ_NOW + 60), FULL_PULL_EXCHANGES);
    CHECK_EQ_U64(t, dj_site.served[DJ_SQL_ALL], 2);
    CHECK_EQ_U64(t, dj_site.served[DJ_SQL_MISSING], 2);
    CHECK_EQ_U64(t, dj_site.errors, 0);
    CHECK_EQ_U64(t, dj_facts(), facts);
    CHECK_EQ_U64(t, dj_row_mismatches(), 0);
    CHECK_EQ_U64(t, dj_calendar_mismatches(), 0);
    CHECK(t, dj_quiet());
}

static void t_an_outside_edit_is_picked_up_by_the_next_change_pull(ctest_t *t) {
    dj_row_t *row;
    size_t facts;
    CHECK(t, cold_start());
    row = dj_row_of(EDITED_TAG);
    CHECK(t, row != NULL);
    row->party = EDITED_PARTY;
    memcpy(row->table, "T88", 4);
    memcpy(row->text[RESV_TEXT_NOTES - 1], "Промяна от сайта", sizeof "Промяна от сайта");
    row->updated_ms = (int64_t)(DJ_NOW + 100) * 1000 + 450;
    row->updated_precise = true;
    facts = dj_facts();
    CHECK_EQ_U64(t, dj_tick(DJ_NOW + 120), 1);
    CHECK(t, dj_facts() > facts);
    CHECK_EQ_U64(t, dj_row_mismatches(), 0);
    CHECK_EQ_U64(t, dj_site.exchanges, COLD_EXCHANGES + 1);
    CHECK(t, dj_quiet());
}

static void cascade(uint8_t event_tag) {
    dj_event_t *event = dj_event_of(event_tag);
    event->gone = true;
    for (size_t index = 0; index < dj_site.n_rows; index++) {
        if (memcmp(dj_site.rows[index].event, event->ident, 16) == 0) dj_site.rows[index].gone = true;
    }
}

static void t_an_outside_deletion_is_picked_up_by_the_reconcile(ctest_t *t) {
    resv_counts_t counts;
    CHECK(t, cold_start());
    dj_row_of(DELETED_TAG)->gone = true;
    cascade(DELETED_EVENT_TAG);
    CHECK_EQ_U64(t, dj_live_rows(), DJ_RESERVATIONS - 1 - CASCADED_ROWS);
    dj_sync_now();
    CHECK_EQ_U64(t, dj_tick(DJ_NOW + 60), FULL_PULL_EXCHANGES);
    resv_counts(dj_resv(), &counts);
    CHECK_EQ_U64(t, counts.records, DJ_RESERVATIONS - 1 - CASCADED_ROWS);
    CHECK_EQ_U64(t, dj_row_mismatches(), 0);
    CHECK_EQ_U64(t, dj_calendar_mismatches(), 0);
    CHECK_EQ_U64(t, dj_site.exchanges, COLD_EXCHANGES + FULL_PULL_EXCHANGES);
    CHECK(t, dj_quiet());
}

static void t_a_quiet_hour_keeps_to_the_cadence(ctest_t *t) {
    CHECK(t, cold_start());
    CHECK_EQ_U64(t, dj_ticks(DJ_NOW + 1, DJ_NOW + 3601, 1), 75);
    CHECK_EQ_U64(t, dj_site.served[DJ_SQL_CHANGED], 2 + 60);
    CHECK_EQ_U64(t, dj_site.served[DJ_SQL_EVENTS], 1 + 6);
    CHECK_EQ_U64(t, dj_site.served[DJ_SQL_SERIES], 1 + 6);
    CHECK_EQ_U64(t, dj_site.served[DJ_SQL_ALL], 2);
    CHECK_EQ_U64(t, dj_site.served[DJ_SQL_MISSING], 2);
    CHECK_EQ_U64(t, dj_row_mismatches(), 0);
    CHECK(t, dj_quiet());
}

CTEST_SUITE("d1joint_pull",
            {"a_cold_start_fills_the_mirror_from_the_website", t_a_cold_start_fills_the_mirror_from_the_website},
            {"a_second_full_pull_changes_nothing_and_appends_no_fact",
             t_a_second_full_pull_changes_nothing_and_appends_no_fact},
            {"an_outside_edit_is_picked_up_by_the_next_change_pull",
             t_an_outside_edit_is_picked_up_by_the_next_change_pull},
            {"an_outside_deletion_is_picked_up_by_the_reconcile", t_an_outside_deletion_is_picked_up_by_the_reconcile},
            {"a_quiet_hour_keeps_to_the_cadence", t_a_quiet_hour_keeps_to_the_cadence})
