#include <string.h>

#include "systems/outside/d1/d1_parse/src/d1_parse_rules.h"

enum { NO_CODE = -1 };

typedef struct judged {
    uint8_t verdict;
    const char *reason;
} judged;

static const char no_such_row[] = "website: no such row";
static const char row_cancelled[] = "website: reservation is cancelled";
static const char did_not_take[] = "website: change did not take effect";

static uint8_t finish_page(d1_parse_walker *walker, uint8_t *done) {
    const d1_parse_page *page = &walker->page;
    d1_done_page result;
    int gap = walker->operation == D1_OP_EVENTS ? D1_PARSE_PUT_EVENT_GAP : D1_PARSE_PUT_SERIES_GAP;
    memset(&result, 0, sizeof result);
    result.verdict = D1_DONE_ROWS;
    if (page->rows >= page->limit && !page->last_good) return OUTCALL_OUTCOME_BAD_ANSWER;
    if (page->rows < page->limit && walker->operation != D1_OP_RESV_ALL &&
        !d1_parse_sweep_end(walker, gap, &result.verdict)) {
        return OUTCALL_OUTCOME_BAD_ANSWER;
    }
    result.flags = page->flags;
    result.rows = page->rows;
    result.skipped = page->skipped;
    memcpy(result.last_row, page->last_row, D1_ID_BYTES);
    memcpy(result.last_issued, page->after_issued, D1_ID_BYTES);
    memcpy(done, &result, sizeof result);
    return OUTCALL_OUTCOME_OK;
}

static uint8_t finish_changed(const d1_parse_walker *walker, uint8_t *done) {
    d1_done_changed result;
    memset(&result, 0, sizeof result);
    result.verdict = D1_DONE_ROWS;
    result.rows = walker->page.rows;
    result.skipped = walker->page.skipped;
    if (walker->page.rows > 0) {
        result.last_ms = walker->page.last_ms;
        memcpy(result.last_id, walker->page.last_row, D1_ID_BYTES);
    }
    memcpy(done, &result, sizeof result);
    return OUTCALL_OUTCOME_OK;
}

static uint8_t finish_missing(d1_parse_walker *walker, uint8_t *done) {
    d1_done_missing result;
    memset(&result, 0, sizeof result);
    result.verdict = D1_DONE_ROWS;
    result.rows = walker->page.rows;
    if (walker->page.ids_over || walker->page.id_count > D1_PARSE_MISSING_DROP_MAX) {
        result.refused = 1;
    } else {
        if (!d1_parse_drops(walker)) return OUTCALL_OUTCOME_BAD_ANSWER;
        result.dropped = walker->page.id_count;
    }
    memcpy(done, &result, sizeof result);
    return OUTCALL_OUTCOME_OK;
}

static uint8_t finish_change(const d1_parse_walker *walker, judged decided, uint8_t *done) {
    d1_done_change result;
    d1_arg_change arg;
    size_t len = 0;
    memcpy(&arg, walker->arg, sizeof arg);
    memset(&result, 0, sizeof result);
    result.verdict = decided.verdict;
    result.change = arg.change;
    while (len < D1_PARSE_REASON_BYTES && decided.reason[len] != '\0') len++;
    if (decided.verdict == D1_DONE_FAILED) memcpy(result.reserved_tail, decided.reason, len);
    memcpy(done, &result, sizeof result);
    return OUTCALL_OUTCOME_OK;
}

static bool update_shown(const d1_parse_checked *row, const d1_arg_change *arg) {
    if ((arg->fields & RESERVATIONS_CHANGE_TABLE) != 0 && memcmp(row->table, arg->table, D1_TABLE_BYTES) != 0) {
        return false;
    }
    if ((arg->fields & RESERVATIONS_CHANGE_PARTY) != 0 && row->party != arg->party) return false;
    if ((arg->fields & RESERVATIONS_CHANGE_ARRIVAL) != 0 && row->arrival_min != arg->arrival_min) return false;
    return (arg->fields & RESERVATIONS_CHANGE_NOTES) == 0 || row->notes_hash == arg->notes_hash;
}

static judged judge_present(const d1_parse_checked *row, const d1_arg_change *arg) {
    bool active = row->status == RESERVATIONS_STATUS_ACTIVE;
    if (arg->kind == RESERVATIONS_KIND_BOOK) return (judged){D1_DONE_APPLIED, ""};
    if (!row->valid) return (judged){D1_DONE_NOT_APPLIED, ""};
    if (arg->kind == RESERVATIONS_KIND_CANCEL) return (judged){active ? D1_DONE_NOT_APPLIED : D1_DONE_APPLIED, ""};
    if (arg->kind == RESERVATIONS_KIND_REINSTATE) return (judged){active ? D1_DONE_APPLIED : D1_DONE_NOT_APPLIED, ""};
    if (!active) return (judged){D1_DONE_FAILED, row_cancelled};
    return (judged){update_shown(row, arg) ? D1_DONE_APPLIED : D1_DONE_NOT_APPLIED, ""};
}

static judged judge(const d1_parse_walker *walker) {
    d1_arg_change arg;
    judged decided;
    memcpy(&arg, walker->arg, sizeof arg);
    if (!walker->checked.present) {
        decided = arg.kind == RESERVATIONS_KIND_BOOK ? (judged){D1_DONE_NOT_APPLIED, ""}
                                                     : (judged){D1_DONE_FAILED, no_such_row};
    } else {
        decided = judge_present(&walker->checked, &arg);
    }
    if (decided.verdict == D1_DONE_NOT_APPLIED && arg.rounds >= D1_PARSE_PUSH_ROUNDS_MAX) {
        decided = (judged){D1_DONE_FAILED, did_not_take};
    }
    return decided;
}

static uint8_t finish_push(const d1_parse_walker *walker, uint16_t http_status, uint8_t *done) {
    const d1_parse_envelope *envelope = &walker->envelope;
    char reason[D1_PARSE_REASON_BYTES];
    int64_t code = envelope->code_ok ? envelope->error_code : NO_CODE;
    uint8_t verdict;
    if (http_status == D1_PARSE_HTTP_OK) {
        return finish_change(walker, (judged){envelope->changes >= 1 ? D1_DONE_APPLIED : D1_DONE_UNSURE, ""}, done);
    }
    verdict = d1_parse_error_verdict(envelope->error_row, code, http_status, reason);
    if (verdict == D1_DONE_NONE) return OUTCALL_OUTCOME_UNREACHABLE;
    return finish_change(walker, (judged){verdict, reason}, done);
}

uint8_t d1_parse_finish(d1_parse_walker *walker, uint16_t http_status, uint8_t done[D1_DONE_BYTES]) {
    uint16_t operation = walker->operation;
    if (operation == D1_OP_EVENTS || operation == D1_OP_SERIES || operation == D1_OP_RESV_ALL) {
        return finish_page(walker, done);
    }
    if (operation == D1_OP_RESV_CHANGED) return finish_changed(walker, done);
    if (operation == D1_OP_RESV_MISSING) return finish_missing(walker, done);
    if (operation == D1_OP_CHECK) return finish_change(walker, judge(walker), done);
    return finish_push(walker, http_status, done);
}
