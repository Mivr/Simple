#include <string.h>

#include "systems/club/pos/postool/src/postool_internal.h"

typedef enum {
    CATEGORY_ANSWER_NONE = 0,
    CATEGORY_ANSWER_CHANGED,
    CATEGORY_ANSWER_REJECTED,
    CATEGORY_ANSWER_DROPPED
} category_answer_kind_t;

typedef struct {
    category_answer_kind_t kind;
    uint32_t group;
    pos_rejected_t rejected;
} category_answer_t;

static void put_words(core_buf_t *text, const char *words) {
    core_buf_put_str(text, core_str_from_cstr(words));
}

static void read_fact(const ev_t *fact, uint32_t subject, category_answer_t *answer) {
    pos_category_change_set_t change;
    pos_group_id_t dropped;
    if (ev_get(fact, pos_type(POS_REJECTED), &answer->rejected, sizeof answer->rejected)) {
        answer->kind = CATEGORY_ANSWER_REJECTED;
    } else if (ev_get(fact, pos_type(POS_CATEGORY_CHANGE_SET), &change, sizeof change)) {
        answer->kind = CATEGORY_ANSWER_CHANGED;
        answer->group = change.group;
    } else if (subject != 0 && ev_get(fact, pos_type(POS_CATEGORY_DROPPED), &dropped, sizeof dropped) &&
               dropped.group == subject) {
        answer->kind = CATEGORY_ANSWER_DROPPED;
        answer->group = dropped.group;
    }
}

static category_answer_t read_answer(const ev_t *facts, size_t count, uint32_t subject) {
    category_answer_t answer;
    size_t index;
    memset(&answer, 0, sizeof answer);
    for (index = 0; index < count && answer.kind == CATEGORY_ANSWER_NONE; index++) {
        read_fact(&facts[index], subject, &answer);
    }
    return answer;
}

static void put_outcome_and_line(postool_call_t *call, const char *outcome, uint32_t group) {
    put_words(call->text, outcome);
    core_buf_put_char(call->text, '\n');
    postool_put_group_line(call->text, call->catalog, group);
}

static void answer(postool_call_t *call, const category_answer_t *got, uint32_t subject) {
    if (got->kind == CATEGORY_ANSWER_NONE) {
        postool_fail(call, "the catalog did not answer the request");
    } else if (got->kind == CATEGORY_ANSWER_CHANGED) {
        put_outcome_and_line(call, "Requested; not yet on the POS.", got->group);
    } else if (got->kind == CATEGORY_ANSWER_DROPPED) {
        put_words(call->text, "Removed; the POS had refused to add it, so it never reached the POS.");
    } else if (got->rejected.reason == POS_REJECT_NO_CHANGE) {
        put_outcome_and_line(call, "Unchanged; the category already reads so.", subject);
    } else if (got->rejected.reason == POS_REJECT_CATEGORY_IN_USE) {
        postool_refuse_in_use(call, subject);
    } else {
        postool_refuse_category(call, &got->rejected, subject);
    }
}

void postool_category_request(postool_call_t *call, uint16_t type, const void *payload, size_t bytes, uint32_t group) {
    category_answer_t got;
    size_t count = 0;
    if (!postool_submit(call, type, payload, bytes, &count)) return;
    got = read_answer(call->facts, count, group);
    answer(call, &got, group);
}
