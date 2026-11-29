#include <string.h>

#include "systems/club/d1/d1sync/tests/d1fx.h"

static const char k_no_such_row[] = "website: no such row";
static const char k_did_not_take[] = "website: change did not take effect";

static uint8_t g_mirror_ids[D1_MISSING_PAGE][16];

static bool key_after(const dfx_row_t *row, int64_t k_ms, const uint8_t *id_bytes) {
    if (row->updated_ms != k_ms) return row->updated_ms > k_ms;
    return memcmp(row->core.id, id_bytes, 16) > 0;
}

static bool key_before(const dfx_row_t *row, const dfx_row_t *best) {
    if (row->updated_ms != best->updated_ms) return row->updated_ms < best->updated_ms;
    return memcmp(row->core.id, best->core.id, 16) < 0;
}

static const dfx_row_t *next_by_key(int64_t k_ms, const uint8_t *id_bytes, bool inclusive) {
    const dfx_row_t *best = NULL;
    size_t index;
    for (index = 0; index < dfx_site.n_rows; index++) {
        const dfx_row_t *row = &dfx_site.rows[index];
        bool fits = inclusive ? row->updated_ms >= k_ms : key_after(row, k_ms, id_bytes);
        if (row->gone || !fits) continue;
        if (best == NULL || key_before(row, best)) best = row;
    }
    return best;
}

static void serve_changed(const d1_arg_changed_t *arg, d1_done_changed_t *done) {
    int64_t k_ms = arg->from_ms;
    const uint8_t *id_bytes = arg->from_id;
    bool inclusive = arg->page == 0;
    done->verdict = D1_DONE_ROWS;
    while (done->rows < D1_RESV_PAGE) {
        const dfx_row_t *row = next_by_key(k_ms, id_bytes, inclusive);
        if (row == NULL) break;
        dfx_put_row(row);
        done->rows++;
        done->last_ms = row->updated_ms;
        memcpy(done->last_id, row->core.id, 16);
        k_ms = row->updated_ms;
        id_bytes = done->last_id;
        inclusive = false;
    }
}

static const uint8_t *id_at(uint16_t operation, size_t index) {
    if (operation == D1_OP_RESV_ALL) return dfx_site.rows[index].gone ? NULL : dfx_site.rows[index].core.id;
    if (operation == D1_OP_EVENTS) return dfx_site.events[index].id;
    return dfx_site.series[index].id;
}

static size_t listed(uint16_t operation) {
    if (operation == D1_OP_RESV_ALL) return dfx_site.n_rows;
    return operation == D1_OP_EVENTS ? dfx_site.n_events : dfx_site.n_series;
}

static size_t next_listed(uint16_t operation, const uint8_t after[16]) {
    size_t index, best = SIZE_MAX;
    for (index = 0; index < listed(operation); index++) {
        const uint8_t *id_bytes = id_at(operation, index);
        if (id_bytes == NULL || memcmp(id_bytes, after, 16) <= 0) continue;
        if (best == SIZE_MAX || memcmp(id_bytes, id_at(operation, best), 16) < 0) best = index;
    }
    return best;
}

static void issue_listed(uint16_t operation, size_t index) {
    if (operation == D1_OP_RESV_ALL) dfx_put_row(&dfx_site.rows[index]);
    if (operation == D1_OP_EVENTS) (void)dfx_command(CAL_PUT_EVENT, &dfx_site.events[index], sizeof(cal_event_core_t));
    if (operation == D1_OP_SERIES) (void)dfx_command(CAL_PUT_SERIES, &dfx_site.series[index], sizeof(cal_series_t));
}

static uint16_t page_limit(uint16_t operation) {
    if (operation == D1_OP_EVENTS) return D1_EVENTS_PAGE;
    return operation == D1_OP_SERIES ? D1_SERIES_PAGE : D1_RESV_PAGE;
}

static void put_brand(void) {
    cal_brand_t brand;
    memset(&brand, 0, sizeof brand);
    brand.brand = 1;
    memcpy(brand.name, "Invented Club", 13);
    memcpy(brand.url_base, "https://club.example/events", 27);
    (void)dfx_command(CAL_PUT_BRAND, &brand, sizeof brand);
}

