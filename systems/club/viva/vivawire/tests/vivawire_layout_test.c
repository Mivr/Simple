#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/viva/vivawire/vivawire.h"

static void t_argument_and_done_bytes_fill_the_root_payloads(ctest_t *t) {
    CHECK_EQ_U64(t, sizeof(viva_arg_t), CLUB_NET_ARG_BYTES);
    CHECK_EQ_U64(t, offsetof(viva_arg_t, from_utc), 8);
    CHECK_EQ_U64(t, offsetof(viva_arg_t, to_utc), 16);
    CHECK_EQ_U64(t, offsetof(viva_arg_t, mark_utc), 24);
    CHECK_EQ_U64(t, offsetof(viva_arg_t, pass_to_utc), 32);
    CHECK_EQ_U64(t, offsetof(viva_arg_t, wallet), 40);
    CHECK_EQ_U64(t, offsetof(viva_arg_t, page), 48);
    CHECK_EQ_U64(t, offsetof(viva_arg_t, flags), 52);
    CHECK_EQ_U64(t, sizeof(viva_done_t), CLUB_NET_DONE_ARG_BYTES);
    CHECK_EQ_U64(t, offsetof(viva_done_t, from_utc), 8);
    CHECK_EQ_U64(t, offsetof(viva_done_t, to_utc), 16);
    CHECK_EQ_U64(t, offsetof(viva_done_t, rows), 24);
    CHECK_EQ_U64(t, offsetof(viva_done_t, put), 28);
    CHECK_EQ_U64(t, offsetof(viva_done_t, skipped), 32);
    CHECK_EQ_U64(t, offsetof(viva_done_t, error_code), 36);
    CHECK_EQ_U64(t, offsetof(viva_done_t, answer), 40);
    CHECK_EQ_U64(t, offsetof(viva_done_t, flags), 41);
}

static void t_signal_payloads_have_their_pinned_sizes(ctest_t *t) {
    CHECK_EQ_U64(t, sizeof(viva_started_t), 64);
    CHECK_EQ_U64(t, offsetof(viva_started_t, op), 4);
    CHECK_EQ_U64(t, offsetof(viva_started_t, arg), 8);
    CHECK_EQ_U64(t, sizeof(viva_ended_t), 72);
    CHECK_EQ_U64(t, offsetof(viva_ended_t, note), 6);
    CHECK_EQ_U64(t, offsetof(viva_ended_t, outcome), 7);
    CHECK_EQ_U64(t, offsetof(viva_ended_t, http_status), offsetof(club_net_done_t, http_status));
    CHECK_EQ_U64(t, offsetof(viva_ended_t, retry_after_s), offsetof(club_net_done_t, retry_after_s));
    CHECK_EQ_U64(t, offsetof(viva_ended_t, commands), 12);
    CHECK_EQ_U64(t, offsetof(viva_ended_t, now_utc), 16);
    CHECK_EQ_U64(t, offsetof(viva_ended_t, done), 24);
    CHECK_EQ_U64(t, sizeof(viva_sync_requested_t), 8);
}

static void t_session_has_its_pinned_layout(ctest_t *t) {
    CHECK_EQ_U64(t, sizeof(viva_session_t), 4192);
    CHECK_EQ_U64(t, offsetof(viva_session_t, window_from_utc), 8);
    CHECK_EQ_U64(t, offsetof(viva_session_t, window_to_utc), 16);
    CHECK_EQ_U64(t, offsetof(viva_session_t, terminals), 24);
    CHECK_EQ_U64(t, offsetof(viva_session_t, token_len), 88);
    CHECK_EQ_U64(t, offsetof(viva_session_t, n_terminals), 90);
    CHECK_EQ_U64(t, offsetof(viva_session_t, token_state), 91);
    CHECK_EQ_U64(t, offsetof(viva_session_t, sent), 92);
    CHECK_EQ_U64(t, offsetof(viva_session_t, token), 96);
}

