#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/venue/feedback/feedback_view/tests/feedback_view_bench.h"
#include "systems/venue/feedback/feedback_view/tests/feedback_view_model.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { HEADER_BYTES = 16, TAIL_CAP = 255, TABLE = 12, POSITIONS = 14, STORY = 22, LONG_COMMENTS = 30 };

static const uint32_t requests[TABLE] = {0, 1, 2, 3, 4, 5, 6, 7, 1024, 1025, UINT32_MAX, 9};
static const uint32_t positions[POSITIONS] = {0, 1, 2, 3, 5, 19, 20, 21, 25, 29, 30, 31, 45, UINT32_MAX};
static const int64_t known_times[4] = {VB_NOW, VB_NOW - 30 * VB_DAY, VB_NOW + 5 * VB_DAY, VB_NOW + 5 * VB_DAY + 1};

typedef struct fuzz_case {
    feedback_answered answered;
    unsigned char tail[TAIL_CAP];
    uint32_t tail_bytes;
    int64_t seconds;
    bool known;
} fuzz_case;

static void require(bool holds) {
    if (!holds) abort();
}

static void seed_people(void) {
    require(view_bench_standard());
    require(feedback_view_bench_person(4, view_bench_repeat("\xD0\x96", PEOPLE_NAME_MAX / 2)));
    require(feedback_view_bench_person(5, ""));
}

static void seed_requests(void) {
    view_bench_new first = {.author = VB_MIRA, .kind = FEEDBACK_KIND_FEATURE, .when = VB_NOW - 2 * VB_DAY, .title = "Export sales",
                            .body = "line one\nline two\n\nline four"};
    view_bench_new partial = {.author = VB_DARA, .kind = FEEDBACK_KIND_BUG, .missing = FEEDBACK_MISSING_ALL, .when = VB_NOW};
    view_bench_new wide = {.author = 4, .kind = FEEDBACK_KIND_FEATURE, .when = VB_NOW - 20 * VB_DAY,
                           .title = view_bench_repeat("\xD0\xB6", FEEDBACK_TITLE_MAX / 2)};
    require(feedback_view_bench_request(&first) == 1);
    require(view_bench_bug(VB_TEO, VB_NOW - 9 * VB_DAY, "Lights stay on") == 2);
    require(feedback_view_bench_request(&partial) == 3);
    require(view_bench_feature(9, VB_NOW, "Unknown author") == 4);
    require(view_bench_feature(VB_MIRA, VB_NOW - VB_DAY, "Copy") == 5);
    require(feedback_view_bench_request(&wide) == 6);
}

static void seed_story(void) {
    for (int64_t step = 1; step <= STORY; step++) {
        view_bench_move move = {.person = step % 3 == 0 ? 9u : VB_TEO, .request = 1,
                                .status = step % 2 == 1 ? FEEDBACK_STATUS_PLANNED : FEEDBACK_STATUS_ACCEPTED,
                                .when = VB_NOW - 2 * VB_DAY + step * VB_MINUTE, .note = step % 4 == 0 ? "a note\xFF" : NULL};
        require(view_bench_move_to(&move));
    }
    view_bench_move copy = {.person = VB_TEO, .request = 5, .status = FEEDBACK_STATUS_DUPLICATE, .duplicate_of = 1, .when = VB_NOW};
    view_bench_edit both = {.person = VB_MIRA, .request = 1, .edits = FEEDBACK_EDITS_ALL, .when = VB_NOW - VB_HOUR,
                            .title = "Export sales by weekday", .body = "new body"};
    view_bench_edit gone = {.person = VB_MIRA, .request = 1, .edits = FEEDBACK_EDITS_BODY, .when = VB_NOW - VB_MINUTE};
    require(view_bench_move_to(&copy) && view_bench_edit_to(&both) && view_bench_edit_to(&gone));
}

static void seed_comments(void) {
    for (uint32_t number = 0; number < LONG_COMMENTS; number++) {
        const char *text = view_bench_join(view_bench_repeat("b\n", FEEDBACK_COMMENT_MAX / 2 - 1), "zz");
        require(view_bench_comment(number % 2 == 0 ? VB_DARA : 4, 1, VB_NOW - 3 * VB_DAY + number, text));
    }
    require(view_bench_comment(VB_TEO, 2, VB_NOW - VB_DAY, "short"));
    require(view_bench_partial_comment(VB_MIRA, 2, VB_NOW, ""));
    require(view_bench_comment(9, 6, VB_NOW, "tab\there\n\tnext"));
}

static void seed_extremes(void) {
    requests_book *book = view_bench_book_mut();
    book->request[3].created_utc = INT64_MIN;
    book->request[3].changed_utc = INT64_MAX;
    book->request[3].edited_utc = INT64_MIN + 1;
    book->request[3].commented_utc = INT64_MAX;
    book->request[3].changed_by = UINT32_MAX;
    book->request[3].n_comments = UINT16_MAX;
    book->request[4].prev_status = UINT8_MAX;
    book->request[5].kind = 9;
    book->request[5].duplicate_of = UINT32_MAX;
    book->change[5].time_utc = INT64_MIN;
    book->comment[5].created_utc = INT64_MAX;
}

static void seed_state(void) {
    static bool seeded;
    if (seeded) return;
    seeded = true;
    seed_people();
    seed_requests();
    seed_story();
    seed_comments();
    seed_extremes();
}

static void start_case(fuzz_case *current, const uint8_t *data, size_t size) {
    size_t rest = size - HEADER_BYTES;
    feedback_answered *answered = &current->answered;
    memset(current, 0, sizeof *current);
    *answered = feedback_view_bench_answered((uint16_t)(data[0] % 8u), data[1] % 6u, requests[data[2] % TABLE]);
    if ((data[3] & 7u) == 0u) answered->call.ticket.tool = data[4];
    answered->reason = data[5];
    answered->position = positions[data[6] % POSITIONS];
    answered->word = data[7] % 14u;
    answered->kind = data[8] % 4u;
    answered->mine = data[9] % 3u;
    answered->missing = data[10] % 4u;
    answered->duplicate_of = requests[data[11] % TABLE];
    answered->call.ticket.person = data[12] % 6u;
    current->known = data[13] % 6u != 4u;
    current->seconds = data[13] % 6u == 5u ? INT64_MAX / 1000000 : known_times[data[13] % 4u];
    current->tail_bytes = (uint32_t)(rest < TAIL_CAP ? rest : TAIL_CAP);
    memcpy(current->tail, data + HEADER_BYTES, current->tail_bytes);
    answered->text_bytes = (data[14] & 1u) == 0u ? (uint16_t)current->tail_bytes : (uint16_t)data[15];
}

static void agree(const fuzz_case *current) {
    static view_bench_direct_run run;
    static model_text wanted;
    model_case input = {.answered = &current->answered, .tail = current->tail, .tail_bytes = current->tail_bytes,
                        .book = feedback_view_bench_book(), .people = feedback_view_bench_people(), .now = current->seconds,
                        .time_known = current->known};
    core_str_t text;
    bool is_error = false;
    if (current->known) view_bench_now(current->seconds);
    else view_bench_time_unknown();
    run.reads = 2;
    require(view_bench_direct_is(&current->answered, (const char *)current->tail, current->tail_bytes, &run));
    require(view_bench_direct_text(&run, &text, &is_error));
    model_reply(&input, &wanted);
    require(feedback_view_model_matches(&wanted, (const unsigned char *)text.ptr, text.len, is_error));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static fuzz_case current;
    if (size < HEADER_BYTES) return 0;
    seed_state();
    start_case(&current, data, size);
    agree(&current);
    return 0;
}
