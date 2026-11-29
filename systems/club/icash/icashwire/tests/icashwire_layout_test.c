#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/icash/icashwire/icashwire.h"

static void t_argument_and_done_bytes_fill_the_root_payloads(ctest_t *t) {
    CHECK_EQ_U64(t, sizeof(icash_arg_t), 56);
    CHECK_EQ_U64(t, offsetof(icash_arg_t, from_utc), 8);
    CHECK_EQ_U64(t, offsetof(icash_arg_t, mark_utc), 16);
    CHECK_EQ_U64(t, offsetof(icash_arg_t, offset), 24);
    CHECK_EQ_U64(t, offsetof(icash_arg_t, prev_id), 28);
    CHECK_EQ_U64(t, offsetof(icash_arg_t, count), 32);
    CHECK_EQ_U64(t, offsetof(icash_arg_t, id), 36);
    CHECK_EQ_U64(t, offsetof(icash_arg_t, rev), 40);
    CHECK_EQ_U64(t, offsetof(icash_arg_t, flags), 44);
    CHECK_EQ_U64(t, sizeof(icash_done_t), CLUB_NET_DONE_ARG_BYTES);
    CHECK_EQ_U64(t, offsetof(icash_done_t, rows), 8);
    CHECK_EQ_U64(t, offsetof(icash_done_t, skipped), 24);
    CHECK_EQ_U64(t, offsetof(icash_done_t, pos_id), 28);
    CHECK_EQ_U64(t, offsetof(icash_done_t, answer), 32);
    CHECK_EQ_U64(t, offsetof(icash_done_t, status), 34);
}

static void t_signal_payloads_have_their_pinned_sizes(ctest_t *t) {
    CHECK_EQ_U64(t, sizeof(icash_listed_t), 72);
    CHECK_EQ_U64(t, offsetof(icash_listed_t, prev_id), 4);
    CHECK_EQ_U64(t, offsetof(icash_listed_t, ids), 8);
    CHECK_EQ_U64(t, sizeof(icash_started_t), 64);
    CHECK_EQ_U64(t, offsetof(icash_started_t, arg), 8);
    CHECK_EQ_U64(t, sizeof(icash_ended_t), 72);
    CHECK_EQ_U64(t, offsetof(icash_ended_t, http_status), 8);
    CHECK_EQ_U64(t, offsetof(icash_ended_t, retry_after_s), 10);
    CHECK_EQ_U64(t, offsetof(icash_ended_t, commands), 12);
    CHECK_EQ_U64(t, offsetof(icash_ended_t, done), 24);
    CHECK_EQ_U64(t, sizeof(icash_queued_t), 72);
    CHECK_EQ_U64(t, sizeof(icash_counts_t), 8);
    CHECK_EQ_U64(t, sizeof(icash_sync_requested_t), 8);
    CHECK_EQ_U64(t, sizeof(icash_rejected_t), 8);
}

static void t_session_and_map_have_their_pinned_layout(ctest_t *t) {
    CHECK_EQ_U64(t, sizeof(icash_map_t), 224);
    CHECK_EQ_U64(t, offsetof(icash_map_t, bar), 32);
    CHECK_EQ_U64(t, offsetof(icash_map_t, tip), 128);
    CHECK_EQ_U64(t, offsetof(icash_map_t, tip_len), 208);
    CHECK_EQ_U64(t, offsetof(icash_map_t, n_tip), 216);
    CHECK_EQ_U64(t, sizeof(icash_session_t), 304);
    CHECK_EQ_U64(t, offsetof(icash_session_t, state), 8);
    CHECK_EQ_U64(t, offsetof(icash_session_t, ses), 16);
    CHECK_EQ_U64(t, offsetof(icash_session_t, map), 80);
}

static void t_the_type_table_passes_the_event_check(ctest_t *t) {
    CHECK_EQ_U64(t, icash_n_types, 7);
    CHECK(t, ev_table_check(icash_types, icash_n_types));
}

static void t_one_command_and_six_signals_all_ephemeral(ctest_t *t) {
    static const uint16_t ids[] = {0x0800, 0x0880, 0x0881, 0x0882, 0x0883, 0x0884, 0x0885};
    static const uint16_t bytes[] = {72, 64, 72, 72, 8, 8, 8};
    size_t index;
    for (index = 0; index < sizeof ids / sizeof ids[0]; index++) {
        const ev_type_t *row = icash_type(ids[index]);
        CHECK(t, row != NULL);
        if (row == NULL) continue;
        CHECK_EQ_U64(t, row->cls, EV_EPHEMERAL);
        CHECK_EQ_U64(t, row->ver, ICASH_TYPE_VERSION);
        CHECK_EQ_U64(t, row->rank, 0);
        CHECK_EQ_U64(t, row->payload, bytes[index]);
    }
    CHECK_EQ_U64(t, ICASH_LISTED, 0x0800);
    CHECK_EQ_U64(t, ICASH_REJECTED, 0x0885);
}

static void t_type_lookup_names_rows_and_misses_unknown_ids(ctest_t *t) {
    CHECK_EQ_STR(t, icash_type(ICASH_LISTED)->name, "icash.listed");
    CHECK_EQ_STR(t, icash_type(ICASH_SYNC_REQUESTED)->name, "icash.sync_requested");
    CHECK(t, icash_type(0) == NULL);
    CHECK(t, icash_type(0x0886) == NULL);
    CHECK(t, icash_type(0x0700) == NULL);
}

static void t_the_host_is_the_vendor_production_host(ctest_t *t) {
    CHECK_EQ_STR(t, icash_host, "v5.icash.bg");
}

CTEST_SUITE("icashwire_layout", {"argument_and_done_bytes_fill_the_root_payloads", t_argument_and_done_bytes_fill_the_root_payloads},
            {"signal_payloads_have_their_pinned_sizes", t_signal_payloads_have_their_pinned_sizes},
            {"session_and_map_have_their_pinned_layout", t_session_and_map_have_their_pinned_layout},
            {"the_type_table_passes_the_event_check", t_the_type_table_passes_the_event_check},
            {"one_command_and_six_signals_all_ephemeral", t_one_command_and_six_signals_all_ephemeral},
            {"type_lookup_names_rows_and_misses_unknown_ids", t_type_lookup_names_rows_and_misses_unknown_ids},
            {"the_host_is_the_vendor_production_host", t_the_host_is_the_vendor_production_host})
