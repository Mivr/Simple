#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/feedback/feedback_ask/src/feedback_ask_glue.h"

static const char *const feedback_ask_list_names[] = {"status", "kind", "mine", "offset"};
static const char *const feedback_ask_get_names[] = {"id", "comments_from"};

static const char feedback_ask_list_status_text[] =
    "status must be open or one of idea, reported, accepted, confirmed, planned, in_progress, implemented, fixed, "
    "declined, duplicate, withdrawn";

static const char feedback_ask_kind_text[] = "kind must be feature or bug";

static const args_keys feedback_ask_list_keys = {.names = feedback_ask_list_names, .count = 4,
                                                 .echo = ARGS_ECHO_MARK_CUT, .before = "unknown argument ",
                                                 .after = "; the arguments are status, kind, mine and offset"};

static const args_keys feedback_ask_get_keys = {.names = feedback_ask_get_names, .count = 2,
                                                .echo = ARGS_ECHO_MARK_CUT, .before = "unknown argument ",
                                                .after = "; the arguments are id and comments_from"};

static const args_field feedback_ask_status_field = {.name = "status", .missing = NULL,
                                                     .wrong = feedback_ask_list_status_text, .bad = NULL, .low = 0,
                                                     .high = 0};

static const args_field feedback_ask_kind_field = {.name = "kind", .missing = NULL, .wrong = feedback_ask_kind_text,
                                                   .bad = NULL, .low = 0, .high = 0};

static const args_field feedback_ask_mine_field = {.name = "mine", .missing = NULL,
                                                   .wrong = "mine must be true or false", .bad = NULL, .low = 0,
                                                   .high = 0};

static void feedback_ask_list_status(const feedback_ask_run *run, feedback_answered *answered,
                                     requests_filter *filter) {
    core_str_t given = {NULL, 0};
    const feedback_ask_word *found = NULL;
    if (args_string(run->reader, &feedback_ask_status_field, &given) != ARGS_GIVEN) return;
    found = feedback_ask_word_of(given, true);
    if (found == NULL) {
        args_fail(run->reader, feedback_ask_list_status_text);
        return;
    }
    answered->word = found->number;
    filter->statuses = (uint16_t)(found->status == FEEDBACK_ASK_ANY_STATUS ? REQUESTS_OPEN_STATUSES
                                                                            : 1u << found->status);
}

static void feedback_ask_list_kind(const feedback_ask_run *run, feedback_answered *answered,
                                   requests_filter *filter) {
    core_str_t given = {NULL, 0};
    if (args_string(run->reader, &feedback_ask_kind_field, &given) != ARGS_GIVEN) return;
    if (!feedback_ask_kind_of(given, &filter->kind)) {
        args_fail(run->reader, feedback_ask_kind_text);
        return;
    }
    answered->kind = filter->kind;
}

static void feedback_ask_mine(const feedback_ask_run *run, feedback_answered *answered, requests_filter *filter) {
    bool mine = false;
    if (args_bool(run->reader, &feedback_ask_mine_field, &mine) != ARGS_GIVEN || !mine) return;
    if (run->call->ticket.person == 0u) {
        args_fail(run->reader, "mine needs a signed-in person");
        return;
    }
    answered->mine = 1;
    filter->author = run->call->ticket.person;
}

static void feedback_ask_offset(const feedback_ask_run *run, const requests_filter *filter, int64_t *offset) {
    requests_page page = {.skip = 0, .room = 0, .total = 0};
    args_field bounds = {.name = "offset", .low = 0, .high = 0};
    if (args_failing(run->reader)) return;
    (void)requests_list(run->book, filter, NULL, &page);
    if (page.total > 0u) bounds.high = (int64_t)page.total - 1;
    feedback_ask_range(run, &bounds, offset);
}

void feedback_ask_list(const feedback_ask_run *run) {
    feedback_answered answered = {.word = FEEDBACK_WORD_ANY};
    requests_filter filter = {.author = 0, .statuses = 0, .kind = 0, .reserved = 0};
    int64_t offset = 0;
    (void)args_known(run->reader, &feedback_ask_list_keys);
    feedback_ask_list_status(run, &answered, &filter);
    feedback_ask_list_kind(run, &answered, &filter);
    feedback_ask_mine(run, &answered, &filter);
    feedback_ask_offset(run, &filter, &offset);
    if (args_failing(run->reader)) {
        feedback_ask_refuse(run);
        return;
    }
    answered.position = (uint32_t)offset;
    feedback_ask_answer_read(run, &answered);
}

static void feedback_ask_comments_from(const feedback_ask_run *run, uint32_t request, int64_t *from) {
    requests_page page = {.skip = 0, .room = 0, .total = 0};
    args_field bounds = {.name = "comments_from", .low = 1, .high = 1};
    if (args_failing(run->reader)) return;
    (void)requests_comments_of(run->book, request, NULL, &page);
    *from = (int64_t)page.total;
    if (page.total > 0u) bounds.high = (int64_t)page.total;
    feedback_ask_range(run, &bounds, from);
}

void feedback_ask_get(const feedback_ask_run *run) {
    feedback_answered answered = {.word = FEEDBACK_WORD_ANY};
    uint32_t request = 0;
    int64_t from = 0;
    (void)args_known(run->reader, &feedback_ask_get_keys);
    (void)feedback_ask_request(run, &feedback_ask_id_field, &request);
    feedback_ask_comments_from(run, request, &from);
    if (args_failing(run->reader)) {
        feedback_ask_refuse(run);
        return;
    }
    answered.request = request;
    answered.position = (uint32_t)from;
    feedback_ask_answer_read(run, &answered);
}
