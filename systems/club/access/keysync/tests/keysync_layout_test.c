#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/access/keysync/keysync.h"
#include "systems/club/access/keywire/keywire.h"

static void t_command_and_signal_payloads_have_their_pinned_layout(ctest_t *t) {
    CHECK_EQ_U64(t, sizeof(keysync_wanted_t), 16);
    CHECK_EQ_U64(t, offsetof(keysync_wanted_t, now_utc), 0);
    CHECK_EQ_U64(t, offsetof(keysync_wanted_t, reason), 8);
    CHECK_EQ_U64(t, sizeof(keysync_asked_t), 8);
    CHECK_EQ_U64(t, offsetof(keysync_asked_t, reason), 0);
    CHECK_EQ_U64(t, sizeof(keysync_started_t), 16);
    CHECK_EQ_U64(t, offsetof(keysync_started_t, call), 0);
    CHECK_EQ_U64(t, offsetof(keysync_started_t, reason), 4);
    CHECK_EQ_U64(t, offsetof(keysync_started_t, started_utc), 8);
}

static void t_ended_payload_has_its_pinned_layout(ctest_t *t) {
    CHECK_EQ_U64(t, sizeof(keysync_ended_t), 24);
    CHECK_EQ_U64(t, offsetof(keysync_ended_t, call), 0);
    CHECK_EQ_U64(t, offsetof(keysync_ended_t, outcome), 4);
    CHECK_EQ_U64(t, offsetof(keysync_ended_t, n_keys), 5);
    CHECK_EQ_U64(t, offsetof(keysync_ended_t, n_skipped), 6);
    CHECK_EQ_U64(t, offsetof(keysync_ended_t, n_dropped), 7);
    CHECK_EQ_U64(t, offsetof(keysync_ended_t, http_status), 8);
    CHECK_EQ_U64(t, offsetof(keysync_ended_t, doc_rc), 10);
    CHECK_EQ_U64(t, offsetof(keysync_ended_t, retry_after_s), 12);
    CHECK_EQ_U64(t, offsetof(keysync_ended_t, ended_utc), 16);
}

static void t_slice_is_56_bytes_with_its_pinned_layout(ctest_t *t) {
    CHECK_EQ_U64(t, sizeof(keysync_slice_t), 56);
    CHECK_EQ_U64(t, offsetof(keysync_slice_t, last_call), 0);
    CHECK_EQ_U64(t, offsetof(keysync_slice_t, in_flight), 4);
    CHECK_EQ_U64(t, offsetof(keysync_slice_t, started_utc), 8);
    CHECK_EQ_U64(t, offsetof(keysync_slice_t, last_ok_utc), 16);
    CHECK_EQ_U64(t, offsetof(keysync_slice_t, last_failure_utc), 24);
    CHECK_EQ_U64(t, offsetof(keysync_slice_t, fetches), 32);
    CHECK_EQ_U64(t, offsetof(keysync_slice_t, failed_fetches), 36);
    CHECK_EQ_U64(t, offsetof(keysync_slice_t, last_http_status), 40);
    CHECK_EQ_U64(t, offsetof(keysync_slice_t, last_outcome), 42);
    CHECK_EQ_U64(t, offsetof(keysync_slice_t, failures), 43);
    CHECK_EQ_U64(t, offsetof(keysync_slice_t, asked), 44);
    CHECK_EQ_U64(t, offsetof(keysync_slice_t, reason), 45);
    CHECK_EQ_U64(t, offsetof(keysync_slice_t, n_keys), 46);
    CHECK_EQ_U64(t, offsetof(keysync_slice_t, n_skipped), 47);
    CHECK_EQ_U64(t, offsetof(keysync_slice_t, retry_after_s), 48);
}

