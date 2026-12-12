#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/keyset/keyset.h"
#include "lib/mod/signin/tests/signin_bench.h"

enum { BENCH_AREA_BYTES = 65536, BENCH_JOURNAL_BYTES = 4194304, BENCH_STEP_BYTES = 16384, BENCH_PATH_BYTES = 4 };

const int64_t signin_bench_t0 = 1767225600000000;
const char signin_bench_host[] = "team.sign.example";

static _Alignas(8) unsigned char bench_area[BENCH_AREA_BYTES];
static _Alignas(8) unsigned char bench_journal[BENCH_JOURNAL_BYTES];
static _Alignas(16) signin_scratch bench_scratch;
static signin_state bench_state;
static evtest_kit kit;

static const ev_entry *const bench_entries[] = {&clock_tick_entry,    &io_line_entry,
                                                &http_received_entry, &http_refused_entry,
                                                &signin_issuer_entry, &signin_keys_wanted_entry,
                                                &signin_keys_fetched_entry, &clock_wake_entry};
static const ev_catalog *const bench_libraries[] = {&clock_library, &io_library, &http_library, &signin_library};

static const ev_catalog bench_catalog = {
    .name = "bench.mcp", .scope = 1, .entries = bench_entries,
    .entry_count = sizeof bench_entries / sizeof bench_entries[0], .libraries = bench_libraries,
    .library_count = sizeof bench_libraries / sizeof bench_libraries[0]};

static const ev_instance bench_instances[] = {
    {.module = &signin_module, .state = &bench_state, .state_bytes = sizeof bench_state},
};

static const ev_subsystem bench_subsystem = {.name = "mcp", .catalog = &bench_catalog, .instances = bench_instances,
                                             .instance_count = 1};

static const ev_kind_ref bench_inputs[] = {
    {.kind = SIGNIN_BENCH_TICK, .entry = &clock_tick_entry},
    {.kind = SIGNIN_BENCH_RECEIVED, .entry = &http_received_entry},
    {.kind = SIGNIN_BENCH_REFUSED, .entry = &http_refused_entry},
    {.kind = SIGNIN_BENCH_ISSUER, .entry = &signin_issuer_entry},
};

static evtest_need bench_need(const evtest *bench, void *context, bool time_known) {
    const signin_store *keys = evtest_state(bench, "signin.keys", NULL);
    const signin_limiter *limiter = evtest_state(bench, "signin.limiter", NULL);
    evtest_need judged = {.seconds = 0, .data_time = false};
    clockwake_need need;
    (void)context;
    (void)time_known;
    if (keys == NULL || limiter == NULL) return judged;
    need = signin_need(limiter, keys->age_s, keys->age_known == 1u);
    judged.seconds = need.seconds;
    judged.data_time = need.data_time;
    return judged;
}

static const evtest_need_config bench_need_config = {.need = bench_need, .wake_selector = "signin.limiter",
                                                     .wake_offset = offsetof(signin_limiter, wake_s),
                                                     .tick_kind = SIGNIN_BENCH_TICK, .wake_kind = SIGNIN_BENCH_WAKE};

bool signin_bench_open(void) {
    evtest_config config = {.system_name = "bench", .subsystem = &bench_subsystem, .module = "signin.check",
                            .area = bench_area, .area_bytes = sizeof bench_area, .scratch = &bench_scratch,
                            .scratch_bytes = sizeof bench_scratch};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal,
                               .step_bytes = BENCH_STEP_BYTES, .inputs = bench_inputs,
                               .input_count = sizeof bench_inputs / sizeof bench_inputs[0],
                               .need = &bench_need_config};
    memset(&bench_state, 0, sizeof bench_state);
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

bool signin_bench_reset(void) {
    if (evtest_kit_spoiled(&kit)) return signin_bench_open();
    kit.journal_used = 0;
    return evtest_kit_refold(&kit) == EVTEST_OK;
}

evtest_kit *signin_bench_kit(void) {
    return &kit;
}

const signin_store *signin_bench_keys(void) {
    return evtest_state(&kit.bench, "signin.keys", NULL);
}

const signin_limiter *signin_bench_limiter(void) {
    return evtest_state(&kit.bench, "signin.limiter", NULL);
}

static uint8_t class_of(uint8_t verdict) {
    static const uint8_t classes[] = {0, 2, 2, 1, 1, 2, 1, 2, 1, 2, 1, 1, 1, 3, 3, 4};
    return verdict < sizeof classes ? classes[verdict] : 1u;
}

signin_bench_call signin_bench_checked(uint8_t verdict, uint8_t mode, const char *kid) {
    signin_bench_call call;
    memset(&call, 0, sizeof call);
    call.check.present = 1;
    call.check.checked = 1;
    call.check.verdict = verdict;
    call.check.verdict_class = class_of(verdict);
    call.check.mode = mode;
    call.check.identity = verdict == 0u ? 1u : 0u;
    call.check.times = 1;
    call.check.exp_utc = signin_bench_t0 / SIGNIN_BENCH_SECOND + 400;
    call.kid = kid;
    call.reason = HTTP_REFUSED_FORGED;
    return call;
}

