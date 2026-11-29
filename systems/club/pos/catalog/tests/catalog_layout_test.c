#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/pos/catalog/tests/posfx.h"

static void t_command_payloads_have_fixed_sizes_and_offsets(ctest_t *t) {
    CHECK_EQ_U64(t, sizeof(pos_put_item_t), 64);
    CHECK_EQ_U64(t, offsetof(pos_put_item_t, prev_pos_id), 4);
    CHECK_EQ_U64(t, offsetof(pos_put_item_t, price_cents), 8);
    CHECK_EQ_U64(t, offsetof(pos_put_item_t, tax_group), 12);
    CHECK_EQ_U64(t, offsetof(pos_put_item_t, unit), 16);
    CHECK_EQ_U64(t, offsetof(pos_put_item_t, groups), 20);
    CHECK_EQ_U64(t, offsetof(pos_put_item_t, n_groups), 36);
    CHECK_EQ_U64(t, offsetof(pos_put_item_t, status), 37);
    CHECK_EQ_U64(t, offsetof(pos_put_item_t, forbid), 38);
    CHECK_EQ_U64(t, offsetof(pos_put_item_t, flags), 39);
    CHECK_EQ_U64(t, offsetof(pos_put_item_t, inv), 40);
    CHECK_EQ_U64(t, offsetof(pos_put_item_t, reserved), 60);
    CHECK_EQ_U64(t, sizeof(pos_put_name_t), 64);
    CHECK_EQ_U64(t, offsetof(pos_put_name_t, flags), 4);
    CHECK_EQ_U64(t, offsetof(pos_put_name_t, reserved), 5);
    CHECK_EQ_U64(t, offsetof(pos_put_name_t, name), 8);
    CHECK_EQ_U64(t, sizeof(pos_group_t), 64);
    CHECK_EQ_U64(t, offsetof(pos_group_t, flags), 4);
    CHECK_EQ_U64(t, offsetof(pos_group_t, name), 8);
    CHECK_EQ_U64(t, sizeof(pos_pull_complete_t), 8);
    CHECK_EQ_U64(t, offsetof(pos_pull_complete_t, count), 4);
    CHECK_EQ_U64(t, sizeof(pos_change_done_t), 16);
    CHECK_EQ_U64(t, offsetof(pos_change_done_t, rev), 4);
    CHECK_EQ_U64(t, offsetof(pos_change_done_t, pos_id), 8);
    CHECK_EQ_U64(t, offsetof(pos_change_done_t, reserved), 12);
    CHECK_EQ_U64(t, sizeof(pos_failure_t), 72);
    CHECK_EQ_U64(t, offsetof(pos_failure_t, rev), 4);
    CHECK_EQ_U64(t, offsetof(pos_failure_t, reason), 8);
}

static void t_request_payloads_have_fixed_sizes_and_offsets(ctest_t *t) {
    CHECK_EQ_U64(t, sizeof(pos_request_add_t), 72);
    CHECK_EQ_U64(t, offsetof(pos_request_add_t, group), 4);
    CHECK_EQ_U64(t, offsetof(pos_request_add_t, tax_group), 8);
    CHECK_EQ_U64(t, offsetof(pos_request_add_t, unit), 12);
    CHECK_EQ_U64(t, offsetof(pos_request_add_t, name), 16);
    CHECK_EQ_U64(t, sizeof(pos_request_change_t), 72);
    CHECK_EQ_U64(t, offsetof(pos_request_change_t, price_cents), 4);
    CHECK_EQ_U64(t, offsetof(pos_request_change_t, group), 8);
    CHECK_EQ_U64(t, offsetof(pos_request_change_t, mask), 12);
    CHECK_EQ_U64(t, offsetof(pos_request_change_t, forbid), 13);
    CHECK_EQ_U64(t, offsetof(pos_request_change_t, reserved), 14);
    CHECK_EQ_U64(t, offsetof(pos_request_change_t, name), 16);
}

