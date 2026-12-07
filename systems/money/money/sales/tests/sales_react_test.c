#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/sales/tests/sales_bench.h"
#include "systems/money/money/sales/tests/sales_direct.h"

enum { MICROS = 1000000 };

static money_sales_shared_sales preset;
static direct_sink sink;

static bool refused(const money_sales_receipt *receipt, uint8_t reason) {
    return sales_bench_put(receipt) == EVTEST_OK && bench_refused_with(reason);
}

static bool accepted(const money_sales_receipt *receipt) {
    money_sales_receipt emitted;
    if (sales_bench_put(receipt) != EVTEST_OK || sales_bench_kind(0) != MONEY_SALES_RECEIPT_SET) return false;
    return sales_bench_output(0, &emitted, sizeof emitted) && sales_bench_count_of(MONEY_SALES_RECEIPT_SET) == 1;
}

static bool freeze_up_to(int32_t night) {
    memcpy(&preset, bench_part(), sizeof preset);
    preset.frozen_up_to_night = night;
    return sales_bench_preset(&preset);
}

static void t_valid_receipt_emits_receipt_set_with_corr_and_time(ctest_t *test) {
    money_sales_receipt sale = bench_sale(11, BENCH_NIGHT);
    money_sales_receipt emitted;
    uint64_t cause;
    CHECK(test, sales_bench_open());
    cause = evtest_next_seq(&sales_bench_kit()->bench);
    CHECK_EQ_I64(test, sales_bench_put_at(&sale, 9000 * (int64_t)MICROS), EVTEST_OK);
    CHECK_EQ_U64(test, sales_bench_count(), 2);
    CHECK_EQ_U64(test, sales_bench_kind(0), MONEY_SALES_RECEIPT_SET);
    CHECK(test, sales_bench_output(0, &emitted, sizeof emitted));
    CHECK_EQ_MEM(test, &emitted, sizeof emitted, &sale, sizeof sale);
    CHECK(test, bench_figures_follow(1, BENCH_NIGHT));
    CHECK(test, evtest_outputs_caused_by(&sales_bench_kit()->bench, cause, 9000 * (int64_t)MICROS));
}

static void t_bad_field_refuses_each_malformed_byte(ctest_t *test) {
    money_sales_receipt sale = bench_sale(0, BENCH_NIGHT);
    bench_given given = {.receipt = 11, .night = BENCH_NIGHT, .status = MONEY_RECEIPT_COMPLETE, .kind = MONEY_RECEIPT_SALE};
    evtest_event stored = {.kind = MONEY_SALES_REJECTED, .len = sizeof(money_sales_rejected), .stored = true};
    CHECK(test, sales_bench_open());
    CHECK(test, refused(&sale, MONEY_SALES_REJECT_BAD_FIELD));
    sale = sales_bench_receipt(&given);
    CHECK(test, refused(&sale, MONEY_SALES_REJECT_BAD_FIELD));
    sale.reg = 4;
    CHECK(test, refused(&sale, MONEY_SALES_REJECT_BAD_FIELD));
    sale = bench_sale(11, BENCH_NIGHT);
    sale.status = 4;
    CHECK(test, refused(&sale, MONEY_SALES_REJECT_BAD_FIELD));
    sale = bench_sale(11, BENCH_NIGHT);
    sale.kind = 3;
    CHECK(test, refused(&sale, MONEY_SALES_REJECT_BAD_FIELD));
    sale = bench_sale(11, BENCH_NIGHT);
    sale.reserved[4] = 1;
    direct_put(bench_part(), &sale, &sink);
    CHECK_EQ_U64(test, sink.commits, 1);
    CHECK_EQ_U64(test, sink.bytes[0][offsetof(money_sales_rejected, reason)], MONEY_SALES_REJECT_BAD_FIELD);
    stored.payload = sink.bytes[0];
    CHECK_EQ_I64(test, evtest_kit_fold(sales_bench_kit(), &stored), EVTEST_OK);
    CHECK_EQ_U64(test, bench_part()->n_rejected, 6);
}