static uint32_t text_bytes(const char *text) {
    return text == NULL ? 0u : (uint32_t)strlen(text);
}

static uint32_t put_text(signin_bench_record *record, uint32_t offset, const char *text) {
    uint32_t bytes = text_bytes(text);
    if (bytes > 0u) memcpy(record->bytes + offset, text, bytes);
    return offset + bytes;
}

void signin_bench_received_record(signin_bench_record *record, const signin_bench_call *call) {
    http_received fixed;
    uint32_t offset = sizeof fixed;
    memset(record, 0, sizeof *record);
    memset(&fixed, 0, sizeof fixed);
    fixed.conn = 7;
    fixed.check = call->check;
    fixed.path_bytes = BENCH_PATH_BYTES;
    fixed.kid_bytes = (uint16_t)text_bytes(call->kid);
    fixed.email_bytes = (uint16_t)text_bytes(call->email);
    fixed.claim_bytes = (uint16_t)text_bytes(call->claim);
    fixed.verb = 1;
    memcpy(record->bytes, &fixed, sizeof fixed);
    offset = put_text(record, put_text(record, offset, "/mcp"), call->kid);
    record->length = put_text(record, put_text(record, offset, call->email), call->claim);
}

void signin_bench_refused_record(signin_bench_record *record, const signin_bench_call *call) {
    http_refused fixed;
    bool endpoint = call->reason == HTTP_REFUSED_ENDPOINT;
    memset(record, 0, sizeof *record);
    memset(&fixed, 0, sizeof fixed);
    fixed.conn = 9;
    fixed.check = call->check;
    fixed.path_bytes = endpoint ? BENCH_PATH_BYTES : 0u;
    fixed.status = endpoint ? 0u : 403u;
    fixed.reason = call->reason;
    fixed.kid_bytes = (uint8_t)text_bytes(call->kid);
    fixed.verb = 1;
    memcpy(record->bytes, &fixed, sizeof fixed);
    record->length = put_text(record, put_text(record, sizeof fixed, endpoint ? "/api" : NULL), call->kid);
}

void signin_bench_issuer_record(signin_bench_record *record, const void *host, uint32_t host_bytes) {
    signin_issuer fixed;
    memset(record, 0, sizeof *record);
    memset(&fixed, 0, sizeof fixed);
    fixed.host_bytes = (uint16_t)host_bytes;
    memcpy(record->bytes, &fixed, sizeof fixed);
    if (host_bytes > 0u) memcpy(record->bytes + sizeof fixed, host, host_bytes);
    record->length = (uint32_t)sizeof fixed + host_bytes;
}

void signin_bench_fetched_record(signin_bench_record *record, const char *issuer, const void *keys, uint32_t bytes) {
    signin_keys_fetched fixed;
    uint32_t offset = sizeof fixed;
    memset(record, 0, sizeof *record);
    memset(&fixed, 0, sizeof fixed);
    fixed.issuer_bytes = (uint16_t)text_bytes(issuer);
    fixed.keys_bytes = bytes;
    memcpy(record->bytes, &fixed, sizeof fixed);
    offset = put_text(record, offset, issuer);
    if (bytes > 0u) memcpy(record->bytes + offset, keys, bytes);
    record->length = offset + bytes;
}

void signin_bench_keys_of(unsigned char *keys, uint32_t count, uint32_t seed) {
    static keyset_key_t key;
    for (uint32_t index = 0; index < count; index++) {
        memset(&key, 0, sizeof key);
        key.kid_len = 6;
        memcpy(key.kid, "kid-", 4);
        key.kid[4] = (char)('a' + seed % 26u);
        key.kid[5] = (char)('0' + index % 10u);
        key.key.n_len = 256;
        key.key.e = 65537;
        memset(key.key.n, (int)(seed + index + 1u), key.key.n_len);
        memcpy(keys + (size_t)index * sizeof key, &key, sizeof key);
    }
}

evtest_rc signin_bench_step(uint16_t kind, const signin_bench_record *record, int64_t time_us, bool stored) {
    evtest_event event = {.kind = kind, .len = record->length, .payload = record->bytes, .time_us = time_us,
                          .stored = stored};
    return evtest_kit_step(&kit, &event);
}

evtest_rc signin_bench_fold(uint16_t kind, const signin_bench_record *record, int64_t time_us, bool stored) {
    evtest_event event = {.kind = kind, .len = record->length, .payload = record->bytes, .time_us = time_us,
                          .stored = stored};
    return evtest_kit_fold(&kit, &event);
}

evtest_rc signin_bench_received(const signin_bench_call *call, int64_t time_us) {
    static signin_bench_record record;
    signin_bench_received_record(&record, call);
    return signin_bench_step(SIGNIN_BENCH_RECEIVED, &record, time_us, false);
}

