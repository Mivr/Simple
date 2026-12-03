#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/demo_kiosk/desk/desk/tests/desk_bench.h"

enum {
    REFUSED_AREA_BYTES = 4096,
    REFUSED_JOURNAL_BYTES = 65536,
    KIOSK_NUMBER = 1,
    ASK_COUNTER = 3,
    ASK_AMOUNT = 25,
    TALLY_COUNTER_MODULE = 0,
    TALLY_ADD_KIND = 192
};

static _Alignas(8) unsigned char refused_area[REFUSED_AREA_BYTES];
static _Alignas(8) unsigned char refused_journal[REFUSED_JOURNAL_BYTES];
static desk_state refused_desk_state;
static evtest_kit refused_kit;
static bool refusing;

static void refuser_on_waiting(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    if (refusing) (void)ev_reserve(out, DESK_ANSWER, DESK_ANSWER_BYTES);
}

static const ev_handler refuser_handlers[] = {
    {.kind = DESK_WAITING, .least = sizeof(desk_waiting), .entry = &desk_waiting_entry, .handle = refuser_on_waiting},
};

static const ev_module refuser_module = {.name = "desk.refuser", .handlers = refuser_handlers, .handler_count = 1};

static const ev_instance refused_instances[] = {
    {.module = &desk_module, .state = &refused_desk_state, .state_bytes = sizeof refused_desk_state},
    {.module = &refuser_module},
};

static const ev_subsystem refused_subsystem = {
    .name = "desk", .catalog = &desk_catalog, .instances = refused_instances, .instance_count = 2};

static const ev_kind_ref refused_inputs[] = {{DESK_ASK, &desk_ask_entry}};

static bool refused_open(void) {
    evtest_config config = {.system_name = "demo_kiosk", .subsystem = &refused_subsystem,
                            .foreign = &desk_bench_foreign, .module = "desk.desk", .area = refused_area,
                            .area_bytes = sizeof refused_area, .system_number = KIOSK_NUMBER};
    evtest_kit_config extra = {.journal = refused_journal, .journal_bytes = sizeof refused_journal,
                               .inputs = refused_inputs, .input_count = 1};
    refusing = false;
    return evtest_kit_open(&refused_kit, &config, &extra, NULL) == EVTEST_OK;
}

static const desk_book *refused_book(void) {
    return evtest_state(&refused_kit.bench, "desk.book", NULL);
}

static evtest_rc step_ask_of(uint32_t request, uint32_t counter) {
    desk_ask ask = {.request = request, .counter = counter, .amount = ASK_AMOUNT};
    evtest_event event = {.kind = DESK_ASK, .len = sizeof ask, .payload = &ask, .time_us = 1000};
    return evtest_kit_step(&refused_kit, &event);
}

static evtest_rc step_ask(uint32_t request) {
    return step_ask_of(request, ASK_COUNTER);
}

static uint64_t fold_record(uint16_t kind, const void *payload, uint32_t length) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload, .time_us = 900, .stored = true};
    uint64_t seq = evtest_next_seq(&refused_kit.bench);
    return evtest_kit_fold(&refused_kit, &event) == EVTEST_OK ? seq : 0;
}

static uint64_t fold_add(uint32_t request) {
    counts_add add = {.ticket = request, .counter = ASK_COUNTER, .amount = ASK_AMOUNT};
    return fold_record(DESK_BENCH_FOREIGN_ADD, &add, sizeof add);
}

static uint64_t fold_waiting(uint32_t request) {
    desk_waiting waiting = {.request = request};
    return fold_record(DESK_WAITING, &waiting, sizeof waiting);
}

static bool fold_fillers(uint32_t count) {
    desk_ask ask = {.request = 3, .counter = ASK_COUNTER, .amount = ASK_AMOUNT};
    bool folded = true;
    for (uint32_t index = 0; index < count; index++) folded = fold_record(DESK_ASK, &ask, sizeof ask) != 0 && folded;
    return folded;
}