static void t_bad_night_refuses_ranges_and_completion_times(ctest_t *test) {
    bench_given given = {.receipt = 11, .night = MONEY_NIGHT_MIN - 1, .status = MONEY_RECEIPT_OPEN,
                         .kind = MONEY_RECEIPT_SALE, .reg = MONEY_REG_BAR};
    money_sales_receipt open = sales_bench_receipt(&given);
    money_sales_receipt sale = bench_sale(12, BENCH_NIGHT);
    CHECK(test, sales_bench_open());
    CHECK(test, refused(&open, SALES_REJECT_BAD_NIGHT));
    open.night = MONEY_NIGHT_MAX + 1;
    CHECK(test, refused(&open, SALES_REJECT_BAD_NIGHT));
    open.night = BENCH_NIGHT;
    open.complete_utc = -1;
    CHECK(test, refused(&open, SALES_REJECT_BAD_NIGHT));
    sale.complete_utc = 0;
    CHECK(test, refused(&sale, SALES_REJECT_BAD_NIGHT));
    sale.complete_utc = bench_start(BENCH_NIGHT) - 1;
    CHECK(test, refused(&sale, SALES_REJECT_BAD_NIGHT));
    sale.complete_utc = bench_start(BENCH_NIGHT + 1);
    CHECK(test, refused(&sale, SALES_REJECT_BAD_NIGHT));
}

static void t_night_bounds_and_open_without_time_are_accepted(ctest_t *test) {
    bench_given given = {.receipt = 11, .night = MONEY_NIGHT_MIN, .status = MONEY_RECEIPT_OPEN,
                         .kind = MONEY_RECEIPT_SALE, .reg = MONEY_REG_BAR};
    money_sales_receipt open = sales_bench_receipt(&given);
    money_sales_receipt last = bench_sale(12, MONEY_NIGHT_MAX);
    money_sales_receipt edges = bench_sale(13, BENCH_NIGHT);
    CHECK(test, sales_bench_open());
    CHECK(test, accepted(&open));
    CHECK(test, accepted(&last));
    edges.complete_utc = bench_start(BENCH_NIGHT);
    CHECK(test, accepted(&edges));
    edges.complete_utc = bench_start(BENCH_NIGHT + 1) - 1;
    CHECK_EQ_I64(test, sales_bench_put(&edges), EVTEST_OK);
    CHECK_EQ_U64(test, sales_bench_count(), 0);
}

static void t_bad_amount_refuses_negative_oversized_and_large_tips(ctest_t *test) {
    static const bench_cents refusals[] = {{-1, 0, 0, 0}, {0, MONEY_RECEIPT_MAX_CENTS + 1, 0, 0}, {0, 0, -5, 0},
                                           {0, 0, 0, -5}, {100, 200, 300, 601}};
    bench_cents largest = {MONEY_RECEIPT_MAX_CENTS, MONEY_RECEIPT_MAX_CENTS, MONEY_RECEIPT_MAX_CENTS, 600};
    money_sales_receipt sale = bench_sale(11, BENCH_NIGHT);
    CHECK(test, sales_bench_open());
    for (uint32_t index = 0; index < sizeof refusals / sizeof refusals[0]; index++) {
        sales_bench_amounts(&sale, &refusals[index]);
        CHECK(test, refused(&sale, SALES_REJECT_BAD_AMOUNT));
    }
    sales_bench_amounts(&sale, &largest);
    CHECK(test, accepted(&sale));
}

static void t_too_old_refuses_an_unknown_receipt_of_a_frozen_night(ctest_t *test) {
    money_sales_receipt sale = bench_sale(11, BENCH_NIGHT);
    CHECK(test, sales_bench_open());
    CHECK(test, freeze_up_to(BENCH_NIGHT));
    CHECK(test, refused(&sale, MONEY_SALES_SHARED_REJECT_TOO_OLD));
    sale = bench_sale(12, BENCH_NIGHT + 1);
    CHECK(test, accepted(&sale));
}

static void t_full_refuses_a_receipt_for_a_new_night(ctest_t *test) {
    money_sales_receipt sale = bench_sale(11, BENCH_NIGHT + MONEY_SALES_SHARED_NIGHTS_CAP);
    CHECK(test, sales_bench_open());
    CHECK(test, bench_fill_nights(BENCH_NIGHT, MONEY_SALES_SHARED_NIGHTS_CAP));
    CHECK(test, refused(&sale, MONEY_SALES_REJECT_FULL));
}