evtest_rc signin_bench_refused(const signin_bench_call *call, int64_t time_us) {
    static signin_bench_record record;
    signin_bench_refused_record(&record, call);
    return signin_bench_step(SIGNIN_BENCH_REFUSED, &record, time_us, false);
}

evtest_rc signin_bench_issuer(const char *host, int64_t time_us) {
    static signin_bench_record record;
    signin_bench_issuer_record(&record, host, text_bytes(host));
    return signin_bench_step(SIGNIN_BENCH_ISSUER, &record, time_us, false);
}

evtest_rc signin_bench_fetched(const char *issuer, uint32_t count, int64_t time_us) {
    static signin_bench_record record;
    static _Alignas(8) unsigned char keys[SIGNIN_KEYS_MAX + KEYSET_KEY_RECORD_BYTES];
    uint32_t held = count <= SIGNIN_KEY_COUNT_MAX + 1u ? count : 0u;
    signin_bench_keys_of(keys, held, (uint32_t)(time_us / SIGNIN_BENCH_SECOND % 7));
    evtest_rc folded;
    signin_bench_fetched_record(&record, issuer, keys, held * KEYSET_KEY_RECORD_BYTES);
    folded = signin_bench_fold(SIGNIN_BENCH_FETCHED, &record, time_us, held > SIGNIN_KEY_COUNT_MAX);
    if (folded != EVTEST_OK) return folded;
    return signin_bench_fold_wake(1);
}

evtest_rc signin_bench_tick(int64_t time_us, uint32_t missed) {
    static signin_bench_record record;
    clock_tick tick = {.missed = missed};
    memset(&record, 0, sizeof record);
    memcpy(record.bytes, &tick, sizeof tick);
    record.length = sizeof tick;
    return signin_bench_step(SIGNIN_BENCH_TICK, &record, time_us, false);
}

evtest_rc signin_bench_start(uint64_t starts, int64_t time_us) {
    return evtest_kit_start(&kit, starts, time_us);
}

evtest_rc signin_bench_fold_started(uint64_t starts) {
    ev_started started = {.starts = starts};
    evtest_event event = {.kind = EV_KIND_STARTED, .len = sizeof started, .payload = &started,
                          .time_us = signin_bench_t0, .stored = true};
    return evtest_kit_fold(&kit, &event);
}

evtest_rc signin_bench_fold_wake(uint32_t after_s) {
    clock_wake wake = {.after_s = after_s, .from_s = 0};
    evtest_event event = {.kind = SIGNIN_BENCH_WAKE, .len = sizeof wake, .payload = &wake,
                          .time_us = signin_bench_t0, .stored = true};
    return evtest_kit_fold(&kit, &event);
}

void signin_bench_fold_directly(uint32_t selector, uint32_t row, const signin_bench_record *record, int64_t time_us) {
    ev_head head = {.len = record->length, .seq = 1, .time_us = time_us};
    const ev_selector *part = &signin_module.selectors[selector];
    part->folds[row].fold((unsigned char *)&bench_state + part->offset, &head, record->bytes);
}

uint32_t signin_bench_count(uint16_t kind) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < evtest_output_count(&kit.bench); index++) {
        ev_head head;
        if (evtest_output(&kit.bench, index, &head, NULL) && head.kind == kind) found++;
    }
    return found;
}

static const unsigned char *nth_output(uint16_t kind, uint32_t nth, ev_head *head) {
    uint32_t seen = 0;
    for (uint32_t index = 0; index < evtest_output_count(&kit.bench); index++) {
        const unsigned char *payload = NULL;
        if (!evtest_output(&kit.bench, index, head, &payload) || head->kind != kind) continue;
        if (seen++ == nth) return payload;
    }
    return NULL;
}

bool signin_bench_line(uint32_t nth, char *text, uint32_t cap) {
    ev_head head;
    io_line fixed;
    const unsigned char *payload = nth_output(SIGNIN_BENCH_LINE, nth, &head);
    if (payload == NULL || head.len < sizeof fixed) return false;
    memcpy(&fixed, payload, sizeof fixed);
    if (fixed.bytes >= cap || fixed.bytes + sizeof fixed != head.len) return false;
    memcpy(text, payload + sizeof fixed, fixed.bytes);
    text[fixed.bytes] = '\0';
    return fixed.stream == IO_STREAM_ERROR && fixed.starts == 0u;
}

uint8_t signin_bench_wanted(void) {
    ev_head head;
    signin_keys_wanted wanted;
    const unsigned char *payload = nth_output(SIGNIN_BENCH_WANTED, 0, &head);
    if (payload == NULL || head.len != sizeof wanted) return 0;
    memcpy(&wanted, payload, sizeof wanted);
    return wanted.reason;
}

bool signin_bench_said(const char *expected) {
    static char text[SIGNIN_BENCH_TEXT];
    if (signin_bench_count(SIGNIN_BENCH_LINE) != 1u || !signin_bench_line(0, text, sizeof text)) return false;
    return strcmp(text, expected) == 0;
}