static evtest_rc deliver_and_fold(uint16_t kind, const void *payload, uint32_t length) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload, .time_us = 2000, .stored = true};
    evtest_rc delivered = evtest_kit_deliver(&refused_kit, &event);
    if (delivered != EVTEST_OK) return delivered;
    return evtest_kit_fold_delivery(&refused_kit, &event);
}

static evtest_rc deliver_added(uint32_t request, int64_t total) {
    counts_added added = {.ticket = request, .total = total, .counter = ASK_COUNTER};
    return deliver_and_fold(DESK_BENCH_FOREIGN_ADDED, &added, sizeof added);
}

static evtest_rc deliver_refusal(uint64_t origin_seq, uint16_t origin_system) {
    ev_step_refused refusal = {.at_seq = 40, .origin_seq = origin_seq, .reason = EV_REFUSED_UNDECLARED_EMIT,
                               .module = TALLY_COUNTER_MODULE, .kind = TALLY_ADD_KIND, .emit_kind = 9,
                               .origin_system = origin_system};
    return deliver_and_fold(EV_KIND_STEP_REFUSED, &refusal, sizeof refusal);
}

static uint64_t output_seq_of(uint16_t kind) {
    ev_head head = {0};
    const unsigned char *payload = NULL;
    for (uint32_t index = 0; index < evtest_output_count(&refused_kit.bench); index++) {
        if (evtest_output(&refused_kit.bench, index, &head, &payload) && head.kind == kind) return head.seq;
    }
    return 0;
}

static bool only_answer(uint32_t request, uint16_t outcome, int64_t total, uint32_t counter) {
    desk_answer answer = {.total = total, .counter = counter, .request = request, .outcome = outcome};
    return evtest_only_output(&refused_kit.bench, &(evtest_expect){DESK_ANSWER, sizeof answer, &answer});
}

static bool is_forward_of(uint32_t request) {
    counts_add add = {.ticket = request, .counter = ASK_COUNTER, .amount = ASK_AMOUNT};
    desk_waiting waiting = {.request = request};
    return evtest_output_count(&refused_kit.bench) == 2 &&
           evtest_output_is(&refused_kit.bench, 0, &(evtest_expect){DESK_BENCH_FOREIGN_ADD, sizeof add, &add}) &&
           evtest_output_is(&refused_kit.bench, 1, &(evtest_expect){DESK_WAITING, sizeof waiting, &waiting});
}

static void t_a_refused_step_leaves_the_conversation_open(ctest_t *test) {
    static desk_book empty;
    ev_head head = {0};
    const unsigned char *payload = NULL;
    memset(&empty, 0, sizeof empty);
    CHECK(test, refused_open());
    refusing = true;
    CHECK_EQ_I64(test, step_ask(7), EVTEST_REFUSED);
    CHECK_EQ_U64(test, evtest_output_count(&refused_kit.bench), 1);
    CHECK(test, evtest_output(&refused_kit.bench, 0, &head, &payload));
    CHECK_EQ_U64(test, head.kind, EV_KIND_STEP_REFUSED);
    CHECK_EQ_MEM(test, refused_book(), sizeof empty, &empty, sizeof empty);
    CHECK(test, !desk_bench_bit(refused_book()->forwarded, 7));
    refusing = false;
    CHECK_EQ_I64(test, step_ask(7), EVTEST_OK);
    CHECK(test, is_forward_of(7));
    CHECK_EQ_U64(test, refused_book()->waiting, 1);
    CHECK_EQ_I64(test, deliver_added(7, 42), EVTEST_OK);
    CHECK(test, only_answer(7, DESK_OUTCOME_ADDED, 42, ASK_COUNTER));
    CHECK_EQ_U64(test, refused_book()->waiting, 0);
}

