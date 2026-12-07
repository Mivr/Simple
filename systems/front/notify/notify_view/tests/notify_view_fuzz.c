#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/front/notify/notify_view/tests/notify_view_bench.h"
#include "systems/front/notify/notify_view/tests/notify_view_model.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { HEADER_BYTES = 16, TAIL_CAP = 255, BULK = 700, KINDS = 12, PICKS = 10, DAYS = 8, OFFSETS = 8, ROOMS = 5 };

static const uint32_t notifications[PICKS] = {0, 1, 2, 5, 6, 7, 40, 2048, 2049, UINT32_MAX};
static const int32_t from_days[DAYS] = {0, 0, 1, 20000, 20800, INT32_MIN, 20700, 5};
static const int32_t to_days[DAYS] = {INT32_MAX, INT32_MAX, 20000, 20790, 20800, 19999, INT32_MAX - 1, 0};
static const uint16_t offsets[OFFSETS] = {0, 0, 1, 2, 5, 40, 2048, UINT16_MAX};
static const uint32_t note_uses[ROOMS] = {0, 131071, 131072, UINT32_MAX, 130000};
static const uint16_t known_kinds[KINDS] = {NOTIFY_KIND_LABOUR_FINDING, NOTIFY_KIND_SCHEDULE_UNAPPROVED, NOTIFY_KIND_COVERAGE,
                                            NOTIFY_KIND_PAYMENT_OVERDUE, NOTIFY_KIND_CARD_GAP, NOTIFY_KIND_ADAPTER_FAILING,
                                            NOTIFY_KIND_INVOICE_UNPAID, NOTIFY_KIND_STATEMENT_MISSING,
                                            NOTIFY_KIND_FISCAL_MISSING, NOTIFY_KIND_UNMATCHED, NOTIFY_KIND_MONTH_OPEN,
                                            NOTIFY_KIND_CLOSED_CHANGED};

typedef struct fuzz_case {
    notify_answered answered;
    unsigned char tail[TAIL_CAP];
    uint32_t tail_bytes;
    uint32_t reads;
    uint32_t variant;
} fuzz_case;

static void require(bool holds) {
    if (!holds) abort();
}

static void put_word(uint8_t *subject, size_t offset, uint32_t value) {
    for (size_t place = 0; place < 4u; place++) subject[offset + place] = (uint8_t)(value >> (8u * place));
}

static void shape_subject(uint8_t *subject, uint16_t kind, uint32_t number) {
    memset(subject, 0, NOTIFY_SUBJECT_BYTES);
    if (kind == NOTIFY_KIND_STATEMENT_MISSING || kind == NOTIFY_KIND_FISCAL_MISSING) {
        subject[0] = (uint8_t)(number % 5u + 1u);
        put_word(subject, 1, 20756);
    } else if (kind == NOTIFY_KIND_LABOUR_FINDING) {
        put_word(subject, 0, number % 7u + 1u);
        put_word(subject, 4, 20790);
        subject[8] = (uint8_t)(number % 4u + 1u);
    } else if (kind == NOTIFY_KIND_CLOSED_CHANGED) {
        put_word(subject, 0, 20756);
        subject[4] = 2;
    } else if (kind == NOTIFY_KIND_UNMATCHED || kind == NOTIFY_KIND_MONTH_OPEN || kind == NOTIFY_KIND_SCHEDULE_UNAPPROVED) {
        put_word(subject, 0, 20787);
    } else if (kind == NOTIFY_KIND_COVERAGE) {
        put_word(subject, 0, 20750u + number % 30u);
    } else {
        put_word(subject, 0, number + 1u);
        if (number % 3u == 0u) put_word(subject, 4, 20700);
    }
}

static void seed_people(void) {
    require(view_bench_open());
    require(notify_view_bench_person(4, notify_view_bench_repeat("\xD0\x96", PEOPLE_NAME_MAX / 2)));
    require(notify_view_bench_person(5, ""));
    require(notify_view_bench_person(6, "a\xFFz"));
}

static void seed_one(uint32_t number) {
    view_bench_raise raise = {.kind = known_kinds[number % KINDS], .night = (int32_t)(number % 5u == 0u ? 20750 + number % 30u : 0),
                              .raised_utc = view_bench_local("2026-11-01", 6, 0) + (int64_t)number * 54321,
                              .amount_cents = number % 4u == 0u ? (int64_t)number * 137 - 5000 : 0, .title = "Title of a notification"};
    shape_subject(raise.subject, raise.kind, number);
    if (number % 11u == 3u) raise.subject[9 + number % 6u] = 1;
    require(view_bench_raise_one(&raise) == number + 1u);
}

static void seed_done(uint32_t notification) {
    const char *note = notification % 6u == 0u ? "" : notify_view_bench_repeat("\xD1\x89x\n", notification % 40u);
    int64_t when = view_bench_local("2026-11-20", 10, 0) + (int64_t)notification * 4321;
    require(view_bench_close(notification, notification % 8u, when, note));
}

