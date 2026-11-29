#include "lib/fmt/eutime/eutime.h"
#include "systems/club/feedback/reqtool/src/reqtool_internal.h"

enum { MINUTE_S = 60, HOUR_S = 3600, CONTINUATION_MASK = 0xC0, CONTINUATION_BYTE = 0x80 };

static const char person_word[] = "person ";

reqtool_run_t reqtool_start(const void *ctx, core_buf_t *text, bool *is_error) {
    reqtool_run_t run = {ctx, text, is_error};
    *is_error = false;
    return run;
}

bool reqtool_finish(const reqtool_run_t *run) {
    return !core_buf_overflow(run->text);
}

bool reqtool_fail(const reqtool_run_t *run, const char *message) {
    reqtool_put(run->text, message);
    reqtool_put(run->text, "\n");
    *run->is_error = true;
    return false;
}

bool reqtool_fail_arg(const reqtool_run_t *run, const char *name, const char *rest) {
    reqtool_put(run->text, name);
    return reqtool_fail(run, rest);
}

uint32_t reqtool_caller(const reqtool_run_t *run) {
    return run->ctx->env.call->person;
}

int64_t reqtool_now(const reqtool_run_t *run) {
    return run->ctx->env.call->now_utc;
}

void reqtool_put(core_buf_t *text, const char *literal) {
    core_buf_put_str(text, core_str_from_cstr(literal));
}

void reqtool_put_number(core_buf_t *text, uint64_t number) {
    core_buf_put_u64(text, number);
}

void reqtool_put_id(core_buf_t *text, uint32_t id) {
    reqtool_put(text, "R-");
    core_buf_put_u64(text, id);
}

void reqtool_put_date(core_buf_t *text, int64_t utc) {
    char day[EUTIME_DAY_TEXT_BYTES];
    size_t written = eutime_day_to_text(eutime_local_day(utc, CLUB_UTC_OFFSET_S), day, sizeof day);
    core_buf_put(text, day, written);
}

static void put_two_digits(core_buf_t *text, int64_t value) {
    core_buf_put_char(text, (char)('0' + value / 10));
    core_buf_put_char(text, (char)('0' + value % 10));
}

void reqtool_put_time(core_buf_t *text, int64_t utc) {
    int64_t local = utc + eutime_offset_s(utc, CLUB_UTC_OFFSET_S);
    int64_t second_of_day = ((local % REQTOOL_DAY_S) + REQTOOL_DAY_S) % REQTOOL_DAY_S;
    reqtool_put_date(text, utc);
    core_buf_put_char(text, ' ');
    put_two_digits(text, second_of_day / HOUR_S);
    core_buf_put_char(text, ':');
    put_two_digits(text, second_of_day % HOUR_S / MINUTE_S);
}

core_str_t reqtool_utf8_cut(core_str_t text, size_t max) {
    size_t len = text.len;
    if (len <= max) return text;
    len = max;
    while (len > 0 && ((unsigned char)text.ptr[len] & CONTINUATION_MASK) == CONTINUATION_BYTE) len--;
    text.len = len;
    return text;
}

static core_str_t shown_name(const reqtool_run_t *run, uint32_t person) {
    return reqtool_utf8_cut(people_name(run->ctx->people, person), REQTOOL_NAME_SHOWN);
}

static size_t decimal_digits(uint64_t number) {
    size_t digits = 1;
    while (number >= 10) {
        number /= 10;
        digits++;
    }
    return digits;
}

size_t reqtool_name_bytes(const reqtool_run_t *run, uint32_t person) {
    core_str_t name = shown_name(run, person);
    if (name.len > 0) return name.len;
    return sizeof person_word - 1 + decimal_digits(person);
}

void reqtool_put_name(const reqtool_run_t *run, uint32_t person) {
    core_str_t name = shown_name(run, person);
    if (name.len > 0) {
        core_buf_put_str(run->text, name);
        return;
    }
    reqtool_put(run->text, person_word);
    core_buf_put_u64(run->text, person);
}

void reqtool_put_indented(core_buf_t *text, core_str_t lines) {
    size_t at;
    for (at = 0; at < lines.len; at++) {
        core_buf_put_char(text, lines.ptr[at]);
        if (lines.ptr[at] == '\n') reqtool_put(text, "  ");
    }
}

size_t reqtool_indented_bytes(core_str_t lines) {
    size_t at, bytes = lines.len;
    for (at = 0; at < lines.len; at++) {
        if (lines.ptr[at] == '\n') bytes += 2;
    }
    return bytes;
}

void reqtool_put_count(core_buf_t *text, uint64_t count, const char *one, const char *many) {
    core_buf_put_u64(text, count);
    core_buf_put_char(text, ' ');
    reqtool_put(text, count == 1 ? one : many);
}
