#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/outside/shared/outside_status/tests/outside_status_model.h"

typedef struct model_verdict {
    bool succeeded;
    bool failed;
    uint8_t outcome;
    uint32_t skipped;
} model_verdict;

static int64_t whole_seconds(int64_t time_us) {
    return time_us == INT64_MIN ? 0 : time_us / 1000000;
}

static void model_close(model_adapter *adapter, uint32_t call, int64_t time_us, const model_verdict *verdict) {
    int64_t moment = time_us == INT64_MIN ? adapter->started : whole_seconds(time_us);
    if (adapter->call == 0 || adapter->call != call) return;
    adapter->call = 0;
    if (verdict->succeeded) {
        adapter->last_ok = moment;
        adapter->skipped = (uint64_t)adapter->skipped + verdict->skipped > UINT32_MAX ? UINT32_MAX
                                                                                       : adapter->skipped + verdict->skipped;
    }
    if (verdict->failed) {
        adapter->last_failure = moment;
        adapter->outcome = verdict->outcome;
    }
}

static model_verdict model_icash(const icash_ended *ended) {
    icash_done done;
    model_verdict verdict = {0};
    memcpy(&done, ended->done, sizeof done);
    if (ended->note == 2) return (model_verdict){.failed = true, .outcome = 8};
    if (ended->note == 1) return verdict;
    if (done.answer == 4 || done.answer == 5 || done.answer == 6) return verdict;
    if (done.answer == 3) return (model_verdict){.failed = true, .outcome = 1};
    if (ended->outcome == 0) return (model_verdict){.succeeded = true, .skipped = done.skipped};
    return (model_verdict){.failed = true, .outcome = ended->outcome};
}

static model_verdict model_viva(const viva_ended *ended) {
    viva_done done;
    model_verdict verdict = {0};
    memcpy(&done, ended->done, sizeof done);
    if (ended->note == 1) return (model_verdict){.failed = true, .outcome = 8};
    if (ended->note == 2 || done.answer == 2) return verdict;
    if (ended->outcome == 0) return (model_verdict){.succeeded = true, .skipped = done.skipped};
    return (model_verdict){.failed = true, .outcome = ended->outcome};
}

static bool model_change_failed(uint16_t operation, uint8_t verdict) {
    bool settled = verdict == 3 || verdict == 4;
    if (operation == 6) return !(settled || verdict == 5);
    if (operation == 7) return !(settled || verdict == 6);
    return true;
}

static model_verdict model_d1_answer(const d1_ended *ended) {
    d1_done_page done;
    uint8_t verdict = ended->done[0];
    uint16_t operation = ended->operation;
    model_verdict result = {.outcome = 4};
    memcpy(&done, ended->done, sizeof done);
    if (operation < 1 || operation > 5) {
        result.failed = model_change_failed(operation, verdict);
        return result;
    }
    result.succeeded = true;
    result.failed = verdict != 1;
    if (verdict == 1 && operation != 3) result.skipped = done.skipped;
    return result;
}

static model_verdict model_d1(const d1_ended *ended) {
    bool read = ended->operation >= 1 && ended->operation <= 5;
    if (ended->outcome == 0) return model_d1_answer(ended);
    if (ended->outcome == 1 && ended->http_status == 0) {
        return (model_verdict){.failed = read, .outcome = 8};
    }
    if (ended->outcome == 8) return (model_verdict){.failed = true, .outcome = 8};
    return (model_verdict){.failed = true, .outcome = ended->outcome};
}

static void model_fetch(model_adapter *adapter, const signin_fetch_status *status, int64_t time_us) {
    model_verdict verdict = {0};
    if (status->phase == 1) {
        adapter->call = status->call;
        adapter->started = whole_seconds(time_us);
    } else if (status->phase == 2) {
        verdict = status->outcome == 0 ? (model_verdict){.succeeded = true} : (model_verdict){.failed = true, .outcome = status->outcome};
        model_close(adapter, status->call, time_us, &verdict);
    }
}

static void model_start(model_adapter *adapter, uint32_t call, int64_t time_us) {
    adapter->call = call;
    adapter->started = whole_seconds(time_us);
}

static void model_restart(model_status *model) {
    for (unsigned index = 0; index < OUTSIDE_STATUS_ADAPTERS; index++) {
        model_adapter *adapter = &model->adapters[index];
        model_adapter kept = {.call = adapter->call, .started = adapter->call != 0 ? adapter->started : 0};
        *adapter = kept;
    }
}

static void model_end(model_status *model, uint16_t kind, const unsigned char *bytes, int64_t time_us) {
    icash_ended icash;
    viva_ended viva;
    d1_ended website;
    model_verdict verdict;
    if (kind == ICASH_ENDED) {
        memcpy(&icash, bytes, sizeof icash);
        verdict = model_icash(&icash);
        model_close(&model->adapters[0], icash.call, time_us, &verdict);
    } else if (kind == VIVA_ENDED) {
        memcpy(&viva, bytes, sizeof viva);
        verdict = model_viva(&viva);
        model_close(&model->adapters[3], viva.call, time_us, &verdict);
    } else {
        memcpy(&website, bytes, sizeof website);
        verdict = model_d1(&website);
        model_close(&model->adapters[2], website.call, time_us, &verdict);
    }
}

void outside_status_model_apply(model_status *model, uint16_t kind, const unsigned char *bytes, int64_t time_us) {
    signin_fetch_status status;
    uint32_t call;
    if (kind == EV_KIND_STARTED) {
        model_restart(model);
    } else if (kind == SYNC_SIGNIN_FETCH_STATUS) {
        memcpy(&status, bytes, sizeof status);
        model_fetch(&model->adapters[1], &status, time_us);
    } else if (kind == ICASH_STARTED || kind == D1_STARTED || kind == VIVA_STARTED) {
        memcpy(&call, bytes, sizeof call);
        model_start(&model->adapters[kind == ICASH_STARTED ? 0 : kind == D1_STARTED ? 2 : 3], call, time_us);
    } else {
        model_end(model, kind, bytes, time_us);
    }
}

bool outside_status_model_matches(const model_status *model, const outside_status_status *state) {
    for (unsigned index = 0; index < OUTSIDE_STATUS_ADAPTERS; index++) {
        const model_adapter *expected = &model->adapters[index];
        const outside_status_adapter *found = &state->adapters[index];
        if (found->last_ok_s != expected->last_ok || found->last_failure_s != expected->last_failure) return false;
        if (found->started_s != expected->started || found->call != expected->call) return false;
        if (found->skipped != expected->skipped || found->last_outcome != expected->outcome) return false;
        for (unsigned pad = 0; pad < sizeof found->reserved; pad++) {
            if (found->reserved[pad] != 0) return false;
        }
    }
    return true;
}
