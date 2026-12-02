#include "ctest/ctest.h"
#include "lib/view/argpick/argpick.h"
#include "lib/view/argpick/tests/kit.h"

static const char object_text[] = "figures: give an object of the report's figures.";
static const char amount_after[] = ": give an amount with at most two decimals, at most 100000000 in size.";
static const char rate_after[] = ": give a percent from 0.00 to 25.00 with two decimals.";

static const char *const payment_words[] = {"cash", "card", "other", "total", "storno"};
static const args_keys payment_keys = {.names = payment_words,
                                       .count = 5,
                                       .echo = ARGS_ECHO_QUESTION,
                                       .before = "figures.",
                                       .after = ": not part of a payments report."};
static const argpick_map payment_map = {.keys = &payment_keys, .amount_text = amount_after, .rate_text = rate_after,
                                        .rates_from = 5};

static const char *const vat_words[] = {"group_a", "group_b", "group_v", "group_g", "vat",
                                        "rate_a",  "rate_b",  "rate_v",  "rate_g"};
static const args_keys vat_keys = {.names = vat_words,
                                   .count = 9,
                                   .echo = ARGS_ECHO_QUESTION,
                                   .before = "figures.",
                                   .after = ": not part of a vat report."};
static const argpick_map vat_map = {.keys = &vat_keys, .amount_text = amount_after, .rate_text = rate_after,
                                    .rates_from = 5};

static const args_field figures_field = {
    .name = "figures", .wrong = object_text, .low = -10000000000, .high = 10000000000};

static void t_figures_of_payments_take_signed_amounts(ctest_t *test) {
    static const kit_row rows[] = {
        {"{\"figures\":{\"cash\":100.5,\"storno\":-2}}", ARGS_GIVEN, "", "cash@0=10050;storno@4=-200"},
        {"{\"figures\":{\"cash\":100000000,\"card\":-100000000}}", ARGS_GIVEN, "",
         "cash@0=10000000000;card@1=-10000000000"},
        {"{\"figures\":{\"total\":-0}}", ARGS_GIVEN, "", "total@3=0"},
        {"{\"figures\":{}}", ARGS_GIVEN, "", ""},
        {"{\"figures\":{\"cash\":100000000.01}}", ARGS_FAILED, "figures.cash: give an amount with at most two decimals, "
                                                                "at most 100000000 in size.", NULL},
        {"{\"figures\":{\"cash\":\"5\"}}", ARGS_FAILED,
         "figures.cash: give an amount with at most two decimals, at most 100000000 in size.", NULL},
        {"{\"figures\":{\"rate_a\":\"20.00\"}}", ARGS_FAILED, "figures.rate_a: not part of a payments report.", NULL},
        {"{\"figures\":{\"group_a\":1}}", ARGS_FAILED, "figures.group_a: not part of a payments report.", NULL},
        {"{\"figures\":{\"ca\\u0007sh\":1}}", ARGS_FAILED, "figures.ca?sh: not part of a payments report.", NULL},
        {"{\"figures\":[]}", ARGS_FAILED, object_text, NULL},
        {"{}", ARGS_ABSENT, "", NULL},
    };
    kit_table table = {KIT_MAP, {.map = argpick_figures}, &figures_field, &payment_map, rows, sizeof rows / sizeof rows[0]};
    CHECK_EQ_STR(test, kit_rows(&table), "");
}

static void t_figures_of_vat_take_rates_as_texts_up_to_25(ctest_t *test) {
    static const kit_row rows[] = {
        {"{\"figures\":{\"group_a\":10,\"rate_a\":\"20.00\",\"rate_g\":\"0.00\",\"rate_b\":\"09.50\"}}", ARGS_GIVEN, "",
         "group_a@0=1000;rate_a@5=2000;rate_g@8=0;rate_b@6=950"},
        {"{\"figures\":{\"rate_v\":\"25.00\"}}", ARGS_GIVEN, "", "rate_v@7=2500"},
        {"{\"figures\":{\"rate_v\":\"25.01\"}}", ARGS_FAILED, "figures.rate_v: give a percent from 0.00 to 25.00 with "
                                                              "two decimals.", NULL},
        {"{\"figures\":{\"rate_v\":\"9.5\"}}", ARGS_FAILED,
         "figures.rate_v: give a percent from 0.00 to 25.00 with two decimals.", NULL},
        {"{\"figures\":{\"rate_v\":\"100.00\"}}", ARGS_FAILED,
         "figures.rate_v: give a percent from 0.00 to 25.00 with two decimals.", NULL},
        {"{\"figures\":{\"rate_v\":\" 9.50\"}}", ARGS_FAILED,
         "figures.rate_v: give a percent from 0.00 to 25.00 with two decimals.", NULL},
        {"{\"figures\":{\"rate_v\":20}}", ARGS_FAILED,
         "figures.rate_v: give a percent from 0.00 to 25.00 with two decimals.", NULL},
        {"{\"figures\":{\"rate_v\":\"2a.00\"}}", ARGS_FAILED,
         "figures.rate_v: give a percent from 0.00 to 25.00 with two decimals.", NULL},
        {"{\"figures\":{\"vat\":\"1.00\"}}", ARGS_FAILED,
         "figures.vat: give an amount with at most two decimals, at most 100000000 in size.", NULL},
        {"{\"figures\":{\"cash\":1}}", ARGS_FAILED, "figures.cash: not part of a vat report.", NULL},
    };
    kit_table table = {KIT_MAP, {.map = argpick_figures}, &figures_field, &vat_map, rows, sizeof rows / sizeof rows[0]};
    CHECK_EQ_STR(test, kit_rows(&table), "");
}

static void t_figures_stop_at_the_first_bad_member(ctest_t *test) {
    static const kit_row rows[] = {
        {"{\"figures\":{\"rate_a\":\"99.00\",\"x\":1}}", ARGS_FAILED,
         "figures.rate_a: give a percent from 0.00 to 25.00 with two decimals.", NULL},
        {"{\"figures\":{\"x\":1,\"rate_a\":\"99.00\"}}", ARGS_FAILED, "figures.x: not part of a vat report.", NULL},
    };
    kit_table table = {KIT_MAP, {.map = argpick_figures}, &figures_field, &vat_map, rows, 2};
    CHECK_EQ_STR(test, kit_rows(&table), "");
}

CTEST_SUITE("argpick_figures",
            {"figures_of_payments_take_signed_amounts", t_figures_of_payments_take_signed_amounts},
            {"figures_of_vat_take_rates_as_texts_up_to_25", t_figures_of_vat_take_rates_as_texts_up_to_25},
            {"figures_stop_at_the_first_bad_member", t_figures_stop_at_the_first_bad_member})
