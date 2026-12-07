#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/venue/staff/ask_labour/tests/ask_labour_fuzz.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { HEADER_BYTES = 48, RAW_CAP = 700, OFFSET_MAX = 8192, ROWS_MAX = 256, NIGHTS_MAX = 31, MONTHS_MAX = 4 };

static const char internal_failure[] = "the labour tools are not available.";
static char json[MODEL_JSON_CAP];
static model_expect want;
static int32_t today;

static bool month_ok(int32_t month) {
    return month != 0 && ask_labour_model_month_first(month) == month;
}

static bool day_ok(int32_t day) {
    return day >= STAFF_DAY_MIN && day <= STAFF_DAY_MAX;
}

static void check_text(uint8_t outcome, const unsigned char *text, uint32_t length) {
    labour_fuzz_require(outcome == STAFF_OUTCOME_READ || outcome == STAFF_OUTCOME_BAD_ARGUMENTS ||
                 outcome == STAFF_OUTCOME_REFUSED);
    if (outcome == STAFF_OUTCOME_READ) labour_fuzz_require(length == 0u);
    if (outcome == STAFF_OUTCOME_BAD_ARGUMENTS) labour_fuzz_require(length > 0u && memchr(text, '\n', length) == NULL);
}

static bool internal(uint8_t outcome, const unsigned char *text, uint32_t length) {
    return outcome == STAFF_OUTCOME_REFUSED && length == strlen(internal_failure) &&
           memcmp(text, internal_failure, length) == 0;
}

static int32_t months_from(int32_t first, int32_t last) {
    int32_t counted = 0;
    while (first < last && counted <= MONTHS_MAX) {
        first = model_month_next(first);
        counted++;
    }
    return counted;
}

static void check_read_report(uint16_t tool, const staff_answered_report *answered) {
    labour_fuzz_require(answered->offset <= OFFSET_MAX && answered->person <= PEOPLE_CAP);
    if (tool == STAFF_TOOL_GET_LABOUR_REPORT) {
        int32_t last = ask_labour_model_month_first(answered->to_day);
        labour_fuzz_require(month_ok(answered->from_day) && month_ok(last) && model_month_next(last) - 1 == answered->to_day);
        labour_fuzz_require(last >= answered->from_day && months_from(answered->from_day, last) < MONTHS_MAX);
        return;
    }
    labour_fuzz_require(answered->person == 0u);
    if (answered->to_day == 0) {
        labour_fuzz_require(answered->from_day == 0 || day_ok(answered->from_day));
        return;
    }
    labour_fuzz_require(day_ok(answered->from_day) && answered->to_day >= answered->from_day);
    labour_fuzz_require(answered->to_day - answered->from_day < NIGHTS_MAX);
}

static void check_report(uint16_t tool, const unsigned char *payload, uint32_t bytes) {
    staff_answered_report answered;
    labour_fuzz_require(tool == STAFF_TOOL_GET_LABOUR_REPORT || tool == STAFF_TOOL_GET_STAFF_COVERAGE);
    labour_fuzz_require(bytes >= sizeof answered);
    memcpy(&answered, payload, sizeof answered);
    labour_fuzz_require(answered.text_bytes == bytes - sizeof answered);
    check_text(answered.outcome, payload + sizeof answered, answered.text_bytes);
    if (answered.outcome == STAFF_OUTCOME_REFUSED) {
        labour_fuzz_require(internal(answered.outcome, payload + sizeof answered, answered.text_bytes));
    }
    if (answered.outcome == STAFF_OUTCOME_READ) check_read_report(tool, &answered);
}

static void check_read_records(uint16_t tool, const staff_answered_records *answered) {
    staff_answered_records listed = {.call = answered->call, .outcome = STAFF_OUTCOME_READ};
    labour_fuzz_require(tool == STAFF_TOOL_LIST_CONTRACTS || tool == STAFF_TOOL_EXPORT_SCHEDULE);
    if (tool == STAFF_TOOL_LIST_CONTRACTS) {
        labour_fuzz_require(memcmp(answered, &listed, sizeof listed) == 0);
        return;
    }
    labour_fuzz_require(month_ok(answered->month_day) && answered->offset <= OFFSET_MAX);
    labour_fuzz_require(answered->part == STAFF_PART_SCHEDULE || answered->part == STAFF_PART_HOURS);
}

static void check_other_contract(const staff_answered_records *answered, const staff_contract *other) {
    int32_t last = other->end_day == 0 ? STAFF_DAY_MAX : other->end_day;
    labour_fuzz_require(other->person == answered->person && other->kind >= STAFF_KIND_PART_TIME && other->kind <= STAFF_KIND_OWNER);
    labour_fuzz_require(answered->month_day >= other->start_day && answered->month_day <= last);
}

