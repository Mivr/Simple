#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/venue/reservations/reservations_view/tests/reservations_view_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { HEADER_BYTES = 16, TAIL_CAP = 255, ROWS = 12, LISTS = 10 };

static const int64_t big_time = 9000000000000;

typedef struct fuzz_case {
    reservations_answered answered;
    unsigned char tail[TAIL_CAP];
    uint32_t tail_bytes;
} fuzz_case;

static const uint32_t offsets[LISTS] = {0, 1, 2, 63, 64, 65, 100, 2303, 2304, UINT32_MAX};
static const int32_t nights[LISTS] = {0, 20792, 20806, 20808, 20809, 84005, 84006, -1, INT32_MAX, INT32_MIN};
static const unsigned reservations[LISTS] = {0, 1, 2, 3, 4, 5, 6, 12, 90, 1000};
static const unsigned events[LISTS] = {0x5f, 0x60, 0x61, 0x62, 0x70, 0x71, 0x72, 0, 0xff, 0x5f};

static void require(bool holds) {
    if (!holds) abort();
}

static void put_extreme(unsigned resv, uint8_t status, int64_t cancelled, int64_t updated) {
    view_bench_row row = view_bench_row_of(resv, events[resv % 4], "TTTTTTTTTTTTTTTT", 65535);
    row.party = 255;
    row.status = status;
    row.cancelled_utc = cancelled;
    row.updated_utc = updated;
    row.text[0] = reserve_view_bench_repeat("\xD0\xAF", RESERVATIONS_NAME_MAX / 2);
    row.text[1] = "\x01\x02 phone";
    row.text[3] = reserve_view_bench_repeat("\xFF", RESERVATIONS_NOTES_MAX);
    row.text[4] = "why\n";
    (void)view_bench_put(&row);
}

static void request_extreme(unsigned resv, uint8_t kind, uint32_t person, int64_t at_utc) {
    view_bench_change change = view_bench_change_of(resv, kind, UINT8_MAX, person);
    change.at_utc = at_utc;
    change.table = "XXXXXXXXXXXXXXXX";
    change.party = 255;
    change.arrival = 65535;
    change.text[4] = "stop";
    (void)view_bench_request(&change);
}

static void seed_rows(void) {
    view_bench_row ana = view_bench_ana();
    view_bench_row ben = view_bench_ben();
    require(view_bench_put(&ana) && view_bench_put(&ben));
    put_extreme(3, RESERVATIONS_STATUS_CANCELLED, INT64_MAX, INT64_MIN);
    put_extreme(4, RESERVATIONS_STATUS_CANCELLED, INT64_MIN, INT64_MAX);
    put_extreme(5, 0, 0, 0);
    put_extreme(6, 255, 1, 1);
    for (unsigned resv = 7; resv < ROWS; resv++) put_extreme(resv, RESERVATIONS_STATUS_ACTIVE, 0, VB_CREATED);
}

static void seed_changes(void) {
    request_extreme(1, RESERVATIONS_KIND_UPDATE, UINT32_MAX, VB_NOW);
    request_extreme(1, 200, 0, big_time);
    request_extreme(2, RESERVATIONS_KIND_CANCEL, 3, -big_time);
    request_extreme(3, RESERVATIONS_KIND_REINSTATE, 9, 0);
    request_extreme(1000, RESERVATIONS_KIND_BOOK, 1, VB_NOW);
    request_extreme(1001, RESERVATIONS_KIND_BOOK, 2, VB_NOW);
    (void)view_bench_apply(1);
    (void)view_bench_fail(2, "reason\twith\x01 bytes");
    (void)view_bench_fail(5, "\xFF\xFE");
    (void)view_bench_outside(1, INT64_MAX, UINT8_MAX);
    (void)view_bench_outside(2, INT64_MIN, 0);
}

static void seed_state(void) {
    static bool seeded;
    if (seeded) return;
    seeded = true;
    require(reserve_view_bench_standard());
    require(view_bench_event(0x70, 0, INT64_MAX, "Open End"));
    require(view_bench_event(0x71, INT64_MIN, INT64_MIN + 1, "Low"));
    require(view_bench_event(0x72, VB_OPENING, VB_OPENING, "Empty\xFF"));
    view_bench_stored_people_count(UINT32_MAX);
    seed_rows();
    seed_changes();
}