static void serve_page(uint16_t operation, const d1_arg_page_t *arg, d1_done_page_t *done) {
    uint8_t after[16];
    memcpy(after, arg->after_row, 16);
    if (operation == D1_OP_EVENTS && arg->page == 0) put_brand();
    done->verdict = D1_DONE_ROWS;
    done->flags = arg->flags;
    while (done->rows < page_limit(operation)) {
        size_t index = next_listed(operation, after);
        if (index == SIZE_MAX) break;
        issue_listed(operation, index);
        memcpy(after, id_at(operation, index), 16);
        memcpy(done->last_row, after, 16);
        memcpy(done->last_issued, after, 16);
        done->flags |= D1_PAGE_ISSUED_ANY;
        done->rows++;
    }
    if (done->rows < page_limit(operation) && (done->flags & (D1_PAGE_ISSUED_ANY | D1_PAGE_EMPTY_OK)) == 0) {
        done->verdict = D1_DONE_EMPTY_REFUSED;
    }
}

static bool outside_has(const uint8_t id_bytes[16]) {
    size_t index;
    for (index = 0; index < dfx_site.n_rows; index++) {
        if (!dfx_site.rows[index].gone && memcmp(dfx_site.rows[index].core.id, id_bytes, 16) == 0) return true;
    }
    return false;
}

static void serve_missing(const d1_arg_missing_t *arg, d1_done_missing_t *done) {
    size_t total = resv_record_ids(dfx_resv(), arg->from_lowest ? NULL : arg->after, g_mirror_ids, D1_MISSING_PAGE);
    size_t index, gone = 0;
    done->verdict = D1_DONE_ROWS;
    for (index = 0; index < total && memcmp(g_mirror_ids[index], arg->upto, 16) <= 0; index++) {
        if (!outside_has(g_mirror_ids[index])) gone++;
    }
    done->rows = (uint16_t)gone;
    if (gone > D1_MISSING_DROP_MAX) {
        done->refused = 1;
        return;
    }
    for (index = 0; index < total && memcmp(g_mirror_ids[index], arg->upto, 16) <= 0; index++) {
        if (outside_has(g_mirror_ids[index])) continue;
        (void)dfx_command(RESV_DROP, g_mirror_ids[index], 16);
        done->dropped++;
    }
}

static dfx_row_t *row_by_id(const uint8_t id_bytes[16]) {
    size_t index;
    for (index = 0; index < dfx_site.n_rows; index++) {
        if (!dfx_site.rows[index].gone && memcmp(dfx_site.rows[index].core.id, id_bytes, 16) == 0) {
            return &dfx_site.rows[index];
        }
    }
    return NULL;
}

static void settle(uint32_t change, const char *reason) {
    resv_outcome_t outcome;
    memset(&outcome, 0, sizeof outcome);
    outcome.change = change;
    if (reason != NULL) memcpy(outcome.reason, reason, strlen(reason));
    (void)dfx_command(reason == NULL ? RESV_APPLY : RESV_FAIL, &outcome, sizeof outcome);
}

static bool shows(const dfx_row_t *row, const d1_arg_change_t *arg) {
    if ((arg->fields & RESV_F_PARTY) != 0 && row->core.party != arg->party) return false;
    if ((arg->fields & RESV_F_ARRIVAL) != 0 && row->core.arrival_min != arg->arrival_min) return false;
    return (arg->fields & RESV_F_TABLE) == 0 || memcmp(row->core.table, arg->table, RESV_TABLE_BYTES) == 0;
}

static uint8_t serve_check(const d1_arg_change_t *arg) {
    const dfx_row_t *row = row_by_id(arg->resv);
    if (row == NULL) {
        settle(arg->change, k_no_such_row);
        return D1_DONE_FAILED;
    }
    dfx_put_row(row);
    if (shows(row, arg)) {
        settle(arg->change, NULL);
        return D1_DONE_APPLIED;
    }
    if (arg->rounds < D1_PUSH_ROUNDS_MAX) return D1_DONE_NOT_APPLIED;
    settle(arg->change, k_did_not_take);
    return D1_DONE_FAILED;
}

static void write_row(const d1_arg_change_t *arg, int64_t now_utc) {
    dfx_row_t *row = row_by_id(arg->resv);
    if (row == NULL || row->core.status != RESV_ACTIVE) return;
    if ((arg->fields & RESV_F_PARTY) != 0) row->core.party = arg->party;
    if ((arg->fields & RESV_F_ARRIVAL) != 0) row->core.arrival_min = arg->arrival_min;
    if ((arg->fields & RESV_F_TABLE) != 0) memcpy(row->core.table, arg->table, RESV_TABLE_BYTES);
    row->updated_ms = now_utc * 1000;
}

