#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "systems/venue/staff/view_report/tests/view_report_bench.h"
#include "systems/venue/staff/view_report/tests/view_report_fuzz.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { HEADER_BYTES = 40 };

static const uint32_t offset_pool[] = {0, 1, 2, 5, 300, 8192, UINT32_MAX};
static const int64_t now_pool[] = {0, 1795946400, 1796000000, 1797000000, 1830000000, 9000000000000LL, INT64_MAX / 2000000};

static void require(bool holds, const char *what) {
    if (holds) return;
    (void)fputs(what, stderr);
    (void)fputc('\n', stderr);
    abort();
}

static int32_t clamped(int64_t day) {
    if (day > INT32_MAX) return INT32_MAX;
    return day < INT32_MIN ? INT32_MIN : (int32_t)day;
}

static void start_answered(vf_case *current, const uint8_t *data) {
    staff_answered_report *answered = &current->answered;
    static const int32_t day_pool[] = {0, 0, 20000, 20454, 20454, 20515, 20818, 10957, 10956, 47481, 47482, INT32_MAX, INT32_MIN, -1};
    uint16_t tool = (uint16_t)(data[0] % 4u == 0u ? data[1] % 20u : (STAFF_TOOL_GET_LABOUR_REPORT + data[1] % 2u));
    memset(current, 0, sizeof *current);
    *answered = vr_report(NULL, NULL, 0);
    answered->call.ticket.tool = tool;
    answered->outcome = data[2] % 8u < 6u ? (data[3] % 5u == 0u ? STAFF_OUTCOME_BAD_ARGUMENTS : STAFF_OUTCOME_READ) : (uint8_t)(data[3] % 8u);
    answered->from_day = day_pool[data[4] % 14u];
    answered->to_day = data[5] % 3u == 0u ? clamped((int64_t)answered->from_day + (int64_t)(data[6] % 40u)) : day_pool[data[6] % 14u];
    answered->person = data[7] % 4u == 0u ? 0u : (uint32_t)(data[7] % 7u);
    answered->offset = offset_pool[data[8] % 7u];
    current->now = now_pool[data[9] % 7u];
}

static void start_tail(vf_case *current, const uint8_t *data, size_t size) {
    size_t rest = size - HEADER_BYTES;
    current->tail_bytes = (uint32_t)(rest < VF_TAIL_CAP ? rest : VF_TAIL_CAP);
    memcpy(current->tail, data + HEADER_BYTES, current->tail_bytes);
    current->agree = (data[10] & 3u) != 0u;
    current->answered.text_bytes = current->agree ? (uint16_t)current->tail_bytes : (uint16_t)(data[11] | (data[12] << 8));
    if (current->answered.text_bytes == current->tail_bytes) current->agree = true;
}

static void check_again(const vf_case *current, const char *first) {
    core_str_t shown;
    bool is_error = false;
    const vr_direct_run *run = vr_direct_bytes(&current->answered, current->tail, current->tail_bytes, VR_DIRECT_RAW);
    require(vr_direct_text(run, &shown, &is_error), "the second run renders");
    require(strcmp(first, shown.ptr) == 0, "the second run says the same");
}

static void check_direct(const vf_case *current, bool twice) {
    static char first[ROWS_TEXT_MAX + 1];
    core_str_t shown;
    bool is_error = false;
    const vr_direct_run *run;
    vr_set_now(current->now);
    run = vr_direct_bytes(&current->answered, current->tail, current->tail_bytes, VR_DIRECT_RAW);
    require(run->reserves == 1u && run->commits == 1u && run->reserved_kind == STAFF_CALL_REPLY, "one reply is reserved and committed");
    require(vr_direct_text(run, &shown, &is_error), "the reply renders");
    require(vf_text_holds(current, shown, is_error), "the text holds");
    memcpy(first, shown.ptr, shown.len + 1u);
    if (twice) check_again(current, first);
}

static void check_kit(const vf_case *current) {
    static char direct[ROWS_TEXT_MAX + 1];
    const vr_direct_run *run;
    core_str_t shown;
    bool is_error = false;
    require(vr_publish(), "the copies are published");
    vr_set_now(current->now);
    run = vr_direct_bytes(&current->answered, current->tail, current->tail_bytes, VR_DIRECT_RAW);
    require(vr_direct_text(run, &shown, &is_error), "the direct reply renders");
    memcpy(direct, shown.ptr, shown.len + 1u);
    require(vr_deliver_bytes(&current->answered, current->tail, current->tail_bytes) == EVTEST_OK, "the kit delivers");
    require(vr_rendered(&shown, &is_error), "the kit reply renders");
    require(strlen(direct) == shown.len && memcmp(direct, shown.ptr, shown.len) == 0, "the kit says what the direct run says");
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static vf_case current;
    vf_source source;
    if (size < HEADER_BYTES) return 0;
    memcpy(&source.state, data + 28, 8);
    source.state |= 1u;
    require(vr_fresh(), "the bench opens");
    vf_build_state(&source, data[13]);
    start_answered(&current, data);
    start_tail(&current, data, size);
    require(vr_publish(), "the copies are published");
    check_direct(&current, (data[14] & 3u) == 1u);
    if (current.agree && (data[14] & 7u) == 0u) check_kit(&current);
    return 0;
}
