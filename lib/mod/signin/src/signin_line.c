#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/keyset/keyset.h"
#include "lib/mod/signin/src/signin_rules.h"
#include "lib/view/caller/caller.h"

static const char log_head[] = "clubd: access log verdict=";
static const char enforce_head[] = "clubd: access enforce verdict=";

static void put_text(core_buf_t *line, const char *text) {
    core_buf_put_str(line, core_str_from_cstr(text));
}

static void put_signed(core_buf_t *line, int64_t value) {
    if (value < 0) {
        core_buf_put_char(line, '-');
        core_buf_put_u64(line, (uint64_t)0 - (uint64_t)value);
        return;
    }
    core_buf_put_u64(line, (uint64_t)value);
}

static void put_kid(core_buf_t *line, core_str_t kid) {
    put_text(line, " kid=");
    if (kid.len > 0u && kid.len <= HTTP_KID_MAX && keyset_kid_ok(kid)) {
        core_buf_put_str(line, kid);
        return;
    }
    core_buf_put_char(line, '-');
}

static void put_exp_in(core_buf_t *line, const caller_check *check, int64_t time_us) {
    bool read = (check->times & SIGNIN_TIMES_EXP) != 0u;
    bool fits = check->exp_utc >= INT64_MIN / 2 && check->exp_utc <= INT64_MAX / 2;
    put_text(line, " exp_in=");
    if (read && fits && time_us != INT64_MIN) {
        put_signed(line, check->exp_utc - signin_whole_seconds(time_us));
        return;
    }
    core_buf_put_char(line, '-');
}

static const char *identity_words(const caller_check *check) {
    if (check->verdict != SIGNIN_VERDICT_OK) return " email=no suppressed=";
    if (check->identity == SIGNIN_IDENTITY_READER || check->identity == SIGNIN_IDENTITY_SERVICE) {
        return " email=no service=yes suppressed=";
    }
    return check->identity == SIGNIN_IDENTITY_EMAIL ? " email=yes suppressed=" : " email=no suppressed=";
}

bool signin_line_write(const signin_line_input *input, core_buf_t *line) {
    const caller_check *check = input->check;
    put_text(line, check->mode == SIGNIN_MODE_LOG ? log_head : enforce_head);
    put_text(line, caller_verdict_word(check->verdict));
    put_kid(line, input->kid);
    put_exp_in(line, check, input->time_us);
    put_text(line, identity_words(check));
    core_buf_put_u64(line, input->suppressed);
    return !core_buf_overflow(line);
}
