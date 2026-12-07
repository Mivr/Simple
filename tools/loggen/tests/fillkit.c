#include <string.h>

#include "tools/loggen/tests/fillkit.h"

static const char *const people_stages[] = {"people", "reservations"};
static const char *const feedback_comment_stages[] = {"feedback_requests", "feedback_comments"};
static const char *const feedback_edit_stages[] = {"feedback_requests", "feedback_edits"};
static const char *const cash_stages[] = {"cash_head", "cash_tail"};
static const char *const cash_count_stages[] = {"cash_head", "cash_voids", "cash_counts"};
static const char *const forecast_stages[] = {"forecasts"};
static const char *const payment_stages[] = {"payments", "overdue"};
static const char *const invoice_cap_stages[] = {"invoice_first", "invoice_rest"};
static const char *const invoice_iban_stages[] = {"invoice_first", "invoice_readings"};
static const char *const bank_stages[] = {"bank_accounts", "bank_statements"};
static const char *const fiscal_stages[] = {"fiscal_devices", "fiscal_reports"};
static const char *const class_stages[] = {"supplier_classes"};
static const char *const month_stages[] = {"months", "packages"};
static const char *const small_stages[] = {"contracts", "categories"};
static const char *const recon_stages[] = {"bank_accounts", "bank_statements", "match_subject", "match_pool", "match_each", "match_past"};

const fillkit_shard fillkit_shards[FILLKIT_SHARDS] = {
    {people_stages, sizeof people_stages / sizeof people_stages[0]},
    {feedback_comment_stages, sizeof feedback_comment_stages / sizeof feedback_comment_stages[0]},
    {feedback_edit_stages, sizeof feedback_edit_stages / sizeof feedback_edit_stages[0]},
    {cash_stages, sizeof cash_stages / sizeof cash_stages[0]},
    {forecast_stages, sizeof forecast_stages / sizeof forecast_stages[0]},
    {payment_stages, sizeof payment_stages / sizeof payment_stages[0]},
    {invoice_cap_stages, sizeof invoice_cap_stages / sizeof invoice_cap_stages[0]},
    {invoice_iban_stages, sizeof invoice_iban_stages / sizeof invoice_iban_stages[0]},
    {bank_stages, sizeof bank_stages / sizeof bank_stages[0]},
    {fiscal_stages, sizeof fiscal_stages / sizeof fiscal_stages[0]},
    {class_stages, sizeof class_stages / sizeof class_stages[0]},
    {month_stages, sizeof month_stages / sizeof month_stages[0]},
    {small_stages, sizeof small_stages / sizeof small_stages[0]},
    {recon_stages, sizeof recon_stages / sizeof recon_stages[0]},
    {cash_count_stages, sizeof cash_count_stages / sizeof cash_count_stages[0]},
};

static void check_cap(ctest_t *test, const fillkit_cap *cap) {
    uint64_t value = loggenkit_value(cap->line, cap->key);
    CHECK_EQ_U64(test, value, cap->value);
}

static void watch_refusals(uint32_t shard) {
    uint32_t slot = 0;
    for (size_t index = 0; index < fillkit_cap_count && slot < LOGGENKIT_WATCHES; index++) {
        if (fillkit_caps[index].shard == shard && fillkit_caps[index].refusal != NULL) {
            loggenkit_watch(fillkit_caps[index].refusal, slot++);
        }
    }
}

static void check_refusals(ctest_t *test, uint32_t shard) {
    uint32_t slot = 0;
    for (size_t index = 0; index < fillkit_cap_count; index++) {
        if (fillkit_caps[index].shard == shard && fillkit_caps[index].refusal != NULL) {
            CHECK(test, loggenkit_hits(slot) >= fillkit_caps[index].refusals);
            slot++;
        }
    }
}

void fillkit_run_shard(ctest_t *test, uint32_t shard) {
    loggen_config config = {1, 0, LOGGEN_FILL, 0};
    loggenkit_summary summary;
    config.stages = loggenkit_stage_mask(fillkit_shards[shard].stages, fillkit_shards[shard].stage_count);
    CHECK(test, loggenkit_fresh());
    watch_refusals(shard);
    CHECK(test, loggenkit_run_chain(&config, &summary));
    CHECK(test, loggenkit_dump());
    for (size_t index = 0; index < fillkit_cap_count; index++) {
        if (fillkit_caps[index].shard == shard) {
            check_cap(test, &fillkit_caps[index]);
        }
    }
    check_refusals(test, shard);
}

static loggen_t counter;
static char counter_room[LOGGEN_FILE_BYTES + 1];

static bool line_is_form(const char *line, const char *form) {
    const char *start = strchr(line + 5, ' ');
    size_t length = strlen(form);
    return start != NULL && strncmp(start + 1, form, length) == 0 && start[1 + length] == ' ';
}

static uint32_t count_in_text(const char *text, const char *form) {
    uint32_t total = 0;
    for (const char *line = text; line != NULL && *line != '\0'; line = strchr(line, '\n') == NULL ? NULL : strchr(line, '\n') + 1) {
        total += strncmp(line, "call ", 5) == 0 && line_is_form(line, form) ? 1u : 0u;
    }
    return total;
}

uint32_t fillkit_count_calls(uint32_t shard, const char *form) {
    loggen_config config = {1, 0, LOGGEN_FILL, 0};
    core_buf_t file;
    uint32_t total = 0;
    config.stages = loggenkit_stage_mask(fillkit_shards[shard].stages, fillkit_shards[shard].stage_count);
    if (!loggen_start(&counter, &config)) {
        return UINT32_MAX;
    }
    for (;;) {
        core_buf_init(&file, counter_room, sizeof counter_room);
        if (loggen_next_file(&counter, &file) != LOGGEN_OK) {
            return total;
        }
        total += count_in_text(core_buf_cstr(&file), form);
    }
}
