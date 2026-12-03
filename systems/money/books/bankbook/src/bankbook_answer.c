#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/books/bankbook/src/bankbook_glue.h"

books_answered bankbook_answered_of(const call_request *call, uint8_t outcome, uint8_t reason) {
    books_answered answered;
    memset(&answered, 0, sizeof answered);
    answered.call = *call;
    answered.outcome = outcome;
    answered.reason = reason;
    return answered;
}

bool bankbook_answer_lines(const bankbook_reply *reply, const books_answered *answered) {
    if (bankbook_emit_answered_lines(reply->out, answered, 0) == NULL) return false;
    ev_commit(reply->out);
    return true;
}

bool bankbook_refuse(const bankbook_reply *reply, const books_bankbook_rejected *rejected) {
    return bankbook_emit_rejected(reply->out, rejected);
}

void bankbook_answer_broken(const bankbook_reply *reply) {
    books_answered broken = bankbook_answered_of(reply->call, BOOKS_OUTCOME_BROKEN, 0);
    (void)bankbook_answer_lines(reply, &broken);
}

void bankbook_lines_broken(const bankbook_reply *reply, const books_submit_lines *request) {
    books_answered_batch answered;
    books_line_result result;
    unsigned char *tail;
    memset(&answered, 0, sizeof answered);
    memset(&result, 0, sizeof result);
    answered.call = request->call;
    answered.statement = request->statement;
    answered.account = request->account;
    answered.line_count = request->line_count;
    answered.outcome = BOOKS_OUTCOME_BROKEN;
    result.outcome = BOOKS_LINE_REFUSED;
    tail = bankbook_emit_answered_batch(reply->out, &answered, (uint32_t)request->line_count * sizeof result);
    if (tail == NULL) return;
    for (uint32_t place = 0; place < request->line_count; place++) {
        memcpy(tail + (size_t)place * sizeof result, &result, sizeof result);
    }
    ev_commit(reply->out);
}
