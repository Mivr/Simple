#include <stdbool.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/contracts/tests/contracts_fuzz.h"

static const int32_t days[] = {0, 1, 10956, 10957, 20000, 20740, 20744, 20801, 20806, 20830, 47481, 47482, INT32_MAX,
                               INT32_MIN};
static const int32_t months[] = {0, 20758, 20788, 20727, 20819, 10957, 47451, 20759, 47481, 47500, -5, 20757, 20758,
                                 20758, 20788};
static const uint32_t people[] = {0, 1, 2, 3, 4, 5, 6, 99, UINT32_MAX};
static const uint8_t positions[] = {0, 1, 2, 3, 4, 32, 33, 255};
static const int64_t base_times[] = {INT64_MIN, 0, -1, 1, 1790000000, 1790000000, 1795000000, 1800000000, 1810000000,
                                     4000000000LL};

int32_t fuzz_pick_day(uint8_t selector) {
    return days[selector % (sizeof days / sizeof days[0])];
}

uint32_t contracts_fuzz_pick_person(uint8_t selector) {
    return people[selector % (sizeof people / sizeof people[0])];
}

uint8_t fuzz_pick_position(uint8_t selector) {
    return positions[selector % sizeof positions];
}

int64_t fuzz_pick_time(uint8_t selector) {
    return base_times[selector % (sizeof base_times / sizeof base_times[0])];
}

int64_t fuzz_stored_time(uint8_t selector) {
    static const int64_t stored_times[] = {INT64_MIN, -86400000000LL, -1, 0, 1, 1795000000000000LL, 1830000000000000LL,
                                           1830050000000000LL, 4102444800000000LL, INT64_MAX};
    return stored_times[selector % (sizeof stored_times / sizeof stored_times[0])];
}

static uint16_t pick_daily(uint8_t selector) {
    static const uint16_t values[] = {0, 59, 60, 240, 479, 480, 481, UINT16_MAX};
    return values[selector % (sizeof values / sizeof values[0])];
}

static void tidy(staff_put_contract *request, uint8_t mode) {
    static const int32_t starts[] = {20740, 20744, 20800, 20830, 21000};
    static const int32_t ends[] = {0, 20760, 20830, 21500};
    request->kind = (uint8_t)(1 + mode % 4);
    request->daily_minutes = request->kind == 1 ? 240 : (request->kind == 2 ? 480 : 0);
    request->reference_months = 0;
    request->period_start_day = 0;
    request->break_minutes = 30;
    request->flags = (uint8_t)(mode >> 2 & 1u);
    request->start_day = starts[mode % 5];
    request->end_day = ends[(mode >> 1) % 4];
    if (request->end_day != 0 && request->end_day < request->start_day) request->end_day = 0;
    request->register_day = request->start_day;
    request->medical_day = (mode & 8u) != 0 ? 0 : request->start_day;
}

staff_put_contract fuzz_put_request(const uint8_t *seed) {
    staff_put_contract request = {.call = contracts_bench_call(STAFF_TOOL_SET_CONTRACT)};
    static const uint16_t ids[] = {0, 0, 0, 1, 2, 3, 64, 65, UINT16_MAX};
    request.contract = ids[seed[1] % (sizeof ids / sizeof ids[0])];
    request.kind = seed[2] % 7u;
    request.reference_months = seed[3] % 7u;
    request.person = (seed[4] % 3u == 0) ? contracts_fuzz_pick_person(seed[4]) : (uint32_t)(1 + seed[4] % 5u);
    request.start_day = fuzz_pick_day(seed[5]);
    request.end_day = fuzz_pick_day(seed[6]);
    request.register_day = fuzz_pick_day(seed[7]);
    request.medical_day = fuzz_pick_day(seed[8]);
    request.period_start_day = months[seed[9] % (sizeof months / sizeof months[0])];
    request.daily_minutes = pick_daily(seed[10]);
    request.break_minutes = (uint8_t)(seed[11] % 4u * 30u + (seed[11] >> 6));
    request.flags = (uint8_t)(seed[12] % 4u == 3 ? 255 : seed[12] % 3u);
    request.position = fuzz_pick_position(seed[13]);
    if (seed[14] % 4u != 0) tidy(&request, seed[14]);
    if (seed[14] == 255) request.reserved[seed[15] % 7u] = 1;
    if (seed[15] == 250) request.call.ticket.reserved = 1;
    return request;
}

