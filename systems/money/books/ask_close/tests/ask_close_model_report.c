#include "systems/money/books/ask_close/tests/ask_close_model.h"

#include <stdio.h>
#include <string.h>

enum {
    REPORT_DEVICE, REPORT_MONTH, REPORT_KIND, REPORT_SOURCE, REPORT_CURRENCY, REPORT_FIGURES, REPORT_OTHER,
    REPORT_FIRST, REPORT_LAST, REPORT_COUNT, REPORT_FILE, REPORT_REVIEW, REPORT_CHECKED
};

static const char device_words[] = "device: give a device label or id from devices.";
static const char z_words[] = ": give a whole number from 0 to 4294967295.";
static const char review_payments[] = "review: give at most 5 different figure names of a payments report.";
static const char review_vat[] = "review: give at most 5 different figure names of a vat report.";
static const char object_words[] = "figures: give an object of the report's figures.";

static const model_pick device_picks[] = {{.json = NULL, .wrong = "device: required."},
                                          {.json = "\"bar-a\"", .number = 1},
                                          {.json = "\"2\"", .number = 2},
                                          {.json = "\"9\"", .wrong = device_words}};
static const model_pick month_picks[] = {{.json = NULL, .number = MODEL_LAST_MONTH},
                                         {.json = "\"2026-10\"", .number = 20727},
                                         {.json = "\"2027-01\"", .wrong = "month: give a month that has started."}};
static const model_pick kind_picks[] = {{.json = NULL, .wrong = "kind: required."},
                                        {.json = "\"payments\"", .number = BOOKS_REPORT_PAYMENTS},
                                        {.json = "\"vat\"", .number = BOOKS_REPORT_VAT},
                                        {.json = "\"z\"", .wrong = "kind: give payments or vat."}};
static const model_pick source_picks[] = {{.json = NULL, .number = BOOKS_REPORT_PRINTED},
                                          {.json = "\"zsum\"", .number = BOOKS_REPORT_ZSUM},
                                          {.json = "\"tape\"", .wrong = "source: give printed or zsum."}};
static const model_pick currency_picks[] = {{.json = NULL, .number = MODEL_EURO},
                                            {.json = "\"BGN\"", .number = MODEL_LEV},
                                            {.json = "\"EUR\"", .number = MODEL_EURO},
                                            {.json = "\"USD\"", .wrong = "currency: give EUR or BGN."}};
static const model_figures figure_picks[] = {
    {.json = NULL},
    {.json = "{\"cash\":1.5}", .wrong = {NULL, NULL, "figures.cash: not part of a vat report."},
     .amount = {0, 150, 0}, .given = {0, 1, 0}},
    {.json = "{\"group_b\":2,\"rate_b\":\"20.00\"}", .wrong = {NULL, "figures.group_b: not part of a payments report."},
     .amount = {0, 0, 200}, .rate = {0, 0, 2000}, .given = {0, 0, 66}, .amount_at = {0, 0, 1}, .rate_at = {0, 0, 1}},
    {.json = "{\"storno\":-0.5}", .wrong = {NULL, NULL, "figures.storno: not part of a vat report."},
     .amount = {0, -50, 0}, .given = {0, 16, 0}, .amount_at = {0, 4, 0}},
    {.json = "{\"vat\":1.234}",
     .wrong = {NULL, "figures.vat: not part of a payments report.",
               "figures.vat: give an amount with at most two decimals, at most 100000000 in size."}},
    {.json = "5", .wrong = {NULL, object_words, object_words}}};
static const model_pick other_picks[] = {{.json = NULL},
                                         {.json = "true", .number = BOOKS_REPORT_OTHER_GROUPS},
                                         {.json = "false", .number = 0},
                                         {.json = "\"x\"", .wrong = "other_groups: give true or false."}};
static const model_pick first_picks[] = {{.json = NULL}, {.json = "3", .number = 3},
                                         {.json = "4294967295", .number = 4294967295}, {.json = "-1", .wrong = "first_z"}};