static void seed_extremes(void) {
    alerts_list *list = view_bench_list_mut();
    list->records[4].raised_utc = INT64_MIN;
    list->records[5].raised_utc = INT64_MAX;
    list->records[5].night = INT32_MAX;
    list->records[5].amount_cents = INT64_MIN;
    list->records[6].title_bytes = UINT8_MAX;
    list->records[6].amount_cents = INT64_MAX;
    list->records[7].state = ALERTS_STATE_OPEN | ALERTS_STATE_DONE;
    list->records[8].state = 0;
    list->records[9].kind = 1;
    list->records[10].done_by = UINT32_MAX;
    list->records[10].done_utc = INT64_MIN;
    list->records[10].state = ALERTS_STATE_DONE;
    list->records[11].state = ALERTS_STATE_DONE;
    list->records[11].done_utc = INT64_MAX;
    list->records[11].note_bytes = UINT16_MAX;
    list->records[11].note_at = UINT32_MAX;
    list->records[12].night = INT32_MIN;
    list->records[13].title[3] = (char)0xFF;
}

static void seed_state(void) {
    static bool seeded;
    if (seeded) return;
    seeded = true;
    seed_people();
    for (uint32_t number = 0; number < BULK; number++) seed_one(number);
    for (uint32_t notification = 1; notification <= BULK; notification += 3u) {
        if (notification < 15u || notification % 2u == 0u) seed_done(notification);
    }
    seed_extremes();
}

static void start_case(fuzz_case *current, const uint8_t *data, size_t size) {
    size_t rest = size - HEADER_BYTES;
    notify_answered *answered = &current->answered;
    memset(current, 0, sizeof *current);
    *answered = view_bench_marked(data[1] % 8u, notifications[data[2] % PICKS], data[8] % 3u);
    answered->call.ticket.tool = (data[0] & 15u) == 0u ? data[9] : (uint16_t)(data[0] % 2u);
    answered->show = (data[3] & 15u) == 0u ? data[10] : (uint8_t)(1u + data[3] % 3u);
    answered->from_day = from_days[data[4] % DAYS];
    answered->to_day = to_days[data[5] % DAYS];
    answered->offset = offsets[data[6] % OFFSETS];
    answered->reason = data[7] % 12u;
    current->reads = (data[11] & 15u) == 0u ? data[11] >> 6 : 2u;
    current->variant = data[12];
    current->tail_bytes = (uint32_t)(rest < TAIL_CAP ? rest : TAIL_CAP);
    memcpy(current->tail, data + HEADER_BYTES, current->tail_bytes);
    answered->text_bytes = (data[13] & 7u) == 0u ? data[14] : (uint16_t)current->tail_bytes;
}

static void vary_list(const fuzz_case *current, alerts_list *saved) {
    alerts_list *list = view_bench_list_mut();
    saved->n_records = list->n_records;
    saved->n_open = list->n_open;
    saved->note_used = list->note_used;
    if ((current->variant & 3u) == 1u) list->n_records = NOTIFY_CAP;
    if ((current->variant & 3u) == 2u) list->n_records = UINT32_MAX;
    if ((current->variant & 3u) == 3u) list->n_records = 9;
    if ((current->variant & 12u) == 4u) list->n_open = UINT32_MAX;
    if ((current->variant & 12u) == 8u) list->n_open = 0;
    if ((current->variant & 16u) != 0u) list->note_used = note_uses[(current->variant >> 5) % ROOMS];
}

static void restore_list(const alerts_list *saved) {
    alerts_list *list = view_bench_list_mut();
    list->n_records = saved->n_records;
    list->n_open = saved->n_open;
    list->note_used = saved->note_used;
}

static void agree(const fuzz_case *current) {
    static view_bench_run run;
    static model_text wanted;
    static alerts_list saved;
    model_case input = {.answered = &current->answered, .tail = current->tail, .tail_bytes = current->tail_bytes,
                        .list = current->reads >= 1u ? notify_view_bench_list() : NULL,
                        .people = current->reads >= 2u ? view_bench_people_mut() : NULL};
    core_str_t text;
    bool is_error = false;
    run.reads = current->reads;
    vary_list(current, &saved);
    require(view_bench_run_is(&current->answered, (const char *)current->tail, current->tail_bytes, &run));
    require(view_bench_run_text(&run, &text, &is_error));
    notify_view_model_reply(&input, &wanted);
    require(notify_view_model_matches(&wanted, (const unsigned char *)text.ptr, text.len, is_error));
    restore_list(&saved);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static fuzz_case current;
    if (size < HEADER_BYTES) return 0;
    seed_state();
    start_case(&current, data, size);
    agree(&current);
    return 0;
}