static void check_overlap(const staff_answered_records *answered) {
    const staff_contract *other = NULL;
    labour_fuzz_require(answered->shifts >= 1u && answered->shifts <= CONTRACTS_CAP);
    other = contracts_get(fuzz_book(), (uint16_t)answered->shifts);
    labour_fuzz_require(answered->reason == STAFF_CONTRACT_REASON_OVERLAP && other != NULL && day_ok(answered->month_day));
    check_other_contract(answered, other);
    labour_fuzz_require(answered->contract <= CONTRACTS_CAP && answered->contract != answered->shifts);
    labour_fuzz_require(answered->minutes == 0u && answered->position == 0u && answered->late == 0u && answered->offset == 0u);
}

static void check_rule_refusal(uint16_t tool, const staff_answered_records *answered) {
    labour_fuzz_require(tool == STAFF_TOOL_APPROVE_SCHEDULE && answered->reason == 0u && month_ok(answered->month_day));
    labour_fuzz_require(answered->shifts > 0u && answered->minutes > 0u && answered->minutes <= answered->shifts);
}

static void check_records(uint16_t tool, const unsigned char *payload, uint32_t bytes) {
    staff_answered_records answered;
    const unsigned char *text = payload + sizeof answered;
    labour_fuzz_require(tool >= STAFF_TOOL_LIST_CONTRACTS && tool <= STAFF_TOOL_EXPORT_SCHEDULE);
    labour_fuzz_require(tool != STAFF_TOOL_GET_LABOUR_REPORT && tool != STAFF_TOOL_GET_STAFF_COVERAGE);
    labour_fuzz_require(bytes >= sizeof answered);
    memcpy(&answered, payload, sizeof answered);
    labour_fuzz_require(answered.text_bytes == bytes - sizeof answered);
    check_text(answered.outcome, text, answered.text_bytes);
    if (answered.outcome == STAFF_OUTCOME_READ) check_read_records(tool, &answered);
    if (answered.outcome != STAFF_OUTCOME_REFUSED || internal(answered.outcome, text, answered.text_bytes)) return;
    labour_fuzz_require(answered.text_bytes == 0u);
    if (tool == STAFF_TOOL_SET_CONTRACT) {
        check_overlap(&answered);
    } else {
        check_rule_refusal(tool, &answered);
    }
}

static bool minutes_fit(const staff_put_contract *put) {
    if (put->kind == STAFF_KIND_PART_TIME) {
        return put->daily_minutes >= CONTRACTS_PART_TIME_MINUTES_MIN &&
               put->daily_minutes <= CONTRACTS_PART_TIME_MINUTES_MAX;
    }
    if (put->kind == STAFF_KIND_FULL_TIME) return put->daily_minutes == CONTRACTS_FULL_TIME_MINUTES;
    return put->daily_minutes == 0u;
}

static bool reference_fits(const staff_put_contract *put) {
    bool employed = put->kind == STAFF_KIND_PART_TIME || put->kind == STAFF_KIND_FULL_TIME;
    if (put->reference_months > STAFF_REFERENCE_MONTHS_MAX) return false;
    if (put->reference_months == 0u) return put->period_start_day == 0;
    return employed && month_ok(put->period_start_day) && day_ok(put->period_start_day);
}

static void check_put(const unsigned char *payload, uint32_t bytes) {
    staff_put_contract put;
    labour_fuzz_require(bytes == sizeof put);
    memcpy(&put, payload, sizeof put);
    labour_fuzz_require(put.kind >= STAFF_KIND_PART_TIME && put.kind <= STAFF_KIND_CIVIL && put.person >= 1u);
    labour_fuzz_require(day_ok(put.start_day) && (put.end_day == 0 || day_ok(put.end_day)));
    labour_fuzz_require(put.register_day == 0 || day_ok(put.register_day));
    labour_fuzz_require(put.medical_day == 0 || day_ok(put.medical_day));
    labour_fuzz_require(minutes_fit(&put) && reference_fits(&put));
    labour_fuzz_require(put.break_minutes <= STAFF_BREAK_MAX && (put.flags & ~CONTRACTS_NIGHT_WORKER) == 0u);
}

static void check_role(const unsigned char *payload, uint32_t bytes) {
    staff_put_role put;
    uint8_t zero[sizeof put.reserved] = {0};
    labour_fuzz_require(bytes == sizeof put);
    memcpy(&put, payload, sizeof put);
    labour_fuzz_require(put.position >= 1u && put.position <= SHIFTS_POSITIONS_CAP && put.role <= STAFF_ROLE_DOOR);
    labour_fuzz_require(memcmp(put.reserved, zero, sizeof zero) == 0);
}