staff_put_role fuzz_role_request(const uint8_t *seed) {
    staff_put_role request = {.call = contracts_bench_call(STAFF_TOOL_SET_ROLE), .position = fuzz_pick_position(seed[1]),
                              .role = (uint8_t)(seed[2] % 5u == 4 ? 3 + seed[3] % 250u : seed[2] % 3u)};
    if (seed[4] == 255) request.reserved[seed[5] % 6u] = 1;
    if (seed[6] == 250) request.call.ticket.caller = 9;
    return request;
}

static uint32_t perturb_mode(uint8_t selector, uint32_t count) {
    uint32_t mode = selector % 8u;
    uint32_t needed = mode == 1 ? 2 : (mode == 2 ? 3 : 1);
    return count >= needed ? mode : 0;
}

static void perturb_rows(const uint8_t *seed, staff_schedule_row *rows, uint32_t count) {
    if (count == 0) return;
    switch (perturb_mode(seed[6], count)) {
    case 1: rows[1] = rows[0]; break;
    case 2: rows[2].start_utc = rows[0].start_utc - 1; break;
    case 3: rows[0].end_utc = rows[0].start_utc; break;
    case 4: rows[count - 1u].person = seed[7] % 2u == 0 ? 0 : 6 + seed[7]; break;
    case 5: rows[count / 2u].reserved_tail = 1; break;
    case 6: rows[0].start_utc = INT64_MIN + seed[7]; break;
    default: break;
    }
}

uint32_t fuzz_approve_rows(const uint8_t *seed, staff_schedule_row *rows) {
    static const uint16_t counts[] = {0, 1, 2, 3, 8, 9, 17, 17, 40, 256, 257};
    uint32_t count = counts[seed[1] % (sizeof counts / sizeof counts[0])];
    int64_t base = 1795000000 + (seed[2] % 4) * 86400LL;
    for (uint32_t index = 0; index < count; index++) {
        int64_t start = base + (int64_t)index * 3600;
        rows[index] = (staff_schedule_row){.start_utc = start, .end_utc = start + 1800 + (seed[3] % 4) * 1800,
                                           .person = 1 + (seed[4] + index) % 5u, .position = (uint8_t)(1 + index % 3u),
                                           .slot = (uint8_t)(1 + index % 4u), .event_first = seed[5]};
    }
    perturb_rows(seed, rows, count);
    return count;
}

int64_t fuzz_approve_time(const uint8_t *seed, int32_t month_day) {
    int64_t chosen = fuzz_pick_time(seed[8]);
    if (seed[8] % 3u == 0 && month_day >= 10957 && month_day <= 47481) {
        return ((int64_t)(month_day - 1) * 86400 + (seed[9] % 64u) * 86400) * 1000000;
    }
    return chosen == INT64_MIN ? INT64_MIN : chosen * 1000000;
}

static void mutate_request(staff_approve *request, const uint8_t *seed) {
    switch (seed[12] % 16u) {
    case 1: request->shifts += 1; break;
    case 2: request->hash ^= 1; break;
    case 3: request->late = (uint8_t)(1 - request->late); break;
    case 4: request->call.ticket.person = contracts_fuzz_pick_person(seed[13]); break;
    case 5: request->row_count = (uint16_t)(request->row_count + 1); break;
    case 6: request->reserved = 1; break;
    case 7: request->call.ticket.reserved = 1; break;
    default: break;
    }
}

static uint8_t late_of(int64_t time_us, int32_t month_day) {
    if (time_us == INT64_MIN || time_us / 1000000 <= 0) return 0;
    return eutime_local_day(time_us / 1000000, 7200) >= month_day ? 1u : 0u;
}

