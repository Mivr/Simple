#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/view/argpick/argpick.h"
#include "systems/money/books/ask_close/src/ask_close_glue.h"

static const char *const ask_close_kind_words[] = {"payments", "vat"};
static const char *const ask_close_source_words[] = {"printed", "zsum"};
static const char *const ask_close_currency_words[] = {"EUR", "BGN"};
static const args_keys ask_close_report_kinds = {.names = ask_close_kind_words, .count = 2};
static const args_keys ask_close_sources = {.names = ask_close_source_words, .count = 2};
static const args_keys ask_close_currencies = {.names = ask_close_currency_words, .count = 2};
static const uint16_t ask_close_currency_codes[] = {0, ASK_CLOSE_EURO, ASK_CLOSE_LEV};

static void ask_close_report_head(const ask_close_run *run, books_monthend_submit_fiscal_report *request) {
    args_field kind = {.name = "kind", .missing = "kind: required.", .wrong = "kind: give payments or vat."};
    args_field source = {.name = "source", .wrong = "source: give printed or zsum."};
    args_field currency = {.name = "currency", .wrong = "currency: give EUR or BGN."};
    ask_close_month month;
    (void)ask_close_device(run, "device: required.", &request->device);
    ask_close_month_of(run, false, &month);
    request->month_day = month.month_day;
    request->kind = ask_close_chosen(run, &kind, &ask_close_report_kinds, 0);
    request->source = ask_close_chosen(run, &source, &ask_close_sources, BOOKS_REPORT_PRINTED);
    request->currency = ask_close_currency_codes[ask_close_chosen(run, &currency, &ask_close_currencies, 1)];
}

static void ask_close_other_groups(const ask_close_run *run, books_monthend_submit_fiscal_report *request) {
    args_field field = {.name = "other_groups", .wrong = "other_groups: give true or false."};
    bool other = false;
    if (args_bool(run->reader, &field, &other) != ARGS_GIVEN) return;
    if (request->kind != BOOKS_REPORT_VAT) args_fail(run->reader, "other_groups: only with kind vat.");
    if (other) request->flags |= BOOKS_REPORT_OTHER_GROUPS;
}

static void ask_close_checked(const ask_close_run *run, books_monthend_submit_fiscal_report *request) {
    args_field field = {.name = "checked", .wrong = "checked: give true or false."};
    bool checked = false;
    if (args_bool(run->reader, &field, &checked) == ARGS_GIVEN && checked) request->flags |= BOOKS_REPORT_CHECKED;
}

static bool ask_close_printed_only(const ask_close_run *run, const books_monthend_submit_fiscal_report *request) {
    const books_fiscal_device_set *held = fiscal_device(run->reads->fiscal, request->device);
    books_answered answered;
    if (held == NULL || held->mirror != BOOKS_MIRROR_POS || request->source != BOOKS_REPORT_ZSUM) return false;
    memset(&answered, 0, sizeof answered);
    answered.outcome = BOOKS_OUTCOME_REFUSED;
    answered.refusal = ASK_CLOSE_REFUSAL_PRINTED_ONLY;
    answered.device = request->device;
    answered.report = request->kind;
    answered.report_source = request->source;
    answered.month_day = request->month_day;
    ask_close_answer(run, &answered, (core_str_t){NULL, 0});
    return true;
}

void ask_close_report(const ask_close_run *run) {
    static const char *const names[] = {"device", "month",  "kind",   "source", "currency", "figures", "other_groups",
                                        "first_z", "last_z", "z_count", "file_id", "review",  "checked"};
    books_monthend_submit_fiscal_report request;
    memset(&request, 0, sizeof request);
    (void)ask_close_keys(run, names, 13);
    ask_close_report_head(run, &request);
    ask_close_read_figures(run, &request);
    ask_close_other_groups(run, &request);
    ask_close_read_counters(run, &request);
    ask_close_checked(run, &request);
    if (ask_close_settled(run) || ask_close_printed_only(run, &request)) return;
    request.call = *run->call;
    (void)ask_close_emit_books_monthend_submit_fiscal_report(run->out, &request);
}
