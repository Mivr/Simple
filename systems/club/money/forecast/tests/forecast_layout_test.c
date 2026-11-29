#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/money/forecast/forecast.h"

enum { FIXTURE_NIGHT = 20800, FIXTURE_MADE_UTC = 1790000000, FIXTURE_EXPECTED = 123450 };

forecast_t fixture_forecast(int32_t night, int64_t expected_cents, int64_t made_utc);
forecast_t fixture_every_part(int32_t night, int64_t made_utc);
const ev_type_t *fixture_row(uint16_t type);
ev_t fixture_event(uint16_t type, const void *payload, size_t bytes);
ev_t fixture_put(const forecast_t *put);
ev_t fixture_drop(int32_t night);
unsigned fixture_react(const forecast_slice_t *slice, const ev_t *command, ev_t *out, uint8_t cap);
unsigned fixture_submit(forecast_slice_t *slice, const ev_t *command, ev_t *out);
forecast_rejected_t fixture_refusal(const ev_t *fact);
uint8_t fixture_reason(const ev_t *fact);
void fixture_fold_set(forecast_slice_t *slice, const forecast_t *record);
void fixture_fill(forecast_slice_t *slice, uint32_t nights, int32_t first_night);

static void t_forecast_record_is_56_bytes_at_fixed_offsets(ctest_t *t) {
    CHECK_EQ_U64(t, sizeof(forecast_t), 56);
    CHECK_EQ_U64(t, offsetof(forecast_t, night), 0);
    CHECK_EQ_U64(t, offsetof(forecast_t, has), 4);
    CHECK_EQ_U64(t, offsetof(forecast_t, source), 5);
    CHECK_EQ_U64(t, offsetof(forecast_t, reserved), 6);
    CHECK_EQ_U64(t, offsetof(forecast_t, made_utc), 8);
    CHECK_EQ_U64(t, offsetof(forecast_t, low_cents), 16);
    CHECK_EQ_U64(t, offsetof(forecast_t, expected_cents), 24);
    CHECK_EQ_U64(t, offsetof(forecast_t, high_cents), 32);
    CHECK_EQ_U64(t, offsetof(forecast_t, bar_cents), 40);
    CHECK_EQ_U64(t, offsetof(forecast_t, door_cents), 48);
}

static void t_night_id_and_refusal_are_8_bytes_at_fixed_offsets(ctest_t *t) {
    CHECK_EQ_U64(t, sizeof(forecast_night_id_t), 8);
    CHECK_EQ_U64(t, offsetof(forecast_night_id_t, night), 0);
    CHECK_EQ_U64(t, offsetof(forecast_night_id_t, reserved), 4);
    CHECK_EQ_U64(t, sizeof(forecast_rejected_t), 8);
    CHECK_EQ_U64(t, offsetof(forecast_rejected_t, night), 0);
    CHECK_EQ_U64(t, offsetof(forecast_rejected_t, command), 4);
    CHECK_EQ_U64(t, offsetof(forecast_rejected_t, reason), 6);
    CHECK_EQ_U64(t, offsetof(forecast_rejected_t, reserved), 7);
}

static void t_slice_is_57352_bytes(ctest_t *t) {
    CHECK_EQ_U64(t, sizeof(forecast_slice_t), 57352);
    CHECK_EQ_U64(t, offsetof(forecast_slice_t, nights), 0);
    CHECK_EQ_U64(t, offsetof(forecast_slice_t, n_nights), 57344);
    CHECK_EQ_U64(t, offsetof(forecast_slice_t, n_rejected), 57348);
    CHECK_EQ_U64(t, FORECAST_SLICE, 17);
}

static void t_limits_have_their_contract_values(ctest_t *t) {
    CHECK_EQ_U64(t, FORECAST_NIGHTS_CAP, 1024);
    CHECK_EQ_I64(t, FORECAST_NIGHT_MIN, 10957);
    CHECK_EQ_I64(t, FORECAST_NIGHT_MAX, 47481);
    CHECK_EQ_I64(t, FORECAST_MAX_CENTS, 100000000);
    CHECK_EQ_U64(t, FORECAST_HAS_LOW | FORECAST_HAS_HIGH | FORECAST_HAS_BAR | FORECAST_HAS_DOOR, 15);
}

static void t_type_ids_sit_in_the_money_forecast_ranges(ctest_t *t) {
    CHECK_EQ_U64(t, FORECAST_PUT, 0x0510);
    CHECK_EQ_U64(t, FORECAST_DROP, 0x0511);
    CHECK_EQ_U64(t, FORECAST_SET, 0x0550);
    CHECK_EQ_U64(t, FORECAST_CLEARED, 0x0551);
    CHECK_EQ_U64(t, FORECAST_REJECTED, 0x0552);
}

static void t_type_table_is_valid(ctest_t *t) {
    CHECK_EQ_U64(t, forecast_n_types, 5);
    CHECK(t, ev_table_check(forecast_types, forecast_n_types));
}

