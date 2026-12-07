#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/outside/d1/d1_sync/tests/d1_sync_bench.h"

enum { ID_MARK = 0x5A };

static const char refused_reason[] = "Invented: the site refused the change";

static bool above(int64_t row_ms, uint32_t tag, int64_t key_ms, uint32_t key_tag) {
    return row_ms > key_ms || (row_ms == key_ms && tag > key_tag);
}

static uint32_t next_above(int64_t key_ms, uint32_t key_tag) {
    const scene_site *site = scene_world();
    uint32_t best = 0;
    for (uint32_t tag = 1; tag <= site->rows; tag++) {
        if (!above(site->row_ms[tag], tag, key_ms, key_tag)) continue;
        if (best == 0 || above(site->row_ms[best], best, site->row_ms[tag], tag)) best = tag;
    }
    return best;
}

static void changed_page(const scene_call *call, d1_ended *ended) {
    d1_arg_changed arg;
    d1_done_changed done;
    uint32_t key_tag;
    int64_t key_ms;
    memcpy(&arg, call->arg, sizeof arg);
    memset(&done, 0, sizeof done);
    done.verdict = D1_DONE_ROWS;
    key_ms = arg.from_ms;
    key_tag = arg.from_id[0] == ID_MARK ? arg.from_id[1] : 0u;
    for (uint32_t tag = next_above(key_ms, key_tag); tag != 0 && done.rows < D1_SYNC_RESV_PAGE;
         tag = next_above(key_ms, key_tag)) {
        key_ms = scene_world()->row_ms[tag];
        key_tag = tag;
        done.rows++;
        (void)d1_sync_bench_mirror((uint8_t)tag, key_ms / 1000, BENCH_PARTY);
    }
    done.last_ms = key_ms;
    if (done.rows > 0) d1_sync_bench_id((uint8_t)key_tag, done.last_id);
    memcpy(ended->done, &done, sizeof done);
}

static void all_page(const scene_call *call, d1_ended *ended) {
    d1_arg_page arg;
    d1_done_page done;
    uint32_t start, rows = scene_world()->rows;
    memcpy(&arg, call->arg, sizeof arg);
    start = (uint32_t)arg.page * D1_SYNC_RESV_PAGE;
    rows = rows > start ? rows - start : 0u;
    done = bench_page_done(D1_DONE_ROWS, (uint16_t)(rows < D1_SYNC_RESV_PAGE ? rows : D1_SYNC_RESV_PAGE), 1);
    d1_sync_bench_id((uint8_t)(start + done.rows), done.last_row);
    memcpy(ended->done, &done, sizeof done);
}

static void listing(d1_ended *ended) {
    d1_done_page done = bench_page_done(D1_DONE_ROWS, (uint16_t)scene_world()->calendar, BENCH_EVENT_TAG);
    memcpy(ended->done, &done, sizeof done);
}

static void verdict(d1_ended *ended, uint8_t verdict_code, uint32_t change) {
    d1_done_change done = bench_change_done(verdict_code, change);
    if (verdict_code == D1_DONE_FAILED) memcpy(done.reserved_tail, refused_reason, sizeof refused_reason - 1u);
    memcpy(ended->done, &done, sizeof done);
}

static void write_change(scene_site *site, uint32_t change, d1_ended *ended) {
    if (site->timeouts_that_land > 0) {
        site->timeouts_that_land--;
        site->applied_change = change;
        ended->outcome = OUTCALL_OUTCOME_TIMEOUT;
    } else if (site->timeouts_that_fail > 0) {
        site->timeouts_that_fail--;
        ended->outcome = OUTCALL_OUTCOME_TIMEOUT;
    } else if (site->unsure_writes > 0) {
        site->unsure_writes--;
        verdict(ended, D1_DONE_UNSURE, change);
    } else {
        site->applied_change = change;
        verdict(ended, D1_DONE_APPLIED, change);
    }
}

static void change_call(const scene_call *call, d1_ended *ended) {
    scene_site *site = scene_world();
    d1_arg_change arg;
    memcpy(&arg, call->arg, sizeof arg);
    if (call->operation == D1_OP_PUSH) {
        write_change(site, arg.change, ended);
        return;
    }
    verdict(ended, site->applied_change == arg.change ? D1_DONE_APPLIED : D1_DONE_NOT_APPLIED, arg.change);
}

void scene_site_answer(const scene_call *call, d1_ended *ended) {
    memset(ended, 0, sizeof *ended);
    ended->call = call->call;
    ended->operation = call->operation;
    ended->outcome = OUTCALL_OUTCOME_OK;
    ended->http_status = HTTP_OK;
    ended->done[0] = D1_DONE_ROWS;
    if (call->operation == D1_OP_RESV_CHANGED) changed_page(call, ended);
    if (call->operation == D1_OP_RESV_ALL) all_page(call, ended);
    if (call->operation == D1_OP_EVENTS || call->operation == D1_OP_SERIES) listing(ended);
    if (call->operation == D1_OP_CHECK || call->operation == D1_OP_PUSH) change_call(call, ended);
}

void d1_sync_scene_settle(const scene_call *call, const d1_ended *ended) {
    reservations_outcome outcome;
    d1_done_change done;
    memcpy(&done, ended->done, sizeof done);
    if (call->operation != D1_OP_CHECK && call->operation != D1_OP_PUSH) return;
    if (ended->outcome != OUTCALL_OUTCOME_OK) return;
    memset(&outcome, 0, sizeof outcome);
    memcpy(&outcome.change, call->arg, sizeof outcome.change);
    if (done.verdict == D1_DONE_APPLIED) {
        (void)bench_settled(OUTSIDE_FOREIGN_RESERVATIONS_APPLIED, outcome.change, NULL);
        scene_fold(&reservations_apply_entry, &outcome, BENCH_NOW);
    } else if (done.verdict == D1_DONE_FAILED) {
        (void)bench_settled(OUTSIDE_FOREIGN_RESERVATIONS_FAILED, outcome.change, refused_reason);
        scene_fold(&reservations_fail_entry, &outcome, BENCH_NOW);
    }
}
