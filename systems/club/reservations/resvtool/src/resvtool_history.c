#include "systems/club/reservations/resvtool/src/resvtool_internal.h"

static void put_kind(core_buf_t *text, const resv_request_t *request) {
    if (request->kind == RESV_UPDATE) {
        resvtool_put(text, "update ");
        resvtool_put_fields(text, request->fields);
    } else if (request->kind == RESV_CANCEL) {
        resvtool_put(text, "cancel");
    } else if (request->kind == RESV_REINSTATE) {
        resvtool_put(text, "reinstate");
    } else {
        resvtool_put(text, "book");
    }
}

static void put_state(core_buf_t *text, const resv_change_t *change) {
    if (change->state == RESV_CHANGE_WAITING) {
        resvtool_put(text, "waiting");
    } else if (change->state == RESV_CHANGE_APPLIED) {
        resvtool_put(text, "applied");
    } else {
        resvtool_put(text, "failed: ");
        resvtool_put_padded(text, change->reason, RESV_REASON_BYTES);
    }
}

static void put_change_line(const resvtool_run_t *run, const resv_change_t *change) {
    resvtool_put(run->text, "change ");
    resvtool_put_number(run->text, change->request.change);
    resvtool_put(run->text, " | ");
    resvtool_put_time(run->text, change->request.at_utc);
    resvtool_put(run->text, " | ");
    resvtool_put_person(run, change->request.person);
    resvtool_put(run->text, " | ");
    put_kind(run->text, &change->request);
    resvtool_put(run->text, " | ");
    put_state(run->text, change);
    resvtool_put(run->text, "\n");
}

void resvtool_put_history(const resvtool_run_t *run, const uint8_t id[CLUB_ID_BYTES]) {
    const resv_change_t **history = run->ctx->history;
    size_t total = resv_history(run->core, id, history, RESV_CHANGES_CAP), first = 0, at;
    if (total > RESV_CHANGES_CAP) total = RESV_CHANGES_CAP;
    resvtool_put(run->text, "history: ");
    if (total == 0) {
        resvtool_put(run->text, "none\n");
        return;
    }
    resvtool_put_count(run->text, total, "change", "changes");
    resvtool_put(run->text, "\n");
    if (total > RESVTOOL_HISTORY_CAP) {
        first = total - RESVTOOL_HISTORY_CAP;
        resvtool_put_number(run->text, first);
        resvtool_put(run->text, " older not shown.\n");
    }
    for (at = first; at < total; at++) put_change_line(run, history[at]);
}