static const model_pick last_picks[] = {{.json = NULL}, {.json = "2", .number = 2}, {.json = "5", .number = 5},
                                        {.json = "4294967296", .wrong = "last_z"}};
static const model_pick count_picks[] = {{.json = NULL}, {.json = "3", .number = 3}, {.json = "4", .number = 4},
                                         {.json = "256", .wrong = "z_count: give a whole number from 0 to 255."}};
static const model_pick file_picks[] = {{.json = NULL},
                                        {.json = "40", .number = 40},
                                        {.json = "41", .number = 41},
                                        {.json = "0", .wrong = "file_id: give a whole number from 1 to 8192."}};
static const model_figures review_picks[] = {
    {.json = NULL},
    {.json = "[\"cash\"]", .wrong = {NULL, NULL, review_vat}, .review = {0, 1, 0}},
    {.json = "[\"vat\",\"group_b\"]", .wrong = {NULL, review_payments}, .review = {0, 0, 18}},
    {.json = "[\"cash\",\"cash\"]", .wrong = {NULL, review_payments, review_vat}},
    {.json = "3", .wrong = {NULL, review_payments, review_vat}}};
static const model_pick checked_picks[] = {{.json = NULL},
                                           {.json = "true", .number = BOOKS_REPORT_CHECKED},
                                           {.json = "false", .number = 0},
                                           {.json = "\"yes\"", .wrong = "checked: give true or false."}};

const model_slot model_report_slots[] = {
    {"device", device_picks, NULL, sizeof device_picks / sizeof device_picks[0], {0}},
    {"month", month_picks, NULL, sizeof month_picks / sizeof month_picks[0], {0}},
    {"kind", kind_picks, NULL, sizeof kind_picks / sizeof kind_picks[0], {0}},
    {"source", source_picks, NULL, sizeof source_picks / sizeof source_picks[0], {0}},
    {"currency", currency_picks, NULL, sizeof currency_picks / sizeof currency_picks[0], {0}},
    {"figures", NULL, figure_picks, sizeof figure_picks / sizeof figure_picks[0], {0}},
    {"other_groups", other_picks, NULL, sizeof other_picks / sizeof other_picks[0], {0}},
    {"first_z", first_picks, NULL, sizeof first_picks / sizeof first_picks[0], {0}},
    {"last_z", last_picks, NULL, sizeof last_picks / sizeof last_picks[0], {0}},
    {"z_count", count_picks, NULL, sizeof count_picks / sizeof count_picks[0], {0}},
    {"file_id", file_picks, NULL, sizeof file_picks / sizeof file_picks[0], {0}},
    {"review", NULL, review_picks, sizeof review_picks / sizeof review_picks[0], {0}},
    {"checked", checked_picks, NULL, sizeof checked_picks / sizeof checked_picks[0], {0}}};

static const model_figures *figures_of(const model_run *run, uint8_t slot) {
    return &model_report_slots[slot].figures[run->call->chosen[slot]];
}

static int64_t number_of(const model_run *run, uint8_t slot) {
    return model_picked(run, slot)->number;
}

static void read_figures(model_run *run, books_monthend_submit_fiscal_report *request) {
    const model_figures *figures = figures_of(run, REPORT_FIGURES);
    uint8_t kind = request->kind;
    if (figures->wrong[kind] != NULL) ask_close_model_fail(run, figures->wrong[kind]);
    if (run->failed) return;
    request->amounts[figures->amount_at[kind]] = figures->amount[kind];
    request->rates[figures->rate_at[kind]] = figures->rate[kind];
    request->figures_given = figures->given[kind];
}

static void z_wrong(model_run *run, uint8_t slot) {
    char text[MODEL_TEXT_CAP];
    (void)snprintf(text, sizeof text, "%s%s", model_picked(run, slot)->wrong, z_words);
    ask_close_model_fail(run, text);
}

