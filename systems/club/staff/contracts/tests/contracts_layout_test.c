#include "ctest/ctest.h"
#include "systems/club/staff/contracts/tests/cfx.h"

static contracts_coverage_t g_coverage;

static const ev_type_t *type_of(uint16_t type_id) {
    size_t row;
    for (row = 0; row < contracts_n_types; row++) {
        if (contracts_types[row].id == type_id) return &contracts_types[row];
    }
    return NULL;
}

static void t_the_payloads_have_the_contract_sizes(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(contracts_contract_t), 72);
    CHECK_EQ_U64(test, sizeof(contracts_role_t), 8);
    CHECK_EQ_U64(test, sizeof(contracts_approval_t), 40);
    CHECK_EQ_U64(test, sizeof(contracts_planned_t), 72);
    CHECK_EQ_U64(test, sizeof(contracts_row_t), 32);
    CHECK_EQ_U64(test, sizeof(contracts_rejected_t), 16);
    CHECK_EQ_U64(test, sizeof(contracts_finding_t), 24);
    CHECK_EQ_U64(test, sizeof(contracts_coverage_t), 440);
    CHECK_EQ_U64(test, sizeof(contracts_slice_t), 284848);
}

static void t_the_type_table_matches_the_contract(ctest_t *test) {
    CHECK_EQ_U64(test, contracts_n_types, 9);
    CHECK(test, ev_table_check(contracts_types, contracts_n_types));
    CHECK_EQ_U64(test, type_of(CONTRACTS_PUT)->payload, sizeof(contracts_contract_t));
    CHECK_EQ_U64(test, type_of(CONTRACTS_PUT)->cls, EV_EPHEMERAL);
    CHECK_EQ_U64(test, type_of(CONTRACTS_APPROVE)->payload, sizeof(contracts_approval_t));
    CHECK_EQ_U64(test, type_of(CONTRACTS_PUT_PLANNED)->payload, sizeof(contracts_planned_t));
    CHECK_EQ_U64(test, type_of(CONTRACTS_CONTRACT_SET)->cls, EV_DURABLE);
    CHECK_EQ_U64(test, type_of(CONTRACTS_REJECTED)->payload, sizeof(contracts_rejected_t));
    CHECK_EQ_U64(test, type_of(CONTRACTS_PLANNED_SET)->id, 0x0654);
    CHECK_EQ_STR(test, type_of(CONTRACTS_ROLE_SET)->name, "contracts.role_set");
}

static void t_the_module_wires_one_fold_and_two_reactors(ctest_t *test) {
    const club_module_t *module = &contracts_module;
    CHECK_EQ_STR(test, module->name, "contracts");
    CHECK_EQ_U64(test, module->n_folds, 1);
    CHECK_EQ_U64(test, module->folds[0].slice, CONTRACTS_SLICE);
    CHECK_EQ_U64(test, module->folds[0].bytes, sizeof(contracts_slice_t));
    CHECK_EQ_U64(test, module->n_reactors, 2);
    CHECK_EQ_U64(test, module->reactors[0].max_emit, CONTRACTS_MAX_EMIT);
    CHECK_EQ_U64(test, module->reactors[0].n_reads, 3);
    CHECK_EQ_U64(test, module->reactors[1].in[0], CLUB_TICK);
    CHECK_EQ_U64(test, module->reactors[1].n_reads, CONTRACTS_WATCH_READ_SLICES);
    CHECK_EQ_U64(test, module->reactors[1].emits[0], NOTIFY_RAISE);
    CHECK_EQ_STR(test, module->reactors[1].name, "contracts.watch");
}

static void t_the_hub_opens_with_the_module_and_its_readers(ctest_t *test) {
    CHECK(test, cfx_open());
    CHECK_EQ_U64(test, hub_slice_bytes(cfx_hub(), CONTRACTS_SLICE), sizeof(contracts_slice_t));
    CHECK(test, hub_type(cfx_hub(), CONTRACTS_APPROVED) != NULL);
    CHECK_EQ_U64(test, cfx_contracts()->n_contracts, 0);
    CHECK_EQ_U64(test, cfx_shifts()->position[CFX_BAR - 1].id, CFX_BAR);
}