static void t_a_refusal_routed_back_is_answered(ctest_t *test) {
    uint64_t sent;
    CHECK(test, refused_open());
    CHECK_EQ_I64(test, step_ask(7), EVTEST_OK);
    CHECK(test, is_forward_of(7));
    sent = output_seq_of(DESK_BENCH_FOREIGN_ADD);
    CHECK(test, sent != 0);
    CHECK_EQ_U64(test, refused_book()->waiting, 1);
    CHECK_EQ_I64(test, deliver_refusal(sent, KIOSK_NUMBER), EVTEST_OK);
    CHECK(test, only_answer(7, DESK_OUTCOME_OTHER, 0, 0));
    CHECK_EQ_U64(test, refused_book()->waiting, 0);
    CHECK(test, desk_bench_bit(refused_book()->answered, 7));
}

static uint64_t forward_seven(ctest_t *test) {
    CHECK(test, refused_open());
    CHECK_EQ_I64(test, step_ask(7), EVTEST_OK);
    CHECK(test, is_forward_of(7));
    return output_seq_of(DESK_BENCH_FOREIGN_ADD);
}

static void check_silent(ctest_t *test, evtest_rc delivered, uint32_t waiting) {
    CHECK_EQ_I64(test, delivered, EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&refused_kit.bench), 0);
    CHECK_EQ_U64(test, refused_book()->waiting, waiting);
}

static void t_a_rejected_ask_repeated_is_a_duplicate(ctest_t *test) {
    CHECK(test, refused_open());
    CHECK_EQ_I64(test, step_ask_of(4, 0), EVTEST_OK);
    CHECK(test, only_answer(4, DESK_OUTCOME_REJECTED, 0, 0));
    CHECK(test, !desk_bench_bit(refused_book()->forwarded, 4));
    CHECK(test, desk_bench_bit(refused_book()->answered, 4));
    CHECK_EQ_I64(test, step_ask_of(4, ASK_COUNTER), EVTEST_OK);
    CHECK(test, only_answer(4, DESK_OUTCOME_DUPLICATE, 0, ASK_COUNTER));
    CHECK_EQ_U64(test, refused_book()->waiting, 0);
}

static void t_the_book_remembers_the_seq_of_its_own_counts_add(ctest_t *test) {
    uint64_t sent = forward_seven(test);
    uint64_t alone;
    CHECK(test, sent != 0);
    CHECK_EQ_U64(test, refused_book()->sent[7], sent);
    CHECK(test, desk_bench_bit(refused_book()->forwarded, 7));
    CHECK(test, refused_open());
    alone = fold_add(9);
    CHECK(test, alone != 0);
    CHECK_EQ_U64(test, refused_book()->sent[9], alone);
    CHECK(test, !desk_bench_bit(refused_book()->forwarded, 9));
    CHECK_EQ_U64(test, refused_book()->waiting, 0);
}

static void check_match(ctest_t *test, uint64_t sent, uint64_t waiting) {
    CHECK(test, sent != 0 && waiting != 0);
    check_silent(test, deliver_refusal(waiting, KIOSK_NUMBER), 1);
    check_silent(test, deliver_refusal(sent - 1u, KIOSK_NUMBER), 1);
    CHECK_EQ_I64(test, deliver_refusal(sent, KIOSK_NUMBER), EVTEST_OK);
    CHECK(test, only_answer(5, DESK_OUTCOME_OTHER, 0, 0));
    CHECK_EQ_U64(test, refused_book()->waiting, 0);
}

static void t_a_third_record_between_them_does_not_break_the_match(ctest_t *test) {
    uint64_t sent;
    uint64_t waiting;
    CHECK(test, refused_open());
    sent = fold_add(5);
    CHECK(test, fold_fillers(40));
    waiting = fold_waiting(5);
    check_match(test, sent, waiting);
    CHECK(test, refused_open());
    waiting = fold_waiting(5);
    CHECK(test, fold_fillers(40));
    sent = fold_add(5);
    check_match(test, sent, waiting);
}

static void t_a_second_refusal_for_the_same_forward_answers_nothing(ctest_t *test) {
    uint64_t sent = forward_seven(test);
    CHECK_EQ_I64(test, deliver_refusal(sent, KIOSK_NUMBER), EVTEST_OK);
    CHECK(test, only_answer(7, DESK_OUTCOME_OTHER, 0, 0));
    check_silent(test, deliver_refusal(sent, KIOSK_NUMBER), 0);
    CHECK(test, desk_bench_bit(refused_book()->answered, 7));
}

