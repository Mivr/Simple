#include <string.h>

#include "systems/club/pos/postool/src/postool_internal.h"

typedef enum {
    ANSWER_NONE = 0,
    ANSWER_CHANGED,
    ANSWER_REJECTED,
    ANSWER_DROPPED
} answer_kind_t;

typedef struct {
    answer_kind_t kind;
    uint32_t key;
    pos_rejected_t rejected;
} answer_t;

static void put_words(core_buf_t *text, const char *words) {
    core_buf_put_str(text, core_str_from_cstr(words));
}

static void read_fact(const ev_t *fact, uint32_t subject, answer_t *answer) {
    pos_change_set_t change;
    pos_key_t dropped;
    if (ev_get(fact, pos_type(POS_REJECTED), &answer->rejected, sizeof answer->rejected)) {
        answer->kind = ANSWER_REJECTED;
    } else if (ev_get(fact, pos_type(POS_CHANGE_SET), &change, sizeof change)) {
        answer->kind = ANSWER_CHANGED;
        answer->key = change.key;
    } else if (subject != 0 && ev_get(fact, pos_type(POS_ITEM_DROPPED), &dropped, sizeof dropped) &&
               dropped.key == subject) {
        answer->kind = ANSWER_DROPPED;
        answer->key = dropped.key;
    }
}

static answer_t read_answer(const ev_t *facts, size_t count, uint32_t subject) {
    answer_t answer;
    size_t index;
    memset(&answer, 0, sizeof answer);
    for (index = 0; index < count && answer.kind == ANSWER_NONE; index++) read_fact(&facts[index], subject, &answer);
    return answer;
}

static void put_outcome_and_line(postool_call_t *call, const char *outcome, uint32_t key) {
    put_words(call->text, outcome);
    core_buf_put_char(call->text, '\n');
    postool_put_key_line(call->text, call->catalog, key);
}

static void answer(postool_call_t *call, const answer_t *got, const postool_subject_t *subject) {
    if (got->kind == ANSWER_NONE) {
        postool_fail(call, "the catalog did not answer the request");
    } else if (got->kind == ANSWER_CHANGED) {
        put_outcome_and_line(call, "Requested; not yet on the POS.", got->key);
    } else if (got->kind == ANSWER_DROPPED) {
        put_words(call->text, "Removed; the POS had refused to add it, so it never reached the POS.");
    } else if (got->rejected.reason == POS_REJECT_NO_CHANGE) {
        put_outcome_and_line(call, "Unchanged; the product already reads so.", subject->key);
    } else {
        postool_refuse(call, &got->rejected, subject);
    }
}

bool postool_submit(postool_call_t *call, uint16_t type, const void *payload, size_t bytes, size_t *count) {
    ev_t command;
    *count = 0;
    memset(&command, 0, sizeof command);
    if (!ev_put(&command, pos_type(type), payload, bytes) ||
        club_submit(call->env, &command, call->facts, POSTOOL_FACTS_CAP, count) != CLUB_SUBMIT_OK) {
        postool_fail(call, "the catalog could not record the request");
        return false;
    }
    if (*count > POSTOOL_FACTS_CAP) *count = POSTOOL_FACTS_CAP;
    return true;
}

void postool_request(postool_call_t *call, uint16_t type, const void *payload, size_t bytes,
                     const postool_subject_t *subject) {
    answer_t got;
    size_t count = 0;
    if (!postool_submit(call, type, payload, bytes, &count)) return;
    got = read_answer(call->facts, count, subject->key);
    answer(call, &got, subject);
}
