#include <string.h>

#include "ctest/ctest.h"
#include "systems/demo_front/system/tests/front_rig.h"

enum { ANSWER_ROOM = 70000, CALL_CONN = 21, REFUSED_CONN = 22 };

static char answer[ANSWER_ROOM];

static bool holds(uint32_t length, const char *needle) {
    uint32_t size = (uint32_t)strlen(needle);
    for (uint32_t index = 0; index + size <= length; index++) {
        if (memcmp(answer + index, needle, size) == 0) return true;
    }
    return false;
}

static void t_serve_and_reply_answer_a_call(ctest_t *test) {
    uint32_t last = 0;
    uint32_t length = 0;
    CHECK(test, demo_front_rig_open());
    CHECK_EQ_I64(test, demo_front_rig_push_call(CALL_CONN, demo_front_rig_call_body), EVHOST_OK);
    CHECK_EQ_I64(test, demo_front_rig_run_idle(), EVHOST_OK);
    CHECK(test, demo_front_rig_parts_of(CALL_CONN, &last) > 0u);
    CHECK_EQ_U64(test, last, 1);
    length = demo_front_rig_answer_of(CALL_CONN, answer, sizeof answer);
    CHECK(test, holds(length, "HTTP/1.1 200"));
    CHECK(test, holds(length, demo_front_rig_standin_text) || holds(length, "The stand-in answers."));
    CHECK_EQ_U64(test, demo_front_rig_open_calls(), 0);
    demo_front_rig_close();
}

static void t_a_refusal_routed_back_is_answered_once(ctest_t *test) {
    uint32_t last = 0;
    uint32_t length = 0;
    CHECK(test, demo_front_rig_open());
    CHECK_EQ_I64(test, demo_front_rig_push_call(REFUSED_CONN, demo_front_rig_refuse_body), EVHOST_OK);
    CHECK_EQ_I64(test, demo_front_rig_run_idle(), EVHOST_OK);
    CHECK_EQ_U64(test, demo_front_rig_parts_of(REFUSED_CONN, &last), 0);
    CHECK_EQ_U64(test, demo_front_rig_open_calls(), 1);
    for (uint32_t tick = 0; tick < 3; tick++) {
        CHECK_EQ_I64(test, demo_front_rig_push_tick(), EVHOST_OK);
        CHECK_EQ_I64(test, demo_front_rig_run_idle(), EVHOST_OK);
    }
    CHECK(test, demo_front_rig_parts_of(REFUSED_CONN, &last) > 0u);
    CHECK_EQ_U64(test, last, 1);
    length = demo_front_rig_answer_of(REFUSED_CONN, answer, sizeof answer);
    CHECK(test, !holds(length, "The stand-in answers."));
    CHECK_EQ_U64(test, demo_front_rig_open_calls(), 0);
    demo_front_rig_close();
}

CTEST_SUITE("front_serve",
            {"serve_and_reply_answer_a_call", t_serve_and_reply_answer_a_call},
            {"a_refusal_routed_back_is_answered_once", t_a_refusal_routed_back_is_answered_once})