static void t_commands_are_ephemeral_and_facts_durable(ctest_t *t) {
    size_t row;
    for (row = 0; row < forecast_n_types; row++) {
        const ev_type_t *type = &forecast_types[row];
        bool is_command = type->id >= 0x0510 && type->id <= 0x051F;
        bool is_fact = type->id >= 0x0550 && type->id <= 0x055F;
        CHECK(t, is_command || is_fact);
        CHECK_EQ_U64(t, type->cls, is_command ? EV_EPHEMERAL : EV_DURABLE);
        CHECK_EQ_U64(t, type->ver, 1);
        CHECK_EQ_U64(t, type->rank, 0);
        CHECK(t, strncmp(type->name, "forecast.", 9) == 0);
    }
}

static void t_rows_carry_their_payload_size(ctest_t *t) {
    CHECK_EQ_U64(t, fixture_row(FORECAST_PUT)->payload, sizeof(forecast_t));
    CHECK_EQ_U64(t, fixture_row(FORECAST_SET)->payload, sizeof(forecast_t));
    CHECK_EQ_U64(t, fixture_row(FORECAST_DROP)->payload, sizeof(forecast_night_id_t));
    CHECK_EQ_U64(t, fixture_row(FORECAST_CLEARED)->payload, sizeof(forecast_night_id_t));
    CHECK_EQ_U64(t, fixture_row(FORECAST_REJECTED)->payload, sizeof(forecast_rejected_t));
}

static bool lists(const uint16_t *types, uint8_t n, uint16_t wanted) {
    uint8_t at;
    for (at = 0; at < n; at++) {
        if (types[at] == wanted) return true;
    }
    return false;
}

static void t_module_folds_the_three_facts_into_its_slice(ctest_t *t) {
    const club_fold_t *fold = &forecast_module.folds[0];
    CHECK_EQ_STR(t, forecast_module.name, "forecast");
    CHECK(t, forecast_module.types == forecast_types);
    CHECK_EQ_U64(t, forecast_module.n_types, forecast_n_types);
    CHECK_EQ_U64(t, forecast_module.n_folds, 1);
    CHECK_EQ_U64(t, fold->slice, FORECAST_SLICE);
    CHECK_EQ_U64(t, fold->bytes, sizeof(forecast_slice_t));
    CHECK(t, fold->fn == forecast_fold);
    CHECK_EQ_U64(t, fold->n_in, 3);
    CHECK(t, lists(fold->in, fold->n_in, FORECAST_SET));
    CHECK(t, lists(fold->in, fold->n_in, FORECAST_CLEARED));
    CHECK(t, lists(fold->in, fold->n_in, FORECAST_REJECTED));
}

static void t_module_reactor_answers_both_commands_with_one_fact(ctest_t *t) {
    const club_reactor_t *reactor = &forecast_module.reactors[0];
    CHECK_EQ_U64(t, forecast_module.n_reactors, 1);
    CHECK(t, reactor->fn == forecast_react);
    CHECK_EQ_U64(t, reactor->n_in, 2);
    CHECK(t, lists(reactor->in, reactor->n_in, FORECAST_PUT));
    CHECK(t, lists(reactor->in, reactor->n_in, FORECAST_DROP));
    CHECK_EQ_U64(t, reactor->n_reads, 1);
    CHECK_EQ_U64(t, reactor->reads[0], FORECAST_SLICE);
    CHECK_EQ_U64(t, reactor->n_emits, 3);
    CHECK(t, lists(reactor->emits, reactor->n_emits, FORECAST_SET));
    CHECK(t, lists(reactor->emits, reactor->n_emits, FORECAST_CLEARED));
    CHECK(t, lists(reactor->emits, reactor->n_emits, FORECAST_REJECTED));
    CHECK_EQ_U64(t, reactor->max_emit, 1);
    CHECK_EQ_U64(t, reactor->rank, CLUB_RANK_DOMAIN);
}

CTEST_SUITE("forecast_layout",
    {"forecast_record_is_56_bytes_at_fixed_offsets", t_forecast_record_is_56_bytes_at_fixed_offsets},
    {"night_id_and_refusal_are_8_bytes_at_fixed_offsets", t_night_id_and_refusal_are_8_bytes_at_fixed_offsets},
    {"slice_is_57352_bytes", t_slice_is_57352_bytes},
    {"limits_have_their_contract_values", t_limits_have_their_contract_values},
    {"type_ids_sit_in_the_money_forecast_ranges", t_type_ids_sit_in_the_money_forecast_ranges},
    {"type_table_is_valid", t_type_table_is_valid},
    {"commands_are_ephemeral_and_facts_durable", t_commands_are_ephemeral_and_facts_durable},
    {"rows_carry_their_payload_size", t_rows_carry_their_payload_size},
    {"module_folds_the_three_facts_into_its_slice", t_module_folds_the_three_facts_into_its_slice},
    {"module_reactor_answers_both_commands_with_one_fact", t_module_reactor_answers_both_commands_with_one_fact})
