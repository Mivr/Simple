#include <string.h>

#include "systems/club/d1/d1wire/src/d1wire_internal.h"

enum { HTTP_OK = 200, NO_CODE = -1 };

typedef struct {
    uint8_t verdict;
    const char *reason;
} judged_t;

static const char no_such_row[] = "website: no such row";
static const char row_cancelled[] = "website: reservation is cancelled";
static const char did_not_take[] = "website: change did not take effect";

static club_net_outcome_t finish_page(d1_walk_t *walk, uint8_t *done_arg) {
    d1_done_page_t done;
    uint16_t gap_type = walk->operation == D1_OP_EVENTS ? CAL_DROP_EVENT_GAP : CAL_DROP_SERIES_GAP;
    memset(&done, 0, sizeof done);
    done.verdict = D1_DONE_ROWS;
    if (walk->rows >= walk->limit && !walk->last_good) return CLUB_NET_BAD_ANSWER;
    if (walk->rows < walk->limit && walk->operation != D1_OP_RESV_ALL && !d1_sweep_end(walk, gap_type, &done.verdict)) {
        return CLUB_NET_BAD_ANSWER;
    }
    done.flags = walk->flags;
    done.rows = walk->rows;
    done.skipped = walk->skipped;
    memcpy(done.last_row, walk->last_row, D1_ID_BYTES);
    memcpy(done.last_issued, walk->after_issued, D1_ID_BYTES);
    memcpy(done_arg, &done, sizeof done);
    return CLUB_NET_OK;
}

static club_net_outcome_t finish_changed(const d1_walk_t *walk, uint8_t *done_arg) {
    d1_done_changed_t done;
    memset(&done, 0, sizeof done);
    done.verdict = D1_DONE_ROWS;
    done.rows = walk->rows;
    done.skipped = walk->skipped;
    if (walk->rows > 0) {
        done.last_ms = walk->last_ms;
        memcpy(done.last_id, walk->last_row, D1_ID_BYTES);
    }
    memcpy(done_arg, &done, sizeof done);
    return CLUB_NET_OK;
}

static club_net_outcome_t finish_missing(d1_walk_t *walk, uint8_t *done_arg) {
    d1_done_missing_t done;
    resv_id_t drop;
    memset(&done, 0, sizeof done);
    done.verdict = D1_DONE_ROWS;
    done.rows = walk->rows;
    if (walk->ids_over || walk->n_ids > D1_MISSING_DROP_MAX) {
        done.refused = 1;
    } else {
        for (size_t pos = 0; pos < walk->n_ids; pos++) {
            memcpy(drop.id, walk->ids[pos], D1_ID_BYTES);
            if (!d1_issue(walk, RESV_DROP, &drop, sizeof drop)) return CLUB_NET_BAD_ANSWER;
        }
        done.dropped = walk->n_ids;
    }
    memcpy(done_arg, &done, sizeof done);
    return CLUB_NET_OK;
}

static bool settle(d1_walk_t *walk, uint8_t verdict, const char *reason) {
    d1_arg_change_t arg;
    resv_outcome_t outcome;
    size_t len = 0;
    memcpy(&arg, walk->arg, sizeof arg);
    memset(&outcome, 0, sizeof outcome);
    outcome.change = arg.change;
    if (verdict == D1_DONE_APPLIED) return d1_issue(walk, RESV_APPLY, &outcome, sizeof outcome);
    if (verdict != D1_DONE_FAILED) return true;
    while (len < sizeof outcome.reason && reason[len] != '\0') len++;
    memcpy(outcome.reason, reason, len);
    return d1_issue(walk, RESV_FAIL, &outcome, sizeof outcome);
}

static club_net_outcome_t finish_change(d1_walk_t *walk, uint8_t verdict, const char *reason, uint8_t *done_arg) {
    d1_done_change_t done;
    d1_arg_change_t arg;
    memcpy(&arg, walk->arg, sizeof arg);
    if (!settle(walk, verdict, reason)) return CLUB_NET_BAD_ANSWER;
    memset(&done, 0, sizeof done);
    done.verdict = verdict;
    done.change = arg.change;
    memcpy(done_arg, &done, sizeof done);
    return CLUB_NET_OK;
}

