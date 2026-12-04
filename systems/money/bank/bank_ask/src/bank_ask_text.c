#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/bank/bank_ask/src/bank_ask_glue.h"

enum { BANK_ASK_DAY_TEXT_BYTES = 16 };

void bank_ask_put_day(core_buf_t *text, int64_t day) {
    char shown[BANK_ASK_DAY_TEXT_BYTES];
    int64_t kept = day < 0 ? 0 : day;
    size_t written = 0;
    if (kept > BANK_ASK_SHOWN_DAY_MAX) kept = BANK_ASK_SHOWN_DAY_MAX;
    written = eutime_day_to_text((int32_t)kept, shown, sizeof shown);
    core_buf_put(text, shown, written);
}

void bank_ask_fail_number(args_reader *reader, const char *before, uint64_t number, const char *after) {
    if (args_failing(reader)) return;
    args_fail(reader, before);
    core_buf_put_u64(reader->text, number);
    core_buf_put_str(reader->text, core_str_from_cstr(after));
}

uint32_t bank_ask_request_id(const bank_ask_run *run, const args_field *field) {
    uint64_t request = 0;
    if (args_u64(run->reader, field, &request) != ARGS_GIVEN) return 0;
    if (money_bank_request_of(run->books->bank, (uint32_t)request) != NULL) return (uint32_t)request;
    bank_ask_fail_number(run->reader, "request_id: no request ", request, ".");
    return 0;
}

int32_t bank_ask_day_or_zero(int32_t day) {
    return day >= BANK_DAY_MIN && day <= BANK_DAY_MAX ? day : 0;
}