static void t_first_failure_wins_in_check_order(ctest_t *test) {
    money_sales_receipt sale = bench_sale(0, MONEY_NIGHT_MAX + 1);
    bench_cents negative = {-1, 0, 0, 0};
    CHECK(test, sales_bench_open());
    CHECK(test, refused(&sale, MONEY_SALES_REJECT_BAD_FIELD));
    sale = bench_sale(11, MONEY_NIGHT_MAX + 1);
    sales_bench_amounts(&sale, &negative);
    CHECK(test, refused(&sale, SALES_REJECT_BAD_NIGHT));
    CHECK(test, bench_fill_nights(BENCH_NIGHT, MONEY_SALES_SHARED_NIGHTS_CAP));
    CHECK(test, freeze_up_to(MONEY_NIGHT_MAX));
    sale = bench_sale(11, MONEY_NIGHT_MAX);
    sales_bench_amounts(&sale, &negative);
    CHECK(test, refused(&sale, SALES_REJECT_BAD_AMOUNT));
    sale = bench_sale(11, MONEY_NIGHT_MAX);
    CHECK(test, refused(&sale, MONEY_SALES_SHARED_REJECT_TOO_OLD));
}

static void t_rejection_carries_receipt_night_and_command(ctest_t *test) {
    money_sales_receipt sale = bench_sale(4321, BENCH_NIGHT);
    money_sales_rejected rejected;
    uint64_t cause;
    CHECK(test, sales_bench_open());
    sale.kind = 9;
    cause = evtest_next_seq(&sales_bench_kit()->bench);
    CHECK_EQ_I64(test, sales_bench_put_at(&sale, 7 * (int64_t)MICROS), EVTEST_OK);
    CHECK_EQ_U64(test, sales_bench_count(), 1);
    rejected = bench_rejected_at(0);
    CHECK_EQ_U64(test, rejected.receipt, 4321);
    CHECK_EQ_I64(test, rejected.night, BENCH_NIGHT);
    CHECK_EQ_U64(test, rejected.command, MONEY_SALES_COMMAND_RECEIPT);
    CHECK_EQ_U64(test, rejected.reason, MONEY_SALES_REJECT_BAD_FIELD);
    CHECK(test, evtest_outputs_caused_by(&sales_bench_kit()->bench, cause, 7 * (int64_t)MICROS));
    CHECK_EQ_U64(test, rejected.reserved[0] | rejected.reserved[4], 0);
}

static void t_void_amounts_are_normalised_before_the_checks(ctest_t *test) {
    money_sales_receipt voided = bench_in_state(11, MONEY_RECEIPT_VOID);
    bench_cents odd = {-40, 900, MONEY_RECEIPT_MAX_CENTS + 9, 99999};
    money_sales_receipt emitted;
    CHECK(test, sales_bench_open());
    sales_bench_amounts(&voided, &odd);
    CHECK(test, accepted(&voided));
    CHECK(test, sales_bench_output(0, &emitted, sizeof emitted));
    CHECK_EQ_I64(test, emitted.cash_cents, 0);
    CHECK_EQ_I64(test, emitted.card_cents, 0);
    CHECK_EQ_I64(test, emitted.other_cents, 0);
    CHECK_EQ_I64(test, emitted.tip_cents, 0);
    CHECK_EQ_U64(test, bench_part()->nights[0].voided, 1);
}

static void t_same_receipt_twice_emits_nothing(ctest_t *test) {
    money_sales_receipt sale = bench_sale(11, BENCH_NIGHT);
    money_sales_receipt voided = bench_in_state(12, MONEY_RECEIPT_VOID);
    bench_cents fives = {5, 5, 5, 5};
    CHECK(test, sales_bench_open());
    CHECK(test, accepted(&sale));
    CHECK_EQ_I64(test, sales_bench_put(&sale), EVTEST_OK);
    CHECK_EQ_U64(test, sales_bench_count(), 0);
    CHECK(test, accepted(&voided));
    sales_bench_amounts(&voided, &fives);
    CHECK_EQ_I64(test, sales_bench_put(&voided), EVTEST_OK);
    CHECK_EQ_U64(test, sales_bench_count(), 0);
}

static void t_complete_time_change_alone_emits_nothing(ctest_t *test) {
    money_sales_receipt sale = bench_sale(11, BENCH_NIGHT);
    CHECK(test, sales_bench_open());
    CHECK(test, accepted(&sale));
    sale.complete_utc += 60;
    CHECK_EQ_I64(test, sales_bench_put(&sale), EVTEST_OK);
    CHECK_EQ_U64(test, sales_bench_count(), 0);
}