static void t_fact_payloads_have_fixed_sizes_and_offsets(ctest_t *t) {
    CHECK_EQ_U64(t, sizeof(pos_item_set_t), 64);
    CHECK_EQ_U64(t, offsetof(pos_item_set_t, pos_id), 4);
    CHECK_EQ_U64(t, offsetof(pos_item_set_t, groups), 20);
    CHECK_EQ_U64(t, offsetof(pos_item_set_t, n_groups), 36);
    CHECK_EQ_U64(t, offsetof(pos_item_set_t, inv), 40);
    CHECK_EQ_U64(t, offsetof(pos_item_set_t, reserved), 60);
    CHECK_EQ_U64(t, sizeof(pos_item_named_t), 64);
    CHECK_EQ_U64(t, offsetof(pos_item_named_t, name), 8);
    CHECK_EQ_U64(t, sizeof(pos_key_t), 8);
    CHECK_EQ_U64(t, sizeof(pos_group_id_t), 8);
    CHECK_EQ_U64(t, sizeof(pos_change_set_t), 32);
    CHECK_EQ_U64(t, offsetof(pos_change_set_t, key), 8);
    CHECK_EQ_U64(t, offsetof(pos_change_set_t, price_cents), 12);
    CHECK_EQ_U64(t, offsetof(pos_change_set_t, group), 16);
    CHECK_EQ_U64(t, offsetof(pos_change_set_t, tax_group), 20);
    CHECK_EQ_U64(t, offsetof(pos_change_set_t, unit), 24);
    CHECK_EQ_U64(t, offsetof(pos_change_set_t, kind), 28);
    CHECK_EQ_U64(t, offsetof(pos_change_set_t, mask), 29);
    CHECK_EQ_U64(t, offsetof(pos_change_set_t, forbid), 30);
    CHECK_EQ_U64(t, offsetof(pos_change_set_t, reserved), 31);
    CHECK_EQ_U64(t, sizeof(pos_change_named_t), 64);
    CHECK_EQ_U64(t, offsetof(pos_change_named_t, name), 8);
    CHECK_EQ_U64(t, sizeof(pos_change_applied_t), 24);
    CHECK_EQ_U64(t, offsetof(pos_change_applied_t, pos_id), 12);
    CHECK_EQ_U64(t, offsetof(pos_change_applied_t, outcome), 16);
    CHECK_EQ_U64(t, sizeof(pos_rejected_t), 24);
    CHECK_EQ_U64(t, offsetof(pos_rejected_t, reason), 2);
    CHECK_EQ_U64(t, offsetof(pos_rejected_t, key), 4);
    CHECK_EQ_U64(t, offsetof(pos_rejected_t, other), 8);
    CHECK_EQ_U64(t, offsetof(pos_rejected_t, change), 12);
    CHECK_EQ_U64(t, offsetof(pos_rejected_t, pos_id), 16);
    CHECK_EQ_U64(t, offsetof(pos_rejected_t, reserved2), 20);
}

static void t_slice_entries_have_fixed_sizes_and_offsets(ctest_t *t) {
    CHECK_EQ_U64(t, sizeof(pos_item_t), 120);
    CHECK_EQ_U64(t, offsetof(pos_item_t, groups), 20);
    CHECK_EQ_U64(t, offsetof(pos_item_t, last), 40);
    CHECK_EQ_U64(t, offsetof(pos_item_t, inv), 44);
    CHECK_EQ_U64(t, offsetof(pos_item_t, name), 64);
    CHECK_EQ_U64(t, sizeof(pos_change_t), 152);
    CHECK_EQ_U64(t, offsetof(pos_change_t, kind), 28);
    CHECK_EQ_U64(t, offsetof(pos_change_t, state), 29);
    CHECK_EQ_U64(t, offsetof(pos_change_t, mask), 30);
    CHECK_EQ_U64(t, offsetof(pos_change_t, forbid), 31);
    CHECK_EQ_U64(t, offsetof(pos_change_t, name), 32);
    CHECK_EQ_U64(t, offsetof(pos_change_t, reason), 88);
    CHECK_EQ_U64(t, sizeof(pos_slice_t), 104480);
    CHECK_EQ_U64(t, offsetof(pos_slice_t, groups), 61440);
    CHECK_EQ_U64(t, offsetof(pos_slice_t, changes), 65536);
    CHECK_EQ_U64(t, offsetof(pos_slice_t, next_key), 104448);
    CHECK_EQ_U64(t, offsetof(pos_slice_t, n_unapplied), 104472);
}

static void t_type_table_has_eight_commands_and_eleven_facts(ctest_t *t) {
    size_t index;
    CHECK_EQ_U64(t, pos_n_types, 19);
    CHECK(t, ev_table_check(pos_types, pos_n_types));
    for (index = 0; index < pos_n_types; index++) {
        const ev_type_t *row = &pos_types[index];
        bool command = row->id >= 0x0700 && row->id <= 0x0707;
        bool fact = row->id >= 0x0740 && row->id <= 0x074A;
        CHECK(t, command || fact);
        CHECK_EQ_U64(t, row->cls, command ? EV_EPHEMERAL : EV_DURABLE);
        CHECK_EQ_U64(t, row->ver, 1);
        CHECK_EQ_U64(t, row->rank, 0);
        CHECK(t, strncmp(row->name, "pos.", 4) == 0);
        CHECK(t, pos_type(row->id) == row);
    }
    CHECK(t, pos_type(0x0708) == NULL);
    CHECK(t, pos_type(0) == NULL);
}