static bool row_before(const staff_schedule_row *left, const staff_schedule_row *right) {
    if (left->start_utc != right->start_utc) return left->start_utc < right->start_utc;
    if (left->person != right->person) return left->person < right->person;
    if (left->position != right->position) return left->position < right->position;
    return left->slot < right->slot;
}

static uint64_t mix(uint64_t hash, uint64_t value, int count) {
    for (int index = 0; index < count; index++) hash = (hash ^ (uint8_t)(value >> (8 * index))) * 1099511628211u;
    return hash;
}

static void check_rows(const staff_approve *request, const unsigned char *tail) {
    staff_schedule_row rows[2];
    uint64_t hash = 14695981039346656037u;
    for (uint16_t index = 0; index < request->row_count; index++) {
        memcpy(&rows[index % 2u], tail + index * sizeof rows[0], sizeof rows[0]);
        if (index > 0u) labour_fuzz_require(!row_before(&rows[index % 2u], &rows[(index + 1u) % 2u]));
        hash = mix(hash, (uint64_t)rows[index % 2u].start_utc, 8);
        hash = mix(hash, (uint64_t)rows[index % 2u].end_utc, 8);
        hash = mix(mix(hash, rows[index % 2u].person, 4), rows[index % 2u].position, 1);
        hash = mix(hash, rows[index % 2u].slot, 1);
        labour_fuzz_require(rows[index % 2u].person != 0u);
    }
    labour_fuzz_require(hash == request->hash);
}

static void check_approve(const unsigned char *payload, uint32_t bytes) {
    staff_approve request;
    labour_fuzz_require(bytes >= sizeof request);
    memcpy(&request, payload, sizeof request);
    labour_fuzz_require(bytes == sizeof request + request.row_count * sizeof(staff_schedule_row));
    labour_fuzz_require(request.row_count >= 1u && request.row_count <= ROWS_MAX && request.row_count == request.shifts);
    labour_fuzz_require(month_ok(request.month_day) && request.reserved == 0u);
    labour_fuzz_require(request.late == (today >= request.month_day ? 1u : 0u));
    check_rows(&request, payload + sizeof request);
}

static void check_output(const call_request *call, const fuzz_delivered *seen) {
    uint16_t tool = call->ticket.tool;
    labour_fuzz_require(seen->count == 1u && seen->bytes >= sizeof *call);
    labour_fuzz_require(memcmp(seen->payload, call, sizeof *call) == 0);
    if (seen->kind == STAFF_ANSWERED_REPORT) {
        check_report(tool, seen->payload, seen->bytes);
    } else if (seen->kind == STAFF_ANSWERED_RECORDS) {
        check_records(tool, seen->payload, seen->bytes);
    } else if (seen->kind == STAFF_CONTRACTS_PUT) {
        labour_fuzz_require(tool == STAFF_TOOL_SET_CONTRACT);
        check_put(seen->payload, seen->bytes);
    } else if (seen->kind == STAFF_CONTRACTS_PUT_ROLE) {
        labour_fuzz_require(tool == STAFF_TOOL_SET_ROLE);
        check_role(seen->payload, seen->bytes);
    } else {
        labour_fuzz_require(seen->kind == STAFF_CONTRACTS_APPROVE && tool == STAFF_TOOL_APPROVE_SCHEDULE);
        check_approve(seen->payload, seen->bytes);
    }
}

static bool envelope_holds(const call_request *call) {
    if (call->ticket.tool > CALL_TOOL_MAX || call->ticket.reserved != 0u || call->args_bytes > CALL_ARGS_MAX) return false;
    if (call->ticket.caller < CALL_CALLER_PERSON || call->ticket.caller > CALL_CALLER_LOGGED) return false;
    return call->address.system >= 1u && call->address.system <= CALL_SYSTEM_MAX && call->address.slot >= 1u &&
           call->address.slot <= CALL_SLOT_MAX;
}

static bool internal_answer(const fuzz_delivered *seen) {
    staff_answered_report report;
    staff_answered_records records;
    if (seen->kind == STAFF_ANSWERED_REPORT) {
        memcpy(&report, seen->payload, sizeof report);
        return internal(report.outcome, seen->payload + sizeof report, report.text_bytes);
    }
    labour_fuzz_require(seen->kind == STAFF_ANSWERED_RECORDS);
    memcpy(&records, seen->payload, sizeof records);
    return internal(records.outcome, seen->payload + sizeof records, records.text_bytes);
}

