#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/signin/fetch/tests/signin_fetch_bench.h"

enum {
    BENCH_AREA_BYTES = 131072,
    BENCH_JOURNAL_BYTES = 8388608,
    BENCH_STEP_BYTES = 131072,
    BENCH_RECORD_BYTES = 70000,
    BENCH_PATH_BYTES = 4,
    BENCH_VERDICT_CLASS = 2,
    BENCH_MODE = 1
};

enum { REFUSER_SLOT_STATUS = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0, REFUSER_SLOT_REQUEST };

const int64_t signin_fetch_bench_t0 = 1767225600000000;
const char signin_fetch_bench_host[] = "keys.team.example";

static _Alignas(8) unsigned char bench_area[BENCH_AREA_BYTES];
static _Alignas(8) unsigned char bench_journal[BENCH_JOURNAL_BYTES];
static _Alignas(8) unsigned char bench_record[BENCH_RECORD_BYTES];
static signin_fetch_scratch bench_scratch;
static outcall_state bench_queue;
static signin_state bench_check;
static fetch_state bench_fetch;
static evtest_kit kit;
static signin_fetch_bench_ledger ledger;
static int64_t bench_clock;
static bool refusing;
static bool opened;
static const unsigned char *blob_bytes;
static uint32_t blob_length;
static unsigned char blob_hash[OUTCALL_HASH_BYTES];

static void refuser_on_status(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    if (refusing) (void)ev_reserve(out, REFUSER_SLOT_REQUEST, sizeof(outcall_request));
}

static const ev_entry *const refuser_slots[] = {&signin_fetch_status_entry, &outcall_request_entry};

static const ev_handler refuser_handlers[] = {
    {.kind = REFUSER_SLOT_STATUS, .least = sizeof(signin_fetch_status), .entry = &signin_fetch_status_entry,
     .handle = refuser_on_status},
};

static const ev_module refuser_module = {
    .name = "signin.refuser", .handlers = refuser_handlers, .handler_count = 1, .slots = refuser_slots,
    .slot_count = sizeof refuser_slots / sizeof refuser_slots[0]};

static const ev_entry *const bench_entries[] = {
    &clock_tick_entry,         &io_line_entry,           &http_received_entry,       &http_refused_entry,
    &signin_issuer_entry,      &signin_keys_wanted_entry, &signin_fetch_now_entry,   &signin_fetch_status_entry,
    &signin_keys_fetched_entry, &outcall_want_entry,     &outcall_go_entry,          &outcall_result_entry,
    &outcall_done_entry,       &outcall_request_entry,   &outcall_answered_entry, &io_blob_stored_entry,
    &clock_wake_entry, &signin_hold_entry};
static const ev_catalog *const bench_libraries[] = {&clock_library, &io_library, &http_library, &signin_library,
                                                    &outcall_library};

static const ev_catalog bench_catalog = {
    .name = "bench.mcp", .scope = 1, .entries = bench_entries,
    .entry_count = sizeof bench_entries / sizeof bench_entries[0], .libraries = bench_libraries,
    .library_count = sizeof bench_libraries / sizeof bench_libraries[0]};

static const ev_instance bench_instances[] = {
    {.module = &outcall_module, .state = &bench_queue, .state_bytes = sizeof bench_queue},
    {.module = &signin_module, .state = &bench_check, .state_bytes = sizeof bench_check},
    {.module = &fetch_module, .state = &bench_fetch, .state_bytes = sizeof bench_fetch},
    {.module = &refuser_module},
};

static const ev_subsystem bench_subsystem = {
    .name = "mcp", .catalog = &bench_catalog, .instances = bench_instances,
    .instance_count = sizeof bench_instances / sizeof bench_instances[0]};

static const ev_kind_ref bench_inputs[] = {
    {.kind = SIGNIN_FETCH_BENCH_TICK, .entry = &clock_tick_entry},
    {.kind = SIGNIN_FETCH_BENCH_RECEIVED, .entry = &http_received_entry},
    {.kind = SIGNIN_FETCH_BENCH_ISSUER, .entry = &signin_issuer_entry},
    {.kind = SIGNIN_FETCH_BENCH_NOW, .entry = &signin_fetch_now_entry},
    {.kind = SIGNIN_FETCH_BENCH_ANSWERED, .entry = &outcall_answered_entry},
    {.kind = SIGNIN_FETCH_BENCH_HOLD, .entry = &signin_hold_entry},
};

