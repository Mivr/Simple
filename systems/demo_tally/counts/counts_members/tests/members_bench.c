#include "systems/demo_tally/counts/counts_members/tests/members_bench.h"

#include <string.h>

enum { AREA_BYTES = 32768, JOURNAL_BYTES = 131072, PAYLOAD_BYTES = 640 };

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(8) unsigned char sent[PAYLOAD_BYTES];
static _Alignas(8) unsigned char expected[PAYLOAD_BYTES];
static counts_members_state members_state;
static evtest_kit kit;

static const ev_instance instances[] = {
    {.module = &counts_members_module, .state = &members_state, .state_bytes = sizeof members_state},
};

static const ev_subsystem subsystem = {.name = "counts", .catalog = &counts_catalog, .instances = instances,
                                       .instance_count = 1};

uint64_t members_bench_conn(void) {
    return 0x1122334455667788u;
}

bool members_bench_open(void) {
    evtest_config config = {.system_name = "demo_tally", .subsystem = &subsystem, .module = "counts.members",
                            .area = area, .area_bytes = sizeof area, .system_number = 2};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal};
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

evtest_kit *members_bench_kit(void) {
    return &kit;
}

const counts_members_book *members_bench_book_state(void) {
    return evtest_state(&kit.bench, "counts.members", NULL);
}

evtest_rc members_bench_ask_bytes(const void *email, uint32_t email_bytes, const char *name) {
    uint32_t name_bytes = (uint32_t)strlen(name);
    caller_ask ask = {.conn = members_bench_conn(), .email_bytes = (uint16_t)email_bytes, .name_bytes = (uint16_t)name_bytes};
    evtest_event event = {.kind = COUNTS_CALLER_ASK, .len = CALLER_ASK_BYTES + email_bytes + name_bytes,
                          .payload = sent, .time_us = 1000};
    if (email_bytes + name_bytes > MEMBERS_BENCH_EMAIL_TEXT) return EVTEST_ARG;
    memset(sent, 0, sizeof sent);
    memcpy(sent, &ask, sizeof ask);
    if (email_bytes > 0u) memcpy(sent + sizeof ask, email, email_bytes);
    memcpy(sent + sizeof ask + email_bytes, name, name_bytes);
    return evtest_kit_deliver(&kit, &event);
}

evtest_rc members_bench_ask(const char *email) {
    return members_bench_ask_bytes(email, (uint32_t)strlen(email), "Name");
}

evtest_rc members_bench_fold_known(uint32_t person, const void *email, uint32_t email_bytes, bool stored) {
    caller_known known = {.conn = members_bench_conn(), .person = person, .email_bytes = (uint16_t)email_bytes};
    evtest_event event = {.kind = COUNTS_CALLER_KNOWN, .len = CALLER_KNOWN_BYTES + email_bytes, .payload = sent,
                          .time_us = 900, .stored = stored};
    if (email_bytes > MEMBERS_BENCH_EMAIL_TEXT) return EVTEST_ARG;
    memset(sent, 0, sizeof sent);
    memcpy(sent, &known, sizeof known);
    if (email_bytes > 0u) memcpy(sent + sizeof known, email, email_bytes);
    return evtest_kit_fold(&kit, &event);
}

bool members_bench_admit(const char *email) {
    return members_bench_ask(email) == EVTEST_OK && evtest_kit_fold_outputs(&kit) == EVTEST_OK;
}

static uint32_t prepare(const void *fixed, uint32_t fixed_bytes, const void *tail, uint32_t tail_bytes) {
    memset(expected, 0, sizeof expected);
    memcpy(expected, fixed, fixed_bytes);
    if (tail_bytes > 0u) memcpy(expected + fixed_bytes, tail, tail_bytes);
    return fixed_bytes + tail_bytes;
}

bool members_bench_only_known(uint32_t person, const char *email) {
    uint32_t length = (uint32_t)strlen(email);
    caller_known known = {.conn = members_bench_conn(), .person = person, .email_bytes = (uint16_t)length};
    evtest_expect want = {.kind = COUNTS_CALLER_KNOWN, .len = prepare(&known, sizeof known, email, length),
                          .payload = expected};
    return evtest_only_output(&kit.bench, &want);
}

bool members_bench_only_refused(const void *email, uint32_t email_bytes, uint8_t reason) {
    caller_refused refused = {.conn = members_bench_conn(), .email_bytes = (uint16_t)email_bytes, .reason = reason};
    evtest_expect want = {.kind = COUNTS_CALLER_REFUSED, .len = prepare(&refused, sizeof refused, email, email_bytes),
                          .payload = expected};
    return evtest_only_output(&kit.bench, &want);
}

bool members_bench_is_known(uint32_t index, uint64_t conn, uint32_t person, const char *email) {
    uint32_t length = (uint32_t)strlen(email);
    caller_known known = {.conn = conn, .person = person, .email_bytes = (uint16_t)length};
    evtest_expect want = {.kind = COUNTS_CALLER_KNOWN, .len = CALLER_KNOWN_BYTES + length, .payload = expected};
    memset(expected, 0, sizeof expected);
    memcpy(expected, &known, sizeof known);
    memcpy(expected + sizeof known, email, length);
    return evtest_output_is(&kit.bench, index, &want);
}