static void t_the_type_table_passes_the_event_check(ctest_t *t) {
    CHECK_EQ_U64(t, viva_n_types, 3);
    CHECK(t, ev_table_check(viva_types, viva_n_types));
}

static void t_three_ephemeral_signals_with_their_ids_and_sizes(ctest_t *t) {
    static const uint16_t ids[] = {0x0D80, 0x0D81, 0x0D82};
    static const uint16_t sizes[] = {64, 72, 8};
    static const char *const names[] = {"viva.started", "viva.ended", "viva.sync_requested"};
    size_t index;
    CHECK_EQ_U64(t, VIVA_STARTED, 0x0D80);
    CHECK_EQ_U64(t, VIVA_ENDED, 0x0D81);
    CHECK_EQ_U64(t, VIVA_SYNC_REQUESTED, 0x0D82);
    for (index = 0; index < 3; index++) {
        CHECK_EQ_U64(t, viva_types[index].id, ids[index]);
        CHECK_EQ_U64(t, viva_types[index].ver, VIVA_TYPE_VERSION);
        CHECK_EQ_U64(t, viva_types[index].cls, EV_EPHEMERAL);
        CHECK_EQ_U64(t, viva_types[index].rank, 0);
        CHECK_EQ_U64(t, viva_types[index].payload, sizes[index]);
        CHECK_EQ_STR(t, viva_types[index].name, names[index]);
    }
}

static void t_type_lookup_names_rows_and_misses_unknown_ids(ctest_t *t) {
    CHECK_EQ_STR(t, viva_type(VIVA_STARTED)->name, "viva.started");
    CHECK_EQ_STR(t, viva_type(VIVA_SYNC_REQUESTED)->name, "viva.sync_requested");
    CHECK(t, viva_type(0) == NULL);
    CHECK(t, viva_type(0x0D83) == NULL);
    CHECK(t, viva_type(CARDPAY_PUT_SALE) == NULL);
}

static void t_the_hosts_are_the_three_vendor_production_hosts(ctest_t *t) {
    CHECK_EQ_STR(t, viva_host_classic, "www.vivapayments.com");
    CHECK_EQ_STR(t, viva_host_accounts, "accounts.vivapayments.com");
    CHECK_EQ_STR(t, viva_host_api, "api.vivapayments.com");
}

static void t_the_commands_parse_issues_are_bank_commands(ctest_t *t) {
    CHECK_EQ_U64(t, CARDPAY_PUT_SALE, 0x0C00);
    CHECK_EQ_U64(t, CARDPAY_PUT_TAKEN_UP_TO, 0x0C01);
    CHECK_EQ_U64(t, WALLET_PUT_BALANCE, 0x0C08);
    CHECK_EQ_U64(t, WALLET_PUT_BENEFICIARY, 0x0C09);
    CHECK_EQ_U64(t, WALLET_PUT_BENEFICIARY_NAME, 0x0C0A);
    CHECK_EQ_U64(t, WALLET_PUT_TXN, 0x0C0B);
}

CTEST_SUITE("vivawire_layout",
            {"argument_and_done_bytes_fill_the_root_payloads", t_argument_and_done_bytes_fill_the_root_payloads},
            {"signal_payloads_have_their_pinned_sizes", t_signal_payloads_have_their_pinned_sizes},
            {"session_has_its_pinned_layout", t_session_has_its_pinned_layout},
            {"the_type_table_passes_the_event_check", t_the_type_table_passes_the_event_check},
            {"three_ephemeral_signals_with_their_ids_and_sizes", t_three_ephemeral_signals_with_their_ids_and_sizes},
            {"type_lookup_names_rows_and_misses_unknown_ids", t_type_lookup_names_rows_and_misses_unknown_ids},
            {"the_hosts_are_the_three_vendor_production_hosts", t_the_hosts_are_the_three_vendor_production_hosts},
            {"the_commands_parse_issues_are_bank_commands", t_the_commands_parse_issues_are_bank_commands})