static void check_row(ctest_t *t, uint16_t id, uint16_t payload, const char *name) {
    const ev_type_t *row = keysync_type(id);
    CHECK(t, row != NULL);
    if (row == NULL) {
        return;
    }
    CHECK_EQ_U64(t, row->id, id);
    CHECK_EQ_U64(t, row->ver, KEYSYNC_TYPE_VERSION);
    CHECK_EQ_U64(t, row->cls, EV_EPHEMERAL);
    CHECK_EQ_U64(t, row->payload, payload);
    CHECK_EQ_STR(t, row->name, name);
}

static void t_every_type_is_ephemeral_with_its_id_and_name(ctest_t *t) {
    check_row(t, 0x0A00, sizeof(keysync_wanted_t), "access.keys_wanted");
    check_row(t, 0x0A80, sizeof(keysync_asked_t), "access.fetch_asked");
    check_row(t, 0x0A81, sizeof(keysync_started_t), "access.fetch_started");
    check_row(t, 0x0A82, sizeof(keysync_ended_t), "access.fetch_ended");
}

static void t_ids_outside_the_module_have_no_row(ctest_t *t) {
    CHECK(t, keysync_type(0x0A01) == NULL);
    CHECK(t, keysync_type(0x0A40) == NULL);
    CHECK(t, keysync_type(0x0A83) == NULL);
    CHECK(t, keysync_type(CLUB_TICK) == NULL);
    CHECK(t, keysync_type(0) == NULL);
}

static void t_module_has_one_fold_and_one_sync_reactor(ctest_t *t) {
    const club_reactor_t *r = &keysync_module.reactors[0];
    CHECK_EQ_STR(t, keysync_module.name, "access");
    CHECK_EQ_U64(t, keysync_module.n_types, 4);
    CHECK_EQ_U64(t, keysync_module.n_folds, 1);
    CHECK_EQ_U64(t, keysync_module.folds[0].slice, CLUB_SLICE_ACCESS);
    CHECK_EQ_U64(t, keysync_module.folds[0].bytes, 56);
    CHECK_EQ_U64(t, keysync_module.folds[0].n_in, 3);
    CHECK_EQ_U64(t, keysync_module.n_reactors, 1);
    CHECK_EQ_U64(t, r->max_emit, 2);
    CHECK_EQ_U64(t, r->rank, CLUB_RANK_SYNC);
    CHECK_EQ_U64(t, r->n_reads, 1);
    CHECK_EQ_U64(t, r->reads[0], CLUB_SLICE_ACCESS);
    CHECK_EQ_U64(t, r->n_in, 4);
    CHECK_EQ_U64(t, r->n_emits, 4);
}

static void t_adapter_names_keywire_and_the_status_function(ctest_t *t) {
    CHECK_EQ_STR(t, access_adapter.name, "access");
    CHECK_EQ_U64(t, access_adapter.id, CLUB_ADAPTER_ACCESS);
    CHECK_EQ_U64(t, access_adapter.id, 3);
    CHECK_EQ_U64(t, access_adapter.sync_slice, CLUB_SLICE_ACCESS);
    CHECK_EQ_U64(t, access_adapter.session_bytes, 2640);
    CHECK(t, access_adapter.build == keywire_build);
    CHECK(t, access_adapter.parse == keywire_parse);
    CHECK(t, access_adapter.status == keysync_status);
}

CTEST_SUITE("keysync_layout",
            {"command_and_signal_payloads_have_their_pinned_layout",
             t_command_and_signal_payloads_have_their_pinned_layout},
            {"ended_payload_has_its_pinned_layout", t_ended_payload_has_its_pinned_layout},
            {"slice_is_56_bytes_with_its_pinned_layout", t_slice_is_56_bytes_with_its_pinned_layout},
            {"every_type_is_ephemeral_with_its_id_and_name", t_every_type_is_ephemeral_with_its_id_and_name},
            {"ids_outside_the_module_have_no_row", t_ids_outside_the_module_have_no_row},
            {"module_has_one_fold_and_one_sync_reactor", t_module_has_one_fold_and_one_sync_reactor},
            {"adapter_names_keywire_and_the_status_function", t_adapter_names_keywire_and_the_status_function})