static bool update_shown(const d1_checked_row_t *row, const d1_arg_change_t *arg) {
    if ((arg->fields & RESV_F_TABLE) != 0 && memcmp(row->table, arg->table, RESV_TABLE_BYTES) != 0) return false;
    if ((arg->fields & RESV_F_PARTY) != 0 && row->party != arg->party) return false;
    if ((arg->fields & RESV_F_ARRIVAL) != 0 && row->arrival_min != arg->arrival_min) return false;
    return (arg->fields & RESV_F_NOTES) == 0 || row->notes_hash == arg->notes_hash;
}

static judged_t judge_present(const d1_checked_row_t *row, const d1_arg_change_t *arg) {
    bool active = row->status == RESV_ACTIVE;
    if (arg->kind == RESV_BOOK) return (judged_t){D1_DONE_APPLIED, ""};
    if (!row->valid) return (judged_t){D1_DONE_NOT_APPLIED, ""};
    if (arg->kind == RESV_CANCEL) return (judged_t){active ? D1_DONE_NOT_APPLIED : D1_DONE_APPLIED, ""};
    if (arg->kind == RESV_REINSTATE) return (judged_t){active ? D1_DONE_APPLIED : D1_DONE_NOT_APPLIED, ""};
    if (!active) return (judged_t){D1_DONE_FAILED, row_cancelled};
    return (judged_t){update_shown(row, arg) ? D1_DONE_APPLIED : D1_DONE_NOT_APPLIED, ""};
}

static judged_t judge(const d1_walk_t *walk) {
    d1_arg_change_t arg;
    judged_t judged;
    memcpy(&arg, walk->arg, sizeof arg);
    if (!walk->checked.present) {
        judged = arg.kind == RESV_BOOK ? (judged_t){D1_DONE_NOT_APPLIED, ""} : (judged_t){D1_DONE_FAILED, no_such_row};
    } else {
        judged = judge_present(&walk->checked, &arg);
    }
    if (judged.verdict == D1_DONE_NOT_APPLIED && arg.rounds >= D1_PUSH_ROUNDS_MAX) {
        judged = (judged_t){D1_DONE_FAILED, did_not_take};
    }
    return judged;
}

static club_net_outcome_t finish_push(d1_walk_t *walk, uint16_t http_status, uint8_t *done_arg) {
    char reason[RESV_REASON_BYTES];
    int64_t code = walk->code_ok ? walk->error_code : NO_CODE;
    uint8_t verdict;
    if (http_status == HTTP_OK) {
        return finish_change(walk, walk->changes >= 1 ? D1_DONE_APPLIED : D1_DONE_UNSURE, "", done_arg);
    }
    verdict = d1wire_error_verdict(d1_error_pattern(walk->error_row), code, http_status, walk->kind, reason);
    if (verdict == D1_DONE_NONE) return CLUB_NET_UNREACHABLE;
    return finish_change(walk, verdict, reason, done_arg);
}

club_net_outcome_t d1_finish(d1_walk_t *walk, uint16_t http_status, uint8_t done_arg[CLUB_NET_DONE_ARG_BYTES]) {
    judged_t judged;
    switch (walk->operation) {
    case D1_OP_EVENTS:
    case D1_OP_SERIES:
    case D1_OP_RESV_ALL: return finish_page(walk, done_arg);
    case D1_OP_RESV_CHANGED: return finish_changed(walk, done_arg);
    case D1_OP_RESV_MISSING: return finish_missing(walk, done_arg);
    case D1_OP_CHECK:
        judged = judge(walk);
        return finish_change(walk, judged.verdict, judged.reason, done_arg);
    default: return finish_push(walk, http_status, done_arg);
    }
}