static const unsigned char *bench_blob(void *context, const unsigned char *hash, uint32_t *bytes) {
    (void)context;
    *bytes = 0;
    if (blob_bytes == NULL || memcmp(hash, blob_hash, sizeof blob_hash) != 0) return NULL;
    *bytes = blob_length;
    return blob_bytes;
}

static uint16_t stepping;
static bool queue_time_known;
static uint32_t hook_calls;

static bool queue_reached(void) {
    if (stepping == SIGNIN_FETCH_BENCH_TICK || stepping == EV_KIND_STARTED) return true;
    return signin_fetch_bench_count(SIGNIN_FETCH_BENCH_WANT) > 0u || signin_fetch_bench_count(SIGNIN_FETCH_BENCH_RESULT) > 0u;
}

static bool queue_known(bool time_known) {
    bool after = hook_calls > 0u;
    hook_calls++;
    if (after && queue_reached()) queue_time_known = time_known;
    return queue_time_known;
}

static evtest_need bench_need(const evtest *bench, void *context, bool time_known) {
    const signin_pace *pace = evtest_state(bench, "signin.pace", NULL);
    const outcall_calls *calls = evtest_state(bench, "outcall.calls", NULL);
    const signin_store *keys = evtest_state(bench, "signin.keys", NULL);
    const signin_limiter *limiter = evtest_state(bench, "signin.limiter", NULL);
    evtest_need judged = {.seconds = 0, .data_time = false};
    clockwake_need need;
    (void)context;
    if (pace == NULL || calls == NULL || keys == NULL || limiter == NULL) return judged;
    need = clockwake_least(fetch_need(pace), outcall_need(calls, queue_known(time_known) ? 0 : INT64_MIN));
    need = clockwake_least(need, signin_need(limiter, keys->age_s, keys->age_known == 1u));
    judged.seconds = need.seconds;
    judged.data_time = need.data_time;
    return judged;
}

static const evtest_need_config bench_need_config = {.need = bench_need, .wake_selector = "signin.pace",
                                                     .wake_offset = offsetof(signin_pace, wake_s),
                                                     .tick_kind = SIGNIN_FETCH_BENCH_TICK,
                                                     .wake_kind = SIGNIN_FETCH_BENCH_WAKE, .posters = 3};

static bool open_kit(void) {
    evtest_config config = {.system_name = "bench", .subsystem = &bench_subsystem, .module = "signin.fetch",
                            .area = bench_area, .area_bytes = sizeof bench_area, .scratch = &bench_scratch,
                            .scratch_bytes = sizeof bench_scratch};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal,
                               .step_bytes = BENCH_STEP_BYTES, .inputs = bench_inputs,
                               .input_count = sizeof bench_inputs / sizeof bench_inputs[0], .blobs = bench_blob,
                               .need = &bench_need_config};
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

bool signin_fetch_bench_open(void) {
    if (!opened || evtest_kit_spoiled(&kit)) opened = open_kit();
    if (!opened) return false;
    memset(&ledger, 0, sizeof ledger);
    refusing = false;
    blob_bytes = NULL;
    blob_length = 0;
    bench_clock = signin_fetch_bench_t0;
    queue_time_known = false;
    stepping = 0;
    kit.journal_used = 0;
    return evtest_kit_refold(&kit) == EVTEST_OK;
}

evtest_kit *signin_fetch_bench_kit(void) {
    return &kit;
}

const signin_fetch_bench_ledger *signin_fetch_bench_book(void) {
    return &ledger;
}

const signin_pace *signin_fetch_bench_pace(void) {
    return evtest_state(&kit.bench, "signin.pace", NULL);
}

const signin_store *signin_fetch_bench_keys(void) {
    return evtest_state(&kit.bench, "signin.keys", NULL);
}

const outcall_calls *signin_fetch_bench_calls(void) {
    return evtest_state(&kit.bench, "outcall.calls", NULL);
}

int64_t signin_fetch_bench_now(void) {
    return bench_clock;
}

void signin_fetch_bench_pass(uint32_t seconds) {
    bench_clock += (int64_t)seconds * SIGNIN_FETCH_BENCH_SECOND;
}

void signin_fetch_bench_refuse(bool wanted) {
    refusing = wanted;
}

void signin_fetch_bench_blob(const void *bytes, uint32_t length, const unsigned char *hash) {
    blob_bytes = bytes;
    blob_length = length;
    memcpy(blob_hash, hash, sizeof blob_hash);
}

