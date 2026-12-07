#include <stdbool.h>
#include <stdint.h>

#include "systems/money/bank/bank_ask/src/bank_ask_glue.h"

static const char *const bank_ask_list_names[] = {"status", "request_id", "offset"};

typedef struct bank_ask_status_word {
    const char *word;
    uint8_t status;
} bank_ask_status_word;

static const bank_ask_status_word bank_ask_status_words[] = {
    {"open", BANK_LIST_OPEN},
    {"paid", BANK_LIST_PAID},
    {"cancelled", BANK_LIST_CANCELLED},
    {"all", BANK_LIST_ALL},
};

static const char bank_ask_status_text[] = "status: give open, paid, cancelled or all.";

static const args_field bank_ask_status_field = {.name = "status", .missing = NULL, .wrong = bank_ask_status_text,
                                                 .bad = NULL, .low = 0, .high = 0};

static const args_field bank_ask_shown_request_field = {.name = "request_id", .missing = NULL,
                                                        .wrong = "request_id: give a whole number from 1 to 2048.",
                                                        .bad = NULL, .low = 1, .high = BANK_REQUESTS_MAX};

static const args_field bank_ask_list_offset_field = {.name = "offset", .missing = NULL,
                                                      .wrong = "offset: give a whole number from 0 to 2048.",
                                                      .bad = NULL, .low = 0, .high = BANK_REQUESTS_MAX};

static void bank_ask_status(const bank_ask_run *run, uint8_t *status) {
    core_str_t word = {NULL, 0};
    if (args_string(run->reader, &bank_ask_status_field, &word) != ARGS_GIVEN) return;
    for (size_t index = 0; index < sizeof bank_ask_status_words / sizeof bank_ask_status_words[0]; index++) {
        if (core_str_eq(word, core_str_from_cstr(bank_ask_status_words[index].word))) {
            *status = bank_ask_status_words[index].status;
            return;
        }
    }
    args_fail(run->reader, bank_ask_status_text);
}

void bank_ask_list_requests(const bank_ask_run *run) {
    bank_answered_requests answered = {.outcome = BANK_OUTCOME_READ, .status = BANK_LIST_OPEN};
    uint64_t offset = 0;
    bank_ask_known(run, bank_ask_list_names, 3);
    bank_ask_status(run, &answered.status);
    answered.request = bank_ask_request_id(run, &bank_ask_shown_request_field);
    (void)args_u64(run->reader, &bank_ask_list_offset_field, &offset);
    if (bank_ask_refused(run)) return;
    answered.offset = (uint32_t)offset;
    bank_ask_answer_requests(run, &answered, (core_str_t){NULL, 0});
}