static uint8_t serve_push(const d1_arg_change_t *arg, int64_t now_utc) {
    if (dfx_site.unsure_times > 0) {
        dfx_site.unsure_times--;
        return D1_DONE_UNSURE;
    }
    write_row(arg, now_utc);
    settle(arg->change, NULL);
    return D1_DONE_APPLIED;
}

static void serve_pull(const club_net_wanted_t *wanted, uint8_t done_arg[48]) {
    d1_arg_changed_t changed;
    d1_arg_missing_t missing;
    d1_arg_page_t page;
    d1_done_changed_t changed_done;
    d1_done_missing_t missing_done;
    d1_done_page_t page_done;
    memcpy(&changed, wanted->arg, sizeof changed);
    memcpy(&missing, wanted->arg, sizeof missing);
    memcpy(&page, wanted->arg, sizeof page);
    memset(&changed_done, 0, sizeof changed_done);
    memset(&missing_done, 0, sizeof missing_done);
    memset(&page_done, 0, sizeof page_done);
    if (wanted->op == D1_OP_RESV_CHANGED) {
        serve_changed(&changed, &changed_done);
        memcpy(done_arg, &changed_done, sizeof changed_done);
    } else if (wanted->op == D1_OP_RESV_MISSING) {
        serve_missing(&missing, &missing_done);
        memcpy(done_arg, &missing_done, sizeof missing_done);
    } else {
        serve_page(wanted->op, &page, &page_done);
        memcpy(done_arg, &page_done, sizeof page_done);
    }
}

static void serve_ok(const club_net_wanted_t *wanted, int64_t now_utc, uint8_t done_arg[48]) {
    d1_done_change_t change;
    d1_arg_change_t arg;
    if (wanted->op != D1_OP_CHECK && wanted->op != D1_OP_PUSH) {
        serve_pull(wanted, done_arg);
        return;
    }
    memcpy(&arg, wanted->arg, sizeof arg);
    memset(&change, 0, sizeof change);
    change.change = arg.change;
    change.verdict = wanted->op == D1_OP_CHECK ? serve_check(&arg) : serve_push(&arg, now_utc);
    memcpy(done_arg, &change, sizeof change);
}

static bool fails_now(uint16_t operation) {
    if (dfx_site.fail_times == 0 || (dfx_site.fail_op != 0 && dfx_site.fail_op != operation)) return false;
    dfx_site.fail_times--;
    return true;
}

static bool not_ready(const club_net_wanted_t *wanted) {
    uint32_t change;
    resv_outbound_t out;
    if (wanted->op != D1_OP_CHECK && wanted->op != D1_OP_PUSH) return false;
    memcpy(&change, wanted->arg, sizeof change);
    return !resv_outbound(dfx_resv(), dfx_texts(), change, &out);
}

static void record(const club_net_wanted_t *wanted, const club_net_done_t *done, int64_t now_utc) {
    dfx_call_t *call;
    if (dfx_site.n_calls >= DFX_CALLS_CAP) return;
    call = &dfx_site.calls[dfx_site.n_calls++];
    call->operation = wanted->op;
    call->outcome = done->outcome;
    call->verdict = done->arg[0];
    call->at_utc = now_utc;
    memcpy(call->arg, wanted->arg, sizeof call->arg);
}

static void fail(const club_net_wanted_t *wanted, club_net_done_t *done, int64_t now_utc) {
    done->outcome = dfx_site.fail_outcome;
    done->http_status = dfx_site.fail_status;
    done->retry_after_s = dfx_site.fail_retry_after_s;
    d1_arg_change_t arg;
    memcpy(&arg, wanted->arg, sizeof arg);
    if (dfx_site.fail_lands && wanted->op == D1_OP_PUSH) write_row(&arg, now_utc);
}

club_net_done_t dfx_serve(const club_net_wanted_t *wanted, int64_t now_utc) {
    club_net_done_t done;
    memset(&done, 0, sizeof done);
    done.call = wanted->call;
    done.op = wanted->op;
    done.adapter = wanted->adapter;
    done.now_utc = now_utc;
    if (dfx_site.not_configured || not_ready(wanted)) {
        done.outcome = CLUB_NET_REFUSED;
    } else if (fails_now(wanted->op)) {
        fail(wanted, &done, now_utc);
    } else {
        done.outcome = CLUB_NET_OK;
        done.http_status = 200;
        serve_ok(wanted, now_utc, done.arg);
    }
    record(wanted, &done, now_utc);
    return done;
}