static void start_case(fuzz_case *current, const uint8_t *data, size_t size) {
    size_t rest = size - HEADER_BYTES;
    reservations_answered *answered = &current->answered;
    memset(current, 0, sizeof *current);
    *answered = reserve_view_bench_answered(data[0] % 8u, data[1], reservations[data[2] % LISTS]);
    if ((data[3] & 7u) == 0u) answered->call.ticket.tool = data[4];
    answered->reason = data[5];
    answered->field = data[6];
    answered->target = data[7] % 4u;
    answered->include_cancelled = data[8] % 3u;
    view_bench_event_id(answered->event, events[data[9] % LISTS]);
    answered->night = nights[data[10] % LISTS];
    answered->offset = offsets[data[11] % LISTS];
    answered->change = (uint32_t)data[12] * 20000000u;
    if ((data[13] & 1u) != 0u) memset(answered->table, 'T', sizeof answered->table);
    current->tail_bytes = (uint32_t)(rest < TAIL_CAP ? rest : TAIL_CAP);
    memcpy(current->tail, data + HEADER_BYTES, current->tail_bytes);
    answered->text_bytes = (data[14] & 1u) == 0u ? (uint16_t)current->tail_bytes : (uint16_t)data[15];
}

static bool broken_text(core_str_t text, bool reading) {
    const char *wanted = reading ? "the reservations are not available\n" : "the change could not be recorded\n";
    return text.len == strlen(wanted) && memcmp(text.ptr, wanted, text.len) == 0;
}

static bool starts(core_str_t text, const char *prefix) {
    return text.len >= strlen(prefix) && memcmp(text.ptr, prefix, strlen(prefix)) == 0;
}

static bool arguments_agree(const fuzz_case *current, core_str_t text) {
    return text.len == current->tail_bytes + 1u && memcmp(text.ptr, current->tail, current->tail_bytes) == 0 &&
           text.ptr[text.len - 1] == '\n';
}

static bool reading_agrees(const reservations_answered *answered, core_str_t text, bool is_error) {
    if (answered->call.ticket.tool == RESERVATIONS_TOOL_GET) return is_error ? broken_text(text, true) : starts(text, "Reservation ");
    if (is_error) return broken_text(text, true) || starts(text, "offset: expected an integer from 0 to ");
    return text.len <= RESERVATIONS_VIEW_TEXT_BUDGET && text.len > 0 && text.ptr[text.len - 1] == '\n';
}

static bool writing_agrees(const reservations_answered *answered, core_str_t text, bool is_error) {
    if (answered->outcome == RESERVATIONS_OUTCOME_REFUSED && !is_error) return false;
    if (is_error && broken_text(text, false)) return true;
    if (answered->outcome == RESERVATIONS_OUTCOME_REFUSED) return starts(text, "Refused: ");
    return !is_error && starts(text, "Requested; not yet on the website.\nReservation ");
}

static bool plain_agrees(const fuzz_case *current, core_str_t text, bool is_error) {
    const reservations_answered *answered = &current->answered;
    if (answered->outcome == RESERVATIONS_OUTCOME_BAD_ARGUMENTS) return is_error && arguments_agree(current, text);
    if (answered->call.ticket.tool <= RESERVATIONS_TOOL_GET) return reading_agrees(answered, text, is_error);
    if (answered->outcome == RESERVATIONS_OUTCOME_READ) return is_error && broken_text(text, false);
    return writing_agrees(answered, text, is_error);
}

static bool reply_agrees(const fuzz_case *current, core_str_t text, bool is_error) {
    const reservations_answered *answered = &current->answered;
    bool plain = answered->text_bytes == current->tail_bytes && answered->call.ticket.tool < RESERVATIONS_TOOL_COUNT;
    if (text.len == 0 || text.len >= ROWS_TEXT_MAX) return false;
    if (!plain) return is_error && broken_text(text, answered->call.ticket.tool <= RESERVATIONS_TOOL_GET);
    return plain_agrees(current, text, is_error);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static fuzz_case current;
    static view_bench_direct_run run;
    core_str_t text;
    bool is_error = false;
    if (size < HEADER_BYTES) return 0;
    seed_state();
    start_case(&current, data, size);
    run.reads = 3;
    run.with_scratch = true;
    require(reserve_view_bench_direct_is(&current.answered, (const char *)current.tail, current.tail_bytes, &run));
    require(reserve_view_bench_direct_text(&run, &text, &is_error));
    require(reply_agrees(&current, text, is_error));
    return 0;
}
