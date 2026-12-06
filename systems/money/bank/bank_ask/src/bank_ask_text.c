#include <stdbool.h>
#include <stdint.h>

#include "lib/view/words/words.h"
#include "systems/money/bank/bank_ask/src/bank_ask_glue.h"

void bank_ask_put_day(core_buf_t *text, int64_t day) {
    char shown[WORDS_DATE_BYTES];
    core_buf_put(text, shown, words_date_text(day, shown, sizeof shown));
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
