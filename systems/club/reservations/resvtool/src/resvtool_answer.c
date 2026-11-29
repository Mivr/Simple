#include "systems/club/reservations/resvtool/src/resvtool_internal.h"

typedef struct {
    uint8_t reason;
    const char *line;
} refusal_line_t;

enum { REFUSAL_LINES = 9 };

static const refusal_line_t k_refusal_lines[REFUSAL_LINES] = {
    {RESV_REJECT_NOT_ACTIVE, "the reservation is cancelled."},
    {RESV_REJECT_NOT_CANCELLED, "the reservation is not cancelled."},
    {RESV_REJECT_NO_EVENT, "the event is not in the calendar."},
    {RESV_REJECT_EVENT_ENDED, "the event has ended."},
    {RESV_REJECT_FULL, "the reservation store is full."},
    {RESV_REJECT_CHANGES_FULL, "too many changes are waiting for the website."},
    {RESV_REJECT_TEXTS_FULL, "no room left for texts."},
    {RESV_REJECT_BAD_TABLE, "the table id is not valid."},
    {RESV_REJECT_BAD_ARRIVAL, "arrival must be between 00:00 and 23:59."},
};

static const char *const k_text_words[RESV_TEXT_FIELDS] = {"guest name", "phone", "email", "notes", "reason"};

static void put_table_taken(const resvtool_run_t *run, const resvtool_ask_t *ask) {
    resv_view_t view;
    const char *table = ask->request.table;
    if ((ask->request.fields & RESV_F_TABLE) == 0 && resv_view(run->core, ask->request.resv, &view)) {
        table = view.core.table;
    }
    resvtool_put(run->text, "Refused: table ");
    resvtool_put_padded(run->text, table, RESV_TABLE_BYTES);
    resvtool_fail(run, " is taken at this event.");
}

static void put_unknown(const resvtool_run_t *run, const resvtool_ask_t *ask) {
    resv_view_t view;
    bool not_booked = resv_view(run->core, ask->request.resv, &view) && view.core.status == RESV_NOT_BOOKED;
    resvtool_refusal(run, not_booked ? "the reservation is not booked." : "no such reservation.");
}

void resvtool_refuse_party(const resvtool_run_t *run) {
    resvtool_put(run->text, "Refused: party size must be ");
    resvtool_put_number(run->text, RESV_PARTY_MIN);
    resvtool_put(run->text, " to ");
    resvtool_put_number(run->text, RESV_PARTY_MAX);
    resvtool_fail(run, ".");
}

void resvtool_put_refusal_line(const resvtool_run_t *run, const resvtool_ask_t *ask, const resv_rejected_t *rejected) {
    size_t at;
    if (rejected->reason == RESV_REJECT_TABLE_TAKEN) {
        put_table_taken(run, ask);
        return;
    }
    if (rejected->reason == RESV_REJECT_UNKNOWN) {
        put_unknown(run, ask);
        return;
    }
    if (rejected->reason == RESV_REJECT_BAD_PARTY) {
        resvtool_refuse_party(run);
        return;
    }
    for (at = 0; at < REFUSAL_LINES; at++) {
        if (k_refusal_lines[at].reason != rejected->reason) continue;
        resvtool_refusal(run, k_refusal_lines[at].line);
        return;
    }
    resvtool_put(run->text, "Refused: the change is not valid (code ");
    resvtool_put_number(run->text, rejected->reason);
    resvtool_fail(run, ").");
}

static void put_text_failure(const resvtool_run_t *run, const resvtool_result_t *result) {
    bool refused = result->texts == RESVTOOL_TEXT_REFUSED;
    resvtool_put(run->text, refused ? "Refused: the " : "the ");
    resvtool_put(run->text, k_text_words[result->text_field - 1u]);
    resvtool_put(run->text, " could not be stored");
    if (refused) {
        resvtool_put(run->text, " (code ");
        resvtool_put_number(run->text, result->rejected.reason);
        resvtool_put(run->text, ")");
    }
    resvtool_fail(run, "; the change will not be sent.");
}

void resvtool_answer(const resvtool_run_t *run, const resvtool_ask_t *ask, const resvtool_result_t *result) {
    if (result->outcome == RESVTOOL_NOT_RECORDED) {
        resvtool_fail(run, "the change could not be recorded");
        return;
    }
    if (result->outcome == RESVTOOL_REFUSED) {
        resvtool_put_refusal_line(run, ask, &result->rejected);
        if (ask->request.kind != RESV_BOOK) resvtool_put_block(run, ask->request.resv);
        return;
    }
    if (result->texts != RESVTOOL_TEXTS_SENT) {
        put_text_failure(run, result);
    } else {
        resvtool_put(run->text, "Requested; not yet on the website.\n");
    }
    resvtool_put_block(run, result->requested.resv);
}

void resvtool_ask_and_answer(const resvtool_run_t *run, resvtool_ask_t *ask) {
    resvtool_result_t result = resvtool_ask(run, ask);
    resvtool_answer(run, ask, &result);
}
