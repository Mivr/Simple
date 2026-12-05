#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "systems/money/bank/bank_lines/bank_lines.h"

enum { SHOWN_BYTES = ROWS_TEXT_MAX + 1, REPLY_BYTES = 4096, TIME_SECOND = 3600, NOON_DAY = 20000 };

typedef void (*draw_fn)(rows *builder, int64_t value);

typedef struct {
    draw_fn draw;
    int64_t value;
} scene;

static char shown_text[SHOWN_BYTES];
static _Alignas(8) unsigned char reply_bytes[REPLY_BYTES];

static void scene_fill(rows *builder, const void *subject) {
    const scene *held = subject;
    rows_begin(builder, BANK_LINES_SHAPE_LINE);
    held->draw(builder, held->value);
}

static const char *render(draw_fn draw, int64_t value) {
    call_reply fixed;
    core_buf_t buffer;
    scene held = {draw, value};
    rows_reply reply = {.fill = scene_fill, .subject = &held};
    uint32_t total = rows_prepare(&reply, 1, &fixed);
    shown_text[0] = 0;
    if (total == 0u || total > sizeof reply_bytes) return shown_text;
    rows_fill(&reply, reply_bytes, total);
    if (!core_buf_init(&buffer, shown_text, ROWS_TEXT_MAX)) return shown_text;
    if (rows_render(reply_bytes, total, &buffer) != ROWS_RENDERED) return shown_text;
    shown_text[core_buf_str(&buffer).len] = 0;
    return shown_text;
}

static void draw_date(rows *builder, int64_t value) {
    bank_lines_put_date(builder, value);
}

static void draw_time(rows *builder, int64_t value) {
    bank_lines_put_time(builder, value);
}

static void draw_eur(rows *builder, int64_t value) {
    bank_lines_put_eur(builder, value);
}

static void draw_bare(rows *builder, int64_t value) {
    bank_lines_put_money(builder, value, BANK_LINES_CURRENCY_EUR + 1);
}

static void draw_not_shown(rows *builder, int64_t value) {
    bank_lines_put_not_shown(builder, (uint64_t)value, (uint64_t)value + 50u);
}

static void draw_account(rows *builder, int64_t value) {
    uint8_t account[BANK_ID_BYTES] = {0};
    account[0] = (uint8_t)value;
    bank_lines_put_account(builder, account);
}

static void t_a_day_is_written_as_a_date_and_clamped(ctest_t *test) {
    CHECK_EQ_STR(test, render(draw_date, 0), "1970-01-01");
    CHECK_EQ_STR(test, render(draw_date, 20454), "2026-01-01");
    CHECK_EQ_STR(test, render(draw_date, -5), "1970-01-01");
    CHECK_EQ_STR(test, render(draw_date, INT64_MAX), "2199-12-31");
    CHECK_EQ_STR(test, render(draw_date, INT64_MIN), "1970-01-01");
}

static void t_a_moment_is_written_in_local_time_and_clamped(ctest_t *test) {
    CHECK_EQ_STR(test, render(draw_time, 0), "1970-01-01 02:00");
    CHECK_EQ_STR(test, render(draw_time, (int64_t)NOON_DAY * 86400 + TIME_SECOND * 10 + 60 * 7), "2024-10-04 13:07");
    CHECK_EQ_STR(test, render(draw_time, -1), "1970-01-01 02:00");
    CHECK_EQ_STR(test, render(draw_time, INT64_MAX), "2199-12-31 02:00");
}

static void t_money_is_euro_with_two_decimals(ctest_t *test) {
    CHECK_EQ_STR(test, render(draw_eur, 4000), "40.00 EUR");
    CHECK_EQ_STR(test, render(draw_eur, -5), "-0.05 EUR");
    CHECK_EQ_STR(test, render(draw_bare, 12345), "123.45");
    CHECK_EQ_STR(test, render(draw_eur, INT64_MIN), "-92233720368547758.08 EUR");
}

static void t_the_not_shown_line_names_its_offset(ctest_t *test) {
    CHECK_EQ_STR(test, render(draw_not_shown, 7), "7 more not shown; call again with offset 57.\n");
}

static void t_an_account_is_decimal_when_the_upper_bytes_are_zero(ctest_t *test) {
    CHECK_EQ_STR(test, render(draw_account, 42), "42");
}

static void t_sums_saturate_and_the_limit_keeps_the_reserve(ctest_t *test) {
    CHECK_EQ_I64(test, bank_lines_sum(INT64_MAX, 1), INT64_MAX);
    CHECK_EQ_I64(test, bank_lines_sum(INT64_MIN, -1), INT64_MIN);
    CHECK_EQ_I64(test, bank_lines_sum(5, -7), -2);
    CHECK_EQ_U64(test, bank_lines_limit(10), 10u + BANK_LINES_TEXT_BUDGET - BANK_LINES_NOT_SHOWN_RESERVE);
    CHECK_EQ_I64(test, bank_lines_clamped_day(INT64_MAX), BANK_LINES_LAST_DAY);
    CHECK_EQ_I64(test, bank_lines_clamped_moment(INT64_MIN), 0);
}

CTEST_SUITE("bank_lines_text",
            {"a_day_is_written_as_a_date_and_clamped", t_a_day_is_written_as_a_date_and_clamped},
            {"a_moment_is_written_in_local_time_and_clamped", t_a_moment_is_written_in_local_time_and_clamped},
            {"money_is_euro_with_two_decimals", t_money_is_euro_with_two_decimals},
            {"the_not_shown_line_names_its_offset", t_the_not_shown_line_names_its_offset},
            {"an_account_is_decimal_when_the_upper_bytes_are_zero", t_an_account_is_decimal_when_the_upper_bytes_are_zero},
            {"sums_saturate_and_the_limit_keeps_the_reserve", t_sums_saturate_and_the_limit_keeps_the_reserve})