static void note_status(const unsigned char *payload) {
    signin_fetch_status status;
    memcpy(&status, payload, sizeof status);
    if (status.phase == SIGNIN_STARTED) {
        ledger.started++;
        ledger.last_started = status;
        return;
    }
    ledger.ended++;
    ledger.last_ended = status;
}

static void note_request(const ev_head *head, const unsigned char *payload) {
    uint32_t tail = head->len - (uint32_t)sizeof ledger.last_request;
    memcpy(&ledger.last_request, payload, sizeof ledger.last_request);
    ledger.request_tail_bytes = tail;
    if (tail <= sizeof ledger.request_tail) memcpy(ledger.request_tail, payload + sizeof ledger.last_request, tail);
    ledger.requests++;
}

static void note_fetched(const ev_head *head, const unsigned char *payload) {
    ledger.fetched_bytes = head->len;
    if (head->len <= sizeof ledger.last_fetched) memcpy(ledger.last_fetched, payload, head->len);
    ledger.fetched++;
}

static void note_one(const ev_head *head, const unsigned char *payload) {
    switch (head->kind) {
    case SIGNIN_FETCH_BENCH_STATUS: note_status(payload); break;
    case SIGNIN_FETCH_BENCH_WANT: ledger.wants++; memcpy(&ledger.last_want, payload, sizeof ledger.last_want); break;
    case SIGNIN_FETCH_BENCH_GO: ledger.gos++; ledger.last_go_seq = head->seq; break;
    case SIGNIN_FETCH_BENCH_REQUEST: note_request(head, payload); break;
    case SIGNIN_FETCH_BENCH_RESULT:
        ledger.results++;
        memcpy(&ledger.last_result, payload, sizeof ledger.last_result);
        break;
    case SIGNIN_FETCH_BENCH_FETCHED: note_fetched(head, payload); break;
    case SIGNIN_FETCH_BENCH_DONE: ledger.dones++; memcpy(&ledger.last_done, payload, sizeof ledger.last_done); break;
    default: break;
    }
}

static void note_outputs(void) {
    uint32_t count = evtest_output_count(&kit.bench);
    for (uint32_t index = 0; index < count; index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (evtest_output(&kit.bench, index, &head, &payload)) note_one(&head, payload);
    }
}

evtest_rc signin_fetch_bench_step(uint16_t kind, const void *payload, uint32_t length, int64_t time_us) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload, .time_us = time_us, .stored = false};
    evtest_rc stepped = signin_fetch_bench_kit_step(&event);
    if (stepped == EVTEST_OK) note_outputs();
    return stepped;
}

evtest_rc signin_fetch_bench_kit_step(const evtest_event *event) {
    evtest_rc stepped;
    stepping = event->kind;
    hook_calls = 0;
    stepped = evtest_kit_step(&kit, event);
    stepping = 0;
    return stepped;
}

evtest_rc signin_fetch_bench_tick_at(int64_t time_us, uint32_t missed) {
    clock_tick tick = {.missed = missed, .reserved = 0};
    return signin_fetch_bench_step(SIGNIN_FETCH_BENCH_TICK, &tick, sizeof tick, time_us);
}

evtest_rc signin_fetch_bench_tick(uint32_t missed) {
    bench_clock += ((int64_t)missed + 1) * SIGNIN_FETCH_BENCH_SECOND;
    return signin_fetch_bench_tick_at(bench_clock, missed);
}

uint32_t signin_fetch_bench_ticks_until_ended(uint32_t most) {
    uint32_t before = ledger.ended;
    for (uint32_t tick = 1; tick <= most; tick++) {
        if (signin_fetch_bench_tick(0) != EVTEST_OK) return 0;
        if (ledger.ended > before) return tick;
    }
    return 0;
}

uint32_t signin_fetch_bench_ticks_until_started(uint32_t most) {
    uint32_t before = ledger.started;
    for (uint32_t tick = 1; tick <= most; tick++) {
        if (signin_fetch_bench_tick(0) != EVTEST_OK) return 0;
        if (ledger.started > before) return tick;
    }
    return 0;
}

evtest_rc signin_fetch_bench_issuer(const char *host) {
    signin_issuer fixed;
    uint32_t bytes = (uint32_t)strlen(host);
    memset(&fixed, 0, sizeof fixed);
    fixed.host_bytes = (uint16_t)bytes;
    memcpy(bench_record, &fixed, sizeof fixed);
    memcpy(bench_record + sizeof fixed, host, bytes);
    return signin_fetch_bench_step(SIGNIN_FETCH_BENCH_ISSUER, bench_record, (uint32_t)sizeof fixed + bytes, bench_clock);
}

