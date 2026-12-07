#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/forecast/tests/forecast_bench.h"

static void t_the_record_is_56_bytes_and_the_table_57352(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(forecast_record), 56);
    CHECK_EQ_U64(test, offsetof(forecast_record, made_utc), 48);
    CHECK_EQ_U64(test, sizeof(forecast_nights), 57352);
    CHECK_EQ_U64(test, sizeof(forecast_state), 57352);
    CHECK_EQ_U64(test, FORECAST_CAP, 1024);
}

static void t_the_limits_have_their_contract_values(ctest_t *test) {
    CHECK_EQ_I64(test, MONEY_NIGHT_MIN, 10957);
    CHECK_EQ_I64(test, MONEY_NIGHT_MAX, 47481);
    CHECK_EQ_I64(test, MONEY_FORECAST_MAX_CENTS, 100000000);
    CHECK_EQ_U64(test, MONEY_FORECAST_HAS_ALL, FORECAST_PART_LOW | FORECAST_PART_HIGH | FORECAST_PART_BAR | FORECAST_PART_DOOR);
    CHECK_EQ_U64(test, FORECAST_REJECT_BAD_NIGHT, 2);
    CHECK_EQ_U64(test, FORECAST_REJECT_BAD_AMOUNT, 3);
}

static void t_the_module_wires_into_its_subsystem(ctest_t *test) {
    CHECK(test, forecast_bench_open());
    CHECK(test, bench_nights() != NULL);
    CHECK_EQ_U64(test, forecast_stored(bench_nights()), 0);
}

static void t_the_descriptor_names_what_it_handles_and_reads(ctest_t *test) {
    CHECK_EQ_STR(test, forecast_module.name, "money.forecast");
    CHECK_EQ_U64(test, forecast_module.handler_count, 1);
    CHECK_EQ_U64(test, forecast_module.handlers[0].kind, MONEY_FORECAST_PUT);
    CHECK_EQ_U64(test, forecast_module.handlers[0].least, MONEY_FORECAST_PUT_BYTES);
    CHECK_EQ_U64(test, forecast_module.read_count, 1);
    CHECK_EQ_STR(test, forecast_module.reads[0].selector, "money.forecast");
    CHECK_EQ_U64(test, forecast_module.reads[0].bytes, FORECAST_NIGHTS_BYTES);
    CHECK_EQ_U64(test, forecast_module.state_bytes, sizeof(forecast_state));
}

static void t_the_module_folds_the_three_facts_into_its_table(ctest_t *test) {
    CHECK_EQ_U64(test, forecast_module.selector_count, 1);
    CHECK_EQ_STR(test, forecast_module.selectors[0].name, "money.forecast");
    CHECK_EQ_U64(test, forecast_module.selectors[0].bytes, FORECAST_NIGHTS_BYTES);
    CHECK_EQ_U64(test, forecast_module.selectors[0].fold_count, 3);
    CHECK_EQ_U64(test, forecast_module.selectors[0].folds[0].kind, MONEY_FORECAST_SET);
    CHECK_EQ_U64(test, forecast_module.selectors[0].folds[1].kind, MONEY_FORECAST_CLEARED);
    CHECK_EQ_U64(test, forecast_module.selectors[0].folds[2].kind, MONEY_FORECAST_REJECTED);
}

static void t_the_put_handler_emits_at_most_one_of_each_kind(ctest_t *test) {
    const ev_handler *handler = &forecast_module.handlers[0];
    CHECK_EQ_U64(test, handler->emit_count, 3);
    for (uint32_t index = 0; index < handler->emit_count; index++) CHECK_EQ_U64(test, handler->emits[index].most, 1);
    CHECK_EQ_U64(test, handler->emits[0].kind, MONEY_FORECAST_SET);
    CHECK_EQ_U64(test, handler->emits[1].kind, MONEY_FORECAST_REJECTED);
    CHECK_EQ_U64(test, handler->emits[2].kind, MONEY_ANSWERED_MONEY);
}

CTEST_SUITE("forecast_module",
            {"the_record_is_56_bytes_and_the_table_57352", t_the_record_is_56_bytes_and_the_table_57352},
            {"the_limits_have_their_contract_values", t_the_limits_have_their_contract_values},
            {"the_module_wires_into_its_subsystem", t_the_module_wires_into_its_subsystem},
            {"the_descriptor_names_what_it_handles_and_reads", t_the_descriptor_names_what_it_handles_and_reads},
            {"the_module_folds_the_three_facts_into_its_table", t_the_module_folds_the_three_facts_into_its_table},
            {"the_put_handler_emits_at_most_one_of_each_kind", t_the_put_handler_emits_at_most_one_of_each_kind})