static void t_bad_arguments_are_refused_by_every_selector(ctest_t *test) {
    contracts_minutes_t minutes;
    contracts_fingerprint_t fingerprint;
    const contracts_row_t *rows[1];
    int32_t from_day = 0, to_day = 0;
    CHECK(test, cfx_open());
    CHECK(test, contracts_get(NULL, 1) == NULL);
    CHECK(test, contracts_get(cfx_contracts(), 0) == NULL);
    CHECK_EQ_U64(test, contracts_list(NULL, NULL, 0), 0);
    CHECK(test, contracts_of(cfx_contracts(), 0, cfx_day("2026-11-02")) == NULL);
    CHECK(test, !contracts_declared(NULL, CFX_ANA, cfx_day("2026-11-02")));
    CHECK_EQ_U64(test, contracts_role(cfx_contracts(), 0), CONTRACTS_ROLE_NONE);
    CHECK_EQ_U64(test, contracts_role(cfx_contracts(), CONTRACTS_ROLES_CAP + 1), CONTRACTS_ROLE_NONE);
    CHECK(test, contracts_approval(cfx_contracts(), cfx_day("2026-11-02")) == NULL);
    CHECK_EQ_U64(test, contracts_approved_rows(cfx_contracts(), cfx_month("2026-11"), 0, rows, 1), 0);
    CHECK(test, !contracts_shift_minutes(0, 60, 0, NULL));
    CHECK(test, !contracts_shift_minutes(100, 100, 0, &minutes));
    CHECK_EQ_I64(test, contracts_norm_minutes(NULL, cfx_day("2026-11-01"), cfx_day("2026-11-30")), 0);
    CHECK(test, !contracts_period(NULL, cfx_day("2026-11-02"), &from_day, &to_day));
    CHECK(test, !contracts_fingerprint(cfx_contracts(), cfx_shifts(), cfx_cal(), cfx_day("2026-11-02"), &fingerprint));
    CHECK(test, !contracts_coverage(cfx_contracts(), cfx_shifts(), cfx_cal(), NULL, NULL, cfx_day("2026-11-02"),
                                    &g_coverage));
    CHECK(test, !contracts_coverage(cfx_contracts(), cfx_shifts(), cfx_cal(), cfx_sales(), NULL, 5, &g_coverage));
}

static void t_findings_refuse_a_reversed_range_and_a_missing_slice(ctest_t *test) {
    contracts_finding_t found[1];
    size_t matched = 9;
    CHECK(test, cfx_open());
    CHECK_EQ_U64(test, contracts_findings(cfx_contracts(), cfx_shifts(), cfx_cal(), cfx_people(),
                                          cfx_day("2026-11-30"), cfx_day("2026-11-01"), found, 1, &matched),
                 0);
    CHECK_EQ_U64(test, matched, 0);
    CHECK_EQ_U64(test, contracts_findings(cfx_contracts(), cfx_shifts(), cfx_cal(), NULL, cfx_day("2026-11-01"),
                                          cfx_day("2026-11-30"), found, 1, &matched),
                 0);
    CHECK_EQ_U64(test, contracts_findings(cfx_contracts(), cfx_shifts(), cfx_cal(), cfx_people(),
                                          cfx_day("2026-11-01"), cfx_day("2026-11-30"), NULL, 1, &matched),
                 0);
}

CTEST_SUITE("contracts_layout",
    {"the_payloads_have_the_contract_sizes", t_the_payloads_have_the_contract_sizes},
    {"the_type_table_matches_the_contract", t_the_type_table_matches_the_contract},
    {"the_module_wires_one_fold_and_two_reactors", t_the_module_wires_one_fold_and_two_reactors},
    {"the_hub_opens_with_the_module_and_its_readers", t_the_hub_opens_with_the_module_and_its_readers},
    {"bad_arguments_are_refused_by_every_selector", t_bad_arguments_are_refused_by_every_selector},
    {"findings_refuse_a_reversed_range_and_a_missing_slice", t_findings_refuse_a_reversed_range_and_a_missing_slice})