static void read_z(model_run *run, books_monthend_submit_fiscal_report *request) {
    if (model_picked(run, REPORT_FIRST)->wrong != NULL) z_wrong(run, REPORT_FIRST);
    if (model_picked(run, REPORT_LAST)->wrong != NULL) z_wrong(run, REPORT_LAST);
    if (run->failed) return;
    request->first_z = (uint32_t)number_of(run, REPORT_FIRST);
    request->last_z = (uint32_t)number_of(run, REPORT_LAST);
    if (request->last_z < request->first_z) ask_close_model_fail(run, "last_z: must not be below first_z.");
    if (!model_formats(run, REPORT_COUNT, REPORT_COUNT + 1u)) return;
    request->z_count = (uint8_t)number_of(run, REPORT_COUNT);
    if (request->last_z > 0u && (uint64_t)request->z_count > (uint64_t)request->last_z - request->first_z + 1u) {
        ask_close_model_fail(run, "z_count: give at most last_z - first_z + 1.");
    }
}

static void read_file(model_run *run, books_monthend_submit_fiscal_report *request) {
    if (!model_formats(run, REPORT_FILE, REPORT_FILE + 1u) || !ask_close_model_given(run, REPORT_FILE)) return;
    request->file = (uint32_t)number_of(run, REPORT_FILE);
    if (request->file > MODEL_FILES) ask_close_model_fail(run, "file_id: no file 41.");
    if (request->source == BOOKS_REPORT_ZSUM) ask_close_model_fail(run, "file_id: not with source zsum.");
}

static void read_tail(model_run *run, books_monthend_submit_fiscal_report *request) {
    const model_figures *review = figures_of(run, REPORT_REVIEW);
    if (!model_formats(run, REPORT_OTHER, REPORT_OTHER + 1u)) return;
    if (ask_close_model_given(run, REPORT_OTHER) && request->kind != BOOKS_REPORT_VAT) ask_close_model_fail(run, "other_groups: only with kind vat.");
    if (!run->failed) read_z(run, request);
    if (!run->failed) read_file(run, request);
    if (!run->failed && review->wrong[request->kind] != NULL) ask_close_model_fail(run, review->wrong[request->kind]);
    if (!model_formats(run, REPORT_CHECKED, REPORT_CHECKED + 1u)) return;
    request->review = review->review[request->kind];
    request->flags = (uint8_t)(number_of(run, REPORT_OTHER) | number_of(run, REPORT_CHECKED));
}

static bool read_head(model_run *run, books_monthend_submit_fiscal_report *request) {
    if (!model_formats(run, REPORT_DEVICE, REPORT_FIGURES)) return false;
    request->call = *run->prefix;
    request->device = (uint8_t)number_of(run, REPORT_DEVICE);
    request->month_day = (int32_t)number_of(run, REPORT_MONTH);
    request->kind = (uint8_t)number_of(run, REPORT_KIND);
    request->source = (uint8_t)number_of(run, REPORT_SOURCE);
    request->currency = (uint16_t)number_of(run, REPORT_CURRENCY);
    return true;
}

static void answer_refused(model_run *run, const books_monthend_submit_fiscal_report *request) {
    books_answered answered;
    memset(&answered, 0, sizeof answered);
    answered.outcome = BOOKS_OUTCOME_REFUSED;
    answered.refusal = 3;
    answered.device = 1;
    answered.report = request->kind;
    answered.report_source = BOOKS_REPORT_ZSUM;
    answered.month_day = request->month_day;
    model_answer(run, &answered, NULL, 0);
}

void ask_close_model_report(model_run *run) {
    books_monthend_submit_fiscal_report request;
    memset(&request, 0, sizeof request);
    if (!read_head(run, &request)) return;
    read_figures(run, &request);
    if (!run->failed) read_tail(run, &request);
    if (run->failed) return;
    if (request.device != 1u || request.source != BOOKS_REPORT_ZSUM) {
        ask_close_model_put(run->want, BOOKS_MONTHEND_SUBMIT_FISCAL_REPORT, &request, sizeof request);
        return;
    }
    answer_refused(run, &request);
}