static void check_raw(const call_request *call, const fuzz_sending *send, const fuzz_delivered *seen) {
    uint16_t tool = call->ticket.tool;
    if (!envelope_holds(call) || tool < ASK_LABOUR_FIRST || tool >= ASK_LABOUR_FIRST + ASK_LABOUR_TOOLS) {
        labour_fuzz_require(seen->count == 0u);
        return;
    }
    check_output(call, seen);
    if (call->args_bytes == send->tail_bytes) return;
    labour_fuzz_require(internal_answer(seen));
}

static void perturb(call_request *call, const uint8_t *data) {
    const uint16_t systems[] = {0, 1, CALL_SYSTEM_MAX, CALL_SYSTEM_MAX + 1u};
    const uint16_t slots[] = {0, 1, CALL_SLOT_MAX, CALL_SLOT_MAX + 1u};
    call->ticket.caller = (uint8_t)(data[6] % 6u);
    call->ticket.reserved = (uint8_t)(data[7] % 3u == 0u ? data[8] : 0u);
    call->address.system = systems[data[9] % 4u];
    call->address.slot = slots[data[10] % 4u];
    call->ticket.person = (uint32_t)data[11] << (data[12] % 32u);
}

static void run_raw(const uint8_t *data, size_t size) {
    fuzz_delivered seen;
    fuzz_sending send = {.tail = data + HEADER_BYTES, .flags = data[0]};
    call_request call;
    send.tail_bytes = (uint32_t)(size - HEADER_BYTES < RAW_CAP ? size - HEADER_BYTES : RAW_CAP);
    model_moment(data[13], &send.time_us, &today);
    call = labour_bench_call((uint16_t)(ASK_LABOUR_FIRST - 1u + data[1] % (ASK_LABOUR_TOOLS + 2u)), send.tail_bytes);
    if ((data[0] & 4u) != 0u) perturb(&call, data);
    if ((data[0] & 8u) != 0u) call.ticket.tool = (uint16_t)(data[2] | (data[3] << 8));
    if ((data[0] & 0x40u) != 0u) call.args_bytes = (uint32_t)(data[4] | (data[5] << 8));
    if (!labour_fuzz_deliver(&call, &send, &seen)) return;
    check_raw(&call, &send, &seen);
}

static bool tail_mismatch(const uint8_t *data, call_request prefix, const fuzz_sending *send) {
    fuzz_delivered seen;
    if ((data[0] & 0xC0u) != 0xC0u) return false;
    prefix.args_bytes = data[13] % 2u == 0u ? send->tail_bytes - 1u : send->tail_bytes + 1u;
    if (!labour_fuzz_deliver(&prefix, send, &seen)) return true;
    check_output(&prefix, &seen);
    labour_fuzz_require(internal_answer(&seen));
    return true;
}

static void aim_at_overlap(model_call *call, uint8_t aim) {
    static const uint8_t terms[][2] = {{2, 2}, {3, 0}};
    const uint8_t *chosen = terms[(aim >> 2) & 1u];
    call->picks[0] = 0;
    call->picks[1] = (uint8_t)(2u + ((aim >> 3) & 1u));
    call->picks[2] = chosen[0];
    call->picks[3] = chosen[1];
    call->picks[6] = 0;
    call->picks[7] = 0;
}

static void run_structured(const uint8_t *data) {
    model_call call;
    call_request prefix;
    fuzz_delivered seen;
    fuzz_sending send = {.tail = (const unsigned char *)json, .flags = data[0]};
    labour_model_choose(&call, data + 1);
    if (call.tool == STAFF_TOOL_SET_CONTRACT && data[12] % 4u == 0u) aim_at_overlap(&call, data[12]);
    fuzz_keep_people();
    send.tail_bytes = labour_model_json(&call, json, sizeof json);
    send.time_us = call.time_us;
    today = call.today;
    labour_fuzz_require(send.tail_bytes > 0u);
    prefix = labour_bench_call(call.tool, send.tail_bytes);
    if (tail_mismatch(data, prefix, &send)) return;
    labour_fuzz_require(labour_fuzz_deliver(&prefix, &send, &seen));
    check_output(&prefix, &seen);
    labour_model_expect_of(&call, &prefix, &want);
    if (!want.exact) return;
    labour_fuzz_require(seen.kind == want.kind && seen.bytes == want.bytes);
    labour_fuzz_require(memcmp(seen.payload, want.payload, want.bytes) == 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < HEADER_BYTES) return 0;
    labour_fuzz_prepare(data);
    if ((data[0] & 1u) != 0u) {
        run_structured(data);
    } else {
        run_raw(data, size);
    }
    return 0;
}