static void t_a_refusal_for_a_request_never_forwarded_answers_nothing(ctest_t *test) {
    uint64_t sent = forward_seven(test);
    CHECK(test, sent != 0);
    check_silent(test, deliver_refusal(sent + 100u, KIOSK_NUMBER), 1);
    check_silent(test, deliver_refusal(0, KIOSK_NUMBER), 1);
    CHECK(test, refused_open());
    check_silent(test, deliver_refusal(0, KIOSK_NUMBER), 0);
    check_silent(test, deliver_refusal(1, KIOSK_NUMBER), 0);
    check_silent(test, deliver_refusal(UINT64_MAX, KIOSK_NUMBER), 0);
}

static void t_a_refusal_from_another_system_number_answers_nothing(ctest_t *test) {
    uint64_t sent = forward_seven(test);
    check_silent(test, deliver_refusal(sent, KIOSK_NUMBER + 1u), 1);
    check_silent(test, deliver_refusal(sent, 0), 1);
    check_silent(test, deliver_refusal(sent, UINT16_MAX), 1);
    CHECK(test, !desk_bench_bit(refused_book()->answered, 7));
    CHECK_EQ_I64(test, deliver_refusal(sent, KIOSK_NUMBER), EVTEST_OK);
    CHECK(test, only_answer(7, DESK_OUTCOME_OTHER, 0, 0));
}

static void t_a_refusal_after_the_reply_answers_nothing(ctest_t *test) {
    uint64_t sent = forward_seven(test);
    CHECK_EQ_I64(test, deliver_added(7, 42), EVTEST_OK);
    CHECK(test, only_answer(7, DESK_OUTCOME_ADDED, 42, ASK_COUNTER));
    check_silent(test, deliver_refusal(sent, KIOSK_NUMBER), 0);
    CHECK(test, desk_bench_bit(refused_book()->answered, 7));
}

static void t_a_retry_after_an_answered_refusal_is_a_duplicate(ctest_t *test) {
    uint64_t sent = forward_seven(test);
    CHECK_EQ_I64(test, deliver_refusal(sent, KIOSK_NUMBER), EVTEST_OK);
    CHECK(test, only_answer(7, DESK_OUTCOME_OTHER, 0, 0));
    CHECK_EQ_I64(test, step_ask(7), EVTEST_OK);
    CHECK(test, only_answer(7, DESK_OUTCOME_DUPLICATE, 0, ASK_COUNTER));
    CHECK_EQ_U64(test, refused_book()->waiting, 0);
}

CTEST_SUITE("desk_refused",
            {"a_refused_step_leaves_the_conversation_open", t_a_refused_step_leaves_the_conversation_open},
            {"a_refusal_routed_back_is_answered", t_a_refusal_routed_back_is_answered},
            {"a_rejected_ask_repeated_is_a_duplicate", t_a_rejected_ask_repeated_is_a_duplicate},
            {"the_book_remembers_the_seq_of_its_own_counts_add", t_the_book_remembers_the_seq_of_its_own_counts_add},
            {"a_third_record_between_them_does_not_break_the_match",
             t_a_third_record_between_them_does_not_break_the_match},
            {"a_second_refusal_for_the_same_forward_answers_nothing",
             t_a_second_refusal_for_the_same_forward_answers_nothing},
            {"a_refusal_for_a_request_never_forwarded_answers_nothing",
             t_a_refusal_for_a_request_never_forwarded_answers_nothing},
            {"a_refusal_from_another_system_number_answers_nothing",
             t_a_refusal_from_another_system_number_answers_nothing},
            {"a_refusal_after_the_reply_answers_nothing", t_a_refusal_after_the_reply_answers_nothing},
            {"a_retry_after_an_answered_refusal_is_a_duplicate", t_a_retry_after_an_answered_refusal_is_a_duplicate})