evtest_rc signin_fetch_bench_fetch_now(void) {
    signin_fetch_now now;
    memset(&now, 0, sizeof now);
    now.reason = SIGNIN_MANUAL;
    return signin_fetch_bench_step(SIGNIN_FETCH_BENCH_NOW, &now, sizeof now, bench_clock);
}

evtest_rc signin_fetch_bench_token(uint8_t verdict) {
    http_received fixed;
    memset(&fixed, 0, sizeof fixed);
    fixed.conn = 7;
    fixed.check.present = 1;
    fixed.check.checked = 1;
    fixed.check.verdict = verdict;
    fixed.check.verdict_class = BENCH_VERDICT_CLASS;
    fixed.check.mode = BENCH_MODE;
    fixed.path_bytes = BENCH_PATH_BYTES;
    fixed.verb = 1;
    memcpy(bench_record, &fixed, sizeof fixed);
    memcpy(bench_record + sizeof fixed, "/mcp", BENCH_PATH_BYTES);
    return signin_fetch_bench_step(SIGNIN_FETCH_BENCH_RECEIVED, bench_record, sizeof fixed + BENCH_PATH_BYTES,
                                   bench_clock);
}

outcall_answered signin_fetch_bench_answered_of(uint64_t go_seq, uint8_t outcome, uint16_t status) {
    outcall_answered answered;
    memset(&answered, 0, sizeof answered);
    answered.go_seq = go_seq;
    answered.outcome = outcome;
    answered.status = status;
    answered.exchanged = 1;
    return answered;
}

evtest_rc signin_fetch_bench_answered(const outcall_answered *fixed, const void *body, uint32_t bytes) {
    outcall_answered copy = *fixed;
    if (bytes > sizeof bench_record - sizeof copy) return EVTEST_ARG;
    if (copy.in_blob == 0u) copy.body_bytes = bytes;
    memcpy(bench_record, &copy, sizeof copy);
    if (bytes > 0u) memcpy(bench_record + sizeof copy, body, bytes);
    return signin_fetch_bench_step(SIGNIN_FETCH_BENCH_ANSWERED, bench_record, (uint32_t)sizeof copy + bytes,
                                   bench_clock);
}

evtest_rc signin_fetch_bench_answer(uint16_t status, const void *body, uint32_t bytes) {
    outcall_answered fixed = signin_fetch_bench_answered_of(ledger.last_go_seq, 0, status);
    return signin_fetch_bench_answered(&fixed, body, bytes);
}

evtest_rc signin_fetch_bench_start(uint64_t starts) {
    evtest_rc started;
    stepping = EV_KIND_STARTED;
    hook_calls = 0;
    started = evtest_kit_start(&kit, starts, bench_clock);
    stepping = 0;
    if (started == EVTEST_OK) note_outputs();
    return started;
}

evtest_rc signin_fetch_bench_preset(const signin_pace *pace) {
    return evtest_kit_preset(&kit, "signin.pace", pace, sizeof *pace);
}

evtest_rc signin_fetch_bench_fold(uint16_t kind, const void *payload, uint32_t length, bool stored) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload, .time_us = bench_clock, .stored = stored};
    return evtest_kit_fold(&kit, &event);
}

evtest_rc signin_fetch_bench_deliver(uint16_t kind, const void *payload, uint32_t length, bool stored) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload, .time_us = bench_clock, .stored = stored};
    evtest_rc delivered = evtest_kit_deliver(&kit, &event);
    if (delivered != EVTEST_OK) return delivered;
    note_outputs();
    return evtest_kit_fold_delivery(&kit, &event);
}

bool signin_fetch_bench_in_flight(void) {
    const signin_pace *pace = signin_fetch_bench_pace();
    return pace != NULL && pace->in_flight != 0u && pace->go_seq != 0u;
}

bool signin_fetch_bench_begin(void) {
    if (!signin_fetch_bench_open() || signin_fetch_bench_issuer(signin_fetch_bench_host) != EVTEST_OK) return false;
    return signin_fetch_bench_tick(0) == EVTEST_OK && signin_fetch_bench_in_flight();
}

uint32_t signin_fetch_bench_count(uint16_t kind) {
    uint32_t count = evtest_output_count(&kit.bench);
    uint32_t found = 0;
    for (uint32_t index = 0; index < count; index++) {
        ev_head head;
        if (evtest_output(&kit.bench, index, &head, NULL) && head.kind == kind) found++;
    }
    return found;
}