static void t_type_ids_and_payload_sizes_match_the_contract(ctest_t *t) {
    CHECK_EQ_U64(t, POS_PUT_ITEM, 0x0700);
    CHECK_EQ_U64(t, POS_REQUEST_CHANGE, 0x0707);
    CHECK_EQ_U64(t, POS_ITEM_SET, 0x0740);
    CHECK_EQ_U64(t, POS_REJECTED, 0x074A);
    CHECK_EQ_U64(t, pos_type(POS_PULL_COMPLETE)->payload, 8);
    CHECK_EQ_U64(t, pos_type(POS_CHANGE_DONE)->payload, 16);
    CHECK_EQ_U64(t, pos_type(POS_CHANGE_REFUSED)->payload, 72);
    CHECK_EQ_U64(t, pos_type(POS_ITEM_GONE)->payload, 8);
    CHECK_EQ_U64(t, pos_type(POS_CHANGE_SET)->payload, 32);
    CHECK_EQ_U64(t, pos_type(POS_CHANGE_APPLIED)->payload, 24);
    CHECK_EQ_U64(t, pos_type(POS_REJECTED)->payload, 24);
    CHECK_EQ_STR(t, pos_type(POS_PUT_ITEM_NAME)->name, "pos.put_item_name");
    CHECK_EQ_STR(t, pos_type(POS_GROUP_DROPPED)->name, "pos.group_dropped");
}

static void t_module_exports_one_fold_and_one_domain_reactor(ctest_t *t) {
    CHECK_EQ_STR(t, catalog_module.name, "catalog");
    CHECK(t, catalog_module.types == pos_types);
    CHECK_EQ_U64(t, catalog_module.n_types, 19);
    CHECK_EQ_U64(t, catalog_module.n_folds, 1);
    CHECK_EQ_U64(t, catalog_module.folds[0].slice, CLUB_SLICE_POS);
    CHECK_EQ_U64(t, catalog_module.folds[0].bytes, sizeof(pos_slice_t));
    CHECK_EQ_U64(t, catalog_module.folds[0].n_in, 11);
    CHECK_EQ_U64(t, catalog_module.n_reactors, 1);
    CHECK_EQ_U64(t, catalog_module.reactors[0].n_in, 8);
    CHECK_EQ_U64(t, catalog_module.reactors[0].n_reads, 1);
    CHECK_EQ_U64(t, catalog_module.reactors[0].reads[0], CLUB_SLICE_POS);
    CHECK_EQ_U64(t, catalog_module.reactors[0].n_emits, 11);
    CHECK_EQ_U64(t, catalog_module.reactors[0].max_emit, POS_MAX_EMIT);
    CHECK_EQ_U64(t, catalog_module.reactors[0].rank, CLUB_RANK_DOMAIN);
}

static void t_wiring_from_the_module_validates_with_depth_2_and_fan_out_8(ctest_t *t) {
    rx_wiring_t wiring = posfx_wiring();
    rxwire_report_t report;
    CHECK_EQ_I64(t, rxwire_validate(&wiring, &report), RXW_OK);
    CHECK_EQ_U64(t, report.depth, 2);
    CHECK_EQ_U64(t, report.fanout, 8);
}

CTEST_SUITE("catalog_layout",
    {"command_payloads_have_fixed_sizes_and_offsets", t_command_payloads_have_fixed_sizes_and_offsets},
    {"request_payloads_have_fixed_sizes_and_offsets", t_request_payloads_have_fixed_sizes_and_offsets},
    {"fact_payloads_have_fixed_sizes_and_offsets", t_fact_payloads_have_fixed_sizes_and_offsets},
    {"slice_entries_have_fixed_sizes_and_offsets", t_slice_entries_have_fixed_sizes_and_offsets},
    {"type_table_has_eight_commands_and_eleven_facts", t_type_table_has_eight_commands_and_eleven_facts},
    {"type_ids_and_payload_sizes_match_the_contract", t_type_ids_and_payload_sizes_match_the_contract},
    {"module_exports_one_fold_and_one_domain_reactor", t_module_exports_one_fold_and_one_domain_reactor},
    {"wiring_from_the_module_validates_with_depth_2_and_fan_out_8",
     t_wiring_from_the_module_validates_with_depth_2_and_fan_out_8})
