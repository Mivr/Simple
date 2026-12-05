#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/view/argpick/argpick.h"
#include "systems/money/books/ask_close/src/ask_close_glue.h"

enum { ASK_CLOSE_REVIEW_MOST = 5, ASK_CLOSE_Z_COUNT_MAX = 255 };

static const int64_t ask_close_amount_most = 10000000000;
static const int64_t ask_close_z_most = 4294967295;

static const char *const ask_close_payment_figures[] = {"cash", "card", "other", "total", "storno"};
static const char *const ask_close_vat_figures[] = {"group_a", "group_b", "group_v", "group_g", "vat",
                                                    "rate_a",  "rate_b",  "rate_v",  "rate_g"};

static const args_keys ask_close_payment_keys = {.names = ask_close_payment_figures, .count = 5,
                                                 .echo = ARGS_ECHO_QUESTION, .before = "figures.",
                                                 .after = ": not part of a payments report."};
static const args_keys ask_close_vat_keys = {.names = ask_close_vat_figures, .count = 9, .echo = ARGS_ECHO_QUESTION,
                                             .before = "figures.", .after = ": not part of a vat report."};
static const args_keys ask_close_payment_names = {.names = ask_close_payment_figures, .count = 5};
static const args_keys ask_close_vat_names = {.names = ask_close_vat_figures, .count = 5};

_Static_assert(BOOKS_AMOUNTS == 5 && BOOKS_RATES == 4, "five amounts and four rates per report");

static void ask_close_keep_pair(books_monthend_submit_fiscal_report *request, const argpick_pair *pair) {
    if (pair->index >= BOOKS_AMOUNTS + BOOKS_RATES) return;
    request->figures_given |= (uint16_t)(1u << pair->index);
    if (pair->index < BOOKS_AMOUNTS) {
        request->amounts[pair->index] = pair->amount;
        return;
    }
    request->rates[pair->index - BOOKS_AMOUNTS] = (uint16_t)pair->amount;
}

void ask_close_read_figures(const ask_close_run *run, books_monthend_submit_fiscal_report *request) {
    bool vat = request->kind == BOOKS_REPORT_VAT;
    args_field field = {.name = "figures", .wrong = "figures: give an object of the report's figures.",
                        .low = -ask_close_amount_most, .high = ask_close_amount_most};
    argpick_map map = {.keys = vat ? &ask_close_vat_keys : &ask_close_payment_keys,
                       .amount_text = ": give an amount with at most two decimals, at most 100000000 in size.",
                       .rate_text = ": give a percent from 0.00 to 25.00 with two decimals.",
                       .rates_from = BOOKS_AMOUNTS};
    if (argpick_figures(run->reader, &field, &map) != ARGS_GIVEN) return;
    for (uint32_t place = 0; place < map.used; place++) ask_close_keep_pair(request, &map.pairs[place]);
}

static uint64_t ask_close_whole(const ask_close_run *run, const char *name, const char *wrong, int64_t most) {
    args_field field = {.name = name, .wrong = wrong, .low = 0, .high = most};
    uint64_t given = 0;
    (void)args_u64(run->reader, &field, &given);
    return given;
}

static void ask_close_z_numbers(const ask_close_run *run, books_monthend_submit_fiscal_report *request) {
    uint64_t first = ask_close_whole(run, "first_z", "first_z: give a whole number from 0 to 4294967295.",
                                     ask_close_z_most);
    uint64_t last = ask_close_whole(run, "last_z", "last_z: give a whole number from 0 to 4294967295.",
                                    ask_close_z_most);
    uint64_t count = 0;
    if (last < first) args_fail(run->reader, "last_z: must not be below first_z.");
    count = ask_close_whole(run, "z_count", "z_count: give a whole number from 0 to 255.", ASK_CLOSE_Z_COUNT_MAX);
    if (last > 0u && last >= first && count > last - first + 1u) {
        args_fail(run->reader, "z_count: give at most last_z - first_z + 1.");
    }
    request->first_z = (uint32_t)first;
    request->last_z = (uint32_t)last;
    request->z_count = (uint8_t)count;
}

static void ask_close_file(const ask_close_run *run, books_monthend_submit_fiscal_report *request) {
    args_field field = {.name = "file_id", .wrong = "file_id: give a whole number from 1 to 8192.", .low = 1,
                        .high = BOOKS_FILES_MAX};
    uint64_t file = 0;
    if (args_u64(run->reader, &field, &file) != ARGS_GIVEN) return;
    if (!money_invoices_exists(run->reads->invoices, (uint32_t)file)) {
        ask_close_fail_number(run, "file_id: no file ", file, ".");
    }
    if (request->source == BOOKS_REPORT_ZSUM) args_fail(run->reader, "file_id: not with source zsum.");
    request->file = (uint32_t)file;
}

static void ask_close_review(const ask_close_run *run, books_monthend_submit_fiscal_report *request) {
    bool vat = request->kind == BOOKS_REPORT_VAT;
    args_field field = {.name = "review",
                        .wrong = vat ? "review: give at most 5 different figure names of a vat report."
                                     : "review: give at most 5 different figure names of a payments report."};
    argpick_list list = {.words = vat ? &ask_close_vat_names : &ask_close_payment_names, .most = ASK_CLOSE_REVIEW_MOST,
                         .distinct = 1};
    if (argpick_names(run->reader, &field, &list) != ARGS_GIVEN) return;
    for (uint32_t place = 0; place < list.used; place++) {
        if (list.chosen[place] < BOOKS_AMOUNTS) request->review |= (uint8_t)(1u << list.chosen[place]);
    }
}

void ask_close_read_counters(const ask_close_run *run, books_monthend_submit_fiscal_report *request) {
    ask_close_z_numbers(run, request);
    ask_close_file(run, request);
    ask_close_review(run, request);
}