staff_approve fuzz_approve_request(const uint8_t *seed, const fuzz_tail *tail) {
    staff_approve request = {.call = contracts_bench_call(STAFF_TOOL_APPROVE_SCHEDULE), .row_count = (uint16_t)tail->count};
    request.month_day = months[seed[10] % (sizeof months / sizeof months[0])];
    request.shifts = tail->count;
    request.hash = fuzz_hash(tail->rows, tail->count);
    request.minutes = seed[11];
    request.late = late_of(fuzz_approve_time(seed, request.month_day), request.month_day);
    mutate_request(&request, seed);
    return request;
}

uint32_t fuzz_stored_fact(const uint8_t *seed, uint16_t *kind, unsigned char *bytes) {
    staff_put_contract made = fuzz_put_request(seed);
    staff_contract contract = {.contract = made.contract, .kind = made.kind, .reference_months = made.reference_months,
                               .person = made.person, .start_day = made.start_day, .end_day = made.end_day,
                               .daily_minutes = made.daily_minutes, .break_minutes = made.break_minutes,
                               .flags = made.flags, .register_day = made.register_day, .medical_day = made.medical_day,
                               .period_start_day = made.period_start_day, .position = made.position};
    staff_role role = {.position = fuzz_pick_position(seed[1]), .role = (uint8_t)(seed[2] % 4u)};
    staff_approval approval = {.month_day = months[seed[3] % (sizeof months / sizeof months[0])],
                               .person = contracts_fuzz_pick_person(seed[4]), .shifts = (uint32_t)(seed[5] % 4u),
                               .hash = seed[6], .late = (uint8_t)(seed[7] % 3u)};
    memset(bytes, 0, 64);
    *kind = seed[0] % 2u == 0 ? STAFF_CONTRACTS_CONTRACT_SET : STAFF_CONTRACTS_ROLE_SET;
    if (seed[0] % 5u == 3) *kind = STAFF_CONTRACTS_APPROVED;
    if (*kind == STAFF_CONTRACTS_CONTRACT_SET) memcpy(bytes, &contract, sizeof contract);
    if (*kind == STAFF_CONTRACTS_ROLE_SET) memcpy(bytes, &role, sizeof role);
    if (*kind == STAFF_CONTRACTS_APPROVED) memcpy(bytes, &approval, sizeof approval);
    return *kind == STAFF_CONTRACTS_CONTRACT_SET ? (uint32_t)sizeof contract
                                                 : (*kind == STAFF_CONTRACTS_ROLE_SET ? (uint32_t)sizeof role
                                                                                       : (uint32_t)sizeof approval);
}

uint32_t fuzz_stored_planned(const uint8_t *seed, unsigned char *bytes) {
    static const uint16_t indexes[] = {0, 0, 0, 1, 2, 8, 255, 256, 65535};
    static const uint16_t counts[] = {1, 1, 2, 3, 8, 0, 9};
    staff_planned planned = {.month_day = months[seed[3] % (sizeof months / sizeof months[0])],
                             .index = indexes[seed[4] % (sizeof indexes / sizeof indexes[0])],
                             .row_count = counts[seed[5] % (sizeof counts / sizeof counts[0])]};
    staff_schedule_row rows[FUZZ_BATCH + 1];
    uint32_t tail = (uint32_t)planned.row_count * sizeof rows[0];
    memset(rows, 0, sizeof rows);
    for (uint32_t index = 0; index < planned.row_count && index <= FUZZ_BATCH; index++) {
        rows[index] = (staff_schedule_row){.start_utc = 1795000000 + (int64_t)index * 3600 + seed[6],
                                           .end_utc = 1795000000 + (int64_t)index * 3600 + 1800 + seed[6],
                                           .person = 1 + seed[7] % 5u, .position = 1, .slot = (uint8_t)(1 + index)};
    }
    if (seed[8] % 8u == 0) rows[0].end_utc = rows[0].start_utc;
    memset(bytes, 0, FUZZ_FACT_BYTES);
    memcpy(bytes, &planned, sizeof planned);
    memcpy(bytes + sizeof planned, rows, tail < sizeof rows ? tail : sizeof rows);
    return (uint32_t)sizeof planned + (seed[9] % 16u == 0 ? tail / 2u : tail);
}