static void t_non_commands_wrong_versions_and_null_emit_nothing(ctest_t *test) {
    money_sales_receipt sale = bench_sale(11, BENCH_NIGHT);
    evtest_event fact = {.kind = MONEY_SALES_RECEIPT_SET, .len = sizeof sale, .payload = &sale, .stored = true};
    CHECK(test, sales_bench_open());
    CHECK_EQ_I64(test, evtest_kit_step(sales_bench_kit(), &fact), EVTEST_NOT_HANDLED);
    CHECK_EQ_U64(test, sales_module.handler_count, 2);
    CHECK_EQ_U64(test, sales_module.handlers[0].kind, MONEY_SALES_PUT_RECEIPT);
    CHECK_EQ_U64(test, sales_module.handlers[1].kind, MONEY_SALES_PUT_TAKEN_UP_TO);
    direct_put(NULL, &sale, &sink);
    CHECK_EQ_U64(test, sink.reserves, 0);
    CHECK(test, accepted(&sale));
}

static void t_each_emit_is_declared_with_its_most(ctest_t *test) {
    const ev_handler *receipt = &sales_module.handlers[0];
    const ev_handler *mark = &sales_module.handlers[1];
    CHECK_EQ_U64(test, receipt->emit_count, 4);
    CHECK_EQ_U64(test, receipt->emits[0].kind, MONEY_SALES_NIGHT_TOTALS_DROPPED);
    CHECK_EQ_U64(test, receipt->emits[1].kind, MONEY_SALES_RECEIPT_SET);
    CHECK_EQ_U64(test, receipt->emits[2].kind, MONEY_SALES_REJECTED);
    CHECK_EQ_U64(test, receipt->emits[3].kind, MONEY_SALES_NIGHT_FIGURES);
    CHECK_EQ_U64(test, receipt->emits[3].most, SALES_FIGURES_PER_RECEIPT);
    CHECK_EQ_U64(test, mark->emit_count, 3);
    CHECK_EQ_U64(test, mark->emits[0].kind, MONEY_SALES_TAKEN_UP_TO);
    CHECK_EQ_U64(test, mark->emits[1].kind, MONEY_SALES_REJECTED);
    CHECK_EQ_U64(test, mark->emits[2].kind, MONEY_SALES_NIGHT_FIGURES);
    CHECK_EQ_U64(test, mark->emits[2].most, SALES_FIGURES_PER_MARK);
    CHECK_EQ_U64(test, mark->emits[0].most + mark->emits[1].most + receipt->emits[0].most, 3);
}

CTEST_SUITE("sales_react",
            {"valid_receipt_emits_receipt_set_with_corr_and_time", t_valid_receipt_emits_receipt_set_with_corr_and_time},
            {"bad_field_refuses_each_malformed_byte", t_bad_field_refuses_each_malformed_byte},
            {"bad_night_refuses_ranges_and_completion_times", t_bad_night_refuses_ranges_and_completion_times},
            {"night_bounds_and_open_without_time_are_accepted", t_night_bounds_and_open_without_time_are_accepted},
            {"bad_amount_refuses_negative_oversized_and_large_tips",
             t_bad_amount_refuses_negative_oversized_and_large_tips},
            {"too_old_refuses_an_unknown_receipt_of_a_frozen_night",
             t_too_old_refuses_an_unknown_receipt_of_a_frozen_night},
            {"full_refuses_a_receipt_for_a_new_night", t_full_refuses_a_receipt_for_a_new_night},
            {"first_failure_wins_in_check_order", t_first_failure_wins_in_check_order},
            {"rejection_carries_receipt_night_and_command", t_rejection_carries_receipt_night_and_command},
            {"void_amounts_are_normalised_before_the_checks", t_void_amounts_are_normalised_before_the_checks},
            {"same_receipt_twice_emits_nothing", t_same_receipt_twice_emits_nothing},
            {"complete_time_change_alone_emits_nothing", t_complete_time_change_alone_emits_nothing},
            {"non_commands_wrong_versions_and_null_emit_nothing", t_non_commands_wrong_versions_and_null_emit_nothing},
            {"each_emit_is_declared_with_its_most", t_each_emit_is_declared_with_its_most})
