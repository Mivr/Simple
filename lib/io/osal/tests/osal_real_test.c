/* osal: the real table (osal_port) over real pthreads. Short; bounded waits only (a failing implementation fails,
 * it never blocks the suite). Public header only. */
#define _POSIX_C_SOURCE 200809L
#include <stdint.h>
#include <string.h>
#include <time.h>

#include "ctest/ctest.h"
#include "lib/base/ports/ports.h"
#include "lib/io/osal/osal.h"

#define ROUNDS 40
#define STACK_BYTES (256u * 1024u)

#define REQUIRE(t, c)                                                                                              \
    do {                                                                                                           \
        bool ok_ = (c);                                                                                            \
        CHECK(t, ok_);                                                                                             \
        if (!ok_) {                                                                                                \
            return;                                                                                                \
        }                                                                                                          \
    } while (0)

_Alignas(64) static unsigned char g_stack[2][STACK_BYTES];

typedef struct shared_t {
    const ports_osal_t *os;
    ports_mutex_t mu;
    ports_cond_t cv;
    int turn;
    int hits[2];
    int fail;
} shared_t;

static shared_t S;

static uint64_t mono_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    uint64_t ms = (uint64_t)ts.tv_sec * 1000u + (uint64_t)ts.tv_nsec / 1000000u;
    return ms == 0 ? 1 : ms;
}

static void side(void *arg) {
    int me = (int)(intptr_t)arg;
    const ports_osal_t *os = S.os;
    for (int i = 0; i < ROUNDS; i++) {
        if (os->ops->mutex_lock(os->ctx, &S.mu) != PORTS_OS_OK) {
            S.fail = 1;
            return;
        }
        while (S.turn != me && !S.fail) {
            if (os->ops->cond_wait_until(os->ctx, &S.cv, &S.mu, mono_ms() + 5000u) != PORTS_OS_OK) {
                S.fail = 1;
            }
        }
        if (!S.fail) {
            S.hits[me]++;
            S.turn = 1 - me;
        }
        (void)os->ops->cond_broadcast(os->ctx, &S.cv);
        (void)os->ops->mutex_unlock(os->ctx, &S.mu);
        if (S.fail) {
            return;
        }
    }
}

static void t_real_threads_ping_pong_and_timed_wait(ctest_t *t) {
    const ports_osal_t *os = osal_port();
    ports_thread_t th0, th1;
    bool inh = false;
    memset(&S, 0, sizeof S);
    S.os = os;
    REQUIRE(t, os != NULL && os->ops != NULL);
    REQUIRE(t, os->ops->mutex_init(os->ctx, &S.mu, true, &inh) == PORTS_OS_OK);
    REQUIRE(t, os->ops->cond_init(os->ctx, &S.cv) == PORTS_OS_OK);
    REQUIRE(t, os->ops->thread_start(os->ctx, &th0, g_stack[0], STACK_BYTES, side, (void *)(intptr_t)0) == PORTS_OS_OK);
    ports_os_err_t rc1 = os->ops->thread_start(os->ctx, &th1, g_stack[1], STACK_BYTES, side, (void *)(intptr_t)1);
    CHECK_EQ_I64(t, rc1, PORTS_OS_OK);
    if (rc1 != PORTS_OS_OK) {
        /* let the first thread end: it waits for turn 1 and gives up when fail is set */
        (void)os->ops->mutex_lock(os->ctx, &S.mu);
        S.fail = 1;
        (void)os->ops->cond_broadcast(os->ctx, &S.cv);
        (void)os->ops->mutex_unlock(os->ctx, &S.mu);
        (void)os->ops->thread_join(os->ctx, &th0);
        return;
    }
    CHECK_EQ_I64(t, os->ops->thread_join(os->ctx, &th0), PORTS_OS_OK);
    CHECK_EQ_I64(t, os->ops->thread_join(os->ctx, &th1), PORTS_OS_OK);
    CHECK_EQ_I64(t, S.hits[0], ROUNDS);
    CHECK_EQ_I64(t, S.hits[1], ROUNDS);
    CHECK_EQ_I64(t, S.fail, 0);
    CHECK_EQ_I64(t, os->ops->thread_join(os->ctx, &th0), PORTS_OS_E_ARG);

    /* a timed wait nobody signals times out, not before its deadline, with the mutex held again */
    CHECK_EQ_I64(t, os->ops->mutex_lock(os->ctx, &S.mu), PORTS_OS_OK);
    uint64_t d = mono_ms() + 20u;
    CHECK_EQ_I64(t, os->ops->cond_wait_until(os->ctx, &S.cv, &S.mu, d), PORTS_OS_E_TIMEOUT);
    CHECK(t, mono_ms() >= d);
    /* an already-passed deadline times out at once */
    CHECK_EQ_I64(t, os->ops->cond_wait_until(os->ctx, &S.cv, &S.mu, 1), PORTS_OS_E_TIMEOUT);
    CHECK_EQ_I64(t, os->ops->mutex_unlock(os->ctx, &S.mu), PORTS_OS_OK);
    CHECK_EQ_I64(t, os->ops->cond_signal(os->ctx, &S.cv), PORTS_OS_OK);
    CHECK_EQ_I64(t, os->ops->cond_broadcast(os->ctx, &S.cv), PORTS_OS_OK);
    CHECK_EQ_I64(t, os->ops->cond_destroy(os->ctx, &S.cv), PORTS_OS_OK);
    CHECK_EQ_I64(t, os->ops->mutex_destroy(os->ctx, &S.mu), PORTS_OS_OK);
}

static void quick(void *arg) { (*(int *)arg)++; }

static void t_real_thread_runs_fn_and_handle_rules(ctest_t *t) {
    const ports_osal_t *os = osal_port();
    ports_thread_t th, zero;
    static int ran;
    ran = 0;
    memset(&zero, 0, sizeof zero);
    REQUIRE(t, os != NULL && os->ops != NULL);
    CHECK_EQ_I64(t, os->ops->thread_start(os->ctx, NULL, g_stack[0], STACK_BYTES, quick, (void *)&ran), PORTS_OS_E_ARG);
    CHECK_EQ_I64(t, os->ops->thread_start(os->ctx, &th, g_stack[0], STACK_BYTES, NULL, NULL), PORTS_OS_E_ARG);
    CHECK_EQ_I64(t, os->ops->thread_start(os->ctx, &th, NULL, STACK_BYTES, quick, (void *)&ran), PORTS_OS_E_STACK);
    CHECK_EQ_I64(t, os->ops->thread_start(os->ctx, &th, g_stack[0], 1024, quick, (void *)&ran), PORTS_OS_E_STACK);
    CHECK_EQ_I64(t, os->ops->thread_start(os->ctx, &th, g_stack[0], OSAL_STACK_MIN, quick, (void *)&ran), PORTS_OS_E_STACK);
    CHECK_EQ_I64(t, os->ops->thread_join(os->ctx, &zero), PORTS_OS_E_ARG);
    CHECK_EQ_I64(t, os->ops->thread_join(os->ctx, NULL), PORTS_OS_E_ARG);
    CHECK_EQ_I64(t, ran, 0);
    /* an unaligned caller stack of the minimum size works */
    REQUIRE(t, os->ops->thread_start(os->ctx, &th, g_stack[0] + 5, OSAL_STACK_MIN + OSAL_STACK_RESERVE + 16,
                                     quick, (void *)&ran) == PORTS_OS_OK);
    CHECK_EQ_I64(t, os->ops->thread_join(os->ctx, &th), PORTS_OS_OK);
    CHECK_EQ_I64(t, ran, 1);
    CHECK_EQ_I64(t, os->ops->thread_join(os->ctx, &th), PORTS_OS_E_ARG);
    /* the handle can be reused */
    REQUIRE(t, os->ops->thread_start(os->ctx, &th, g_stack[1], STACK_BYTES, quick, (void *)&ran) == PORTS_OS_OK);
    CHECK_EQ_I64(t, os->ops->thread_join(os->ctx, &th), PORTS_OS_OK);
    CHECK_EQ_I64(t, ran, 2);
}

static void t_real_mutex_cond_lifecycle(ctest_t *t) {
    const ports_osal_t *os = osal_port();
    ports_mutex_t m, m2;
    ports_cond_t c;
    bool inh = false;
    REQUIRE(t, os != NULL && os->ops != NULL);
    CHECK_EQ_I64(t, os->ops->mutex_init(os->ctx, NULL, false, &inh), PORTS_OS_E_ARG);
    CHECK_EQ_I64(t, os->ops->cond_init(os->ctx, NULL), PORTS_OS_E_ARG);
    REQUIRE(t, os->ops->mutex_init(os->ctx, &m, false, &inh) == PORTS_OS_OK);
    CHECK(t, !inh);
    REQUIRE(t, os->ops->mutex_init(os->ctx, &m2, true, NULL) == PORTS_OS_OK);
    inh = false;
    ports_mutex_t m3;
    REQUIRE(t, os->ops->mutex_init(os->ctx, &m3, true, &inh) == PORTS_OS_OK); /* inh is true or false, both fine */
    CHECK_EQ_I64(t, os->ops->mutex_lock(os->ctx, &m), PORTS_OS_OK);
    CHECK_EQ_I64(t, os->ops->mutex_unlock(os->ctx, &m), PORTS_OS_OK);
    CHECK_EQ_I64(t, os->ops->mutex_lock(os->ctx, &m2), PORTS_OS_OK);
    CHECK_EQ_I64(t, os->ops->mutex_unlock(os->ctx, &m2), PORTS_OS_OK);
    REQUIRE(t, os->ops->cond_init(os->ctx, &c) == PORTS_OS_OK);
    CHECK_EQ_I64(t, os->ops->cond_signal(os->ctx, &c), PORTS_OS_OK);
    CHECK_EQ_I64(t, os->ops->cond_broadcast(os->ctx, &c), PORTS_OS_OK);
    CHECK_EQ_I64(t, os->ops->cond_wait_until(os->ctx, NULL, &m, 5), PORTS_OS_E_ARG);
    CHECK_EQ_I64(t, os->ops->cond_wait_until(os->ctx, &c, NULL, 5), PORTS_OS_E_ARG);
    CHECK_EQ_I64(t, os->ops->mutex_lock(os->ctx, &m), PORTS_OS_OK);
    CHECK_EQ_I64(t, os->ops->cond_wait_until(os->ctx, &c, &m, 1), PORTS_OS_E_TIMEOUT);
    CHECK_EQ_I64(t, os->ops->mutex_unlock(os->ctx, &m), PORTS_OS_OK); /* m was re-acquired */
    CHECK_EQ_I64(t, os->ops->cond_destroy(os->ctx, &c), PORTS_OS_OK);
    CHECK_EQ_I64(t, os->ops->mutex_destroy(os->ctx, &m), PORTS_OS_OK);
    CHECK_EQ_I64(t, os->ops->mutex_destroy(os->ctx, &m2), PORTS_OS_OK);
    CHECK_EQ_I64(t, os->ops->mutex_destroy(os->ctx, &m3), PORTS_OS_OK);
}

static void t_real_priority_asks_never_lower(ctest_t *t) {
    const ports_osal_t *os = osal_port();
    int32_t nice = 99;
    ports_os_prio_ask_t ask;
    REQUIRE(t, os != NULL && os->ops != NULL);
    ports_os_err_t rc = os->ops->thread_nice(os->ctx, &nice);
    CHECK(t, rc == PORTS_OS_OK || rc == PORTS_OS_E_UNSUPPORTED);
    if (rc == PORTS_OS_OK) {
        CHECK(t, nice >= -20 && nice <= 19);
        ask.kind = PORTS_OS_PRIO_NICE;
        ask.value = nice; /* the current value: nothing to change */
        CHECK_EQ_I64(t, os->ops->thread_prio_apply(os->ctx, &ask), PORTS_OS_OK);
        if (nice < 19) {
            ask.value = nice + 1; /* a lower priority is refused and changes nothing */
            CHECK_EQ_I64(t, os->ops->thread_prio_apply(os->ctx, &ask), PORTS_OS_E_PERM);
            int32_t again = 99;
            CHECK_EQ_I64(t, os->ops->thread_nice(os->ctx, &again), PORTS_OS_OK);
            CHECK_EQ_I64(t, again, nice);
        }
    } else {
        CHECK_EQ_I64(t, nice, 99);
    }
    CHECK_EQ_I64(t, os->ops->thread_nice(os->ctx, NULL), PORTS_OS_E_ARG);
    ask.kind = PORTS_OS_PRIO_QOS_UI;
    ask.value = 0;
    CHECK_EQ_I64(t, os->ops->thread_prio_apply(os->ctx, &ask), PORTS_OS_E_UNSUPPORTED);
    ask.kind = PORTS_OS_PRIO_FIFO;
    ask.value = 100;
    CHECK_EQ_I64(t, os->ops->thread_prio_apply(os->ctx, &ask), PORTS_OS_E_ARG);
    ask.value = 0;
    CHECK_EQ_I64(t, os->ops->thread_prio_apply(os->ctx, &ask), PORTS_OS_E_ARG);
    ask.kind = PORTS_OS_PRIO_NICE;
    ask.value = 20;
    CHECK_EQ_I64(t, os->ops->thread_prio_apply(os->ctx, &ask), PORTS_OS_E_ARG);
    ask.value = -21;
    CHECK_EQ_I64(t, os->ops->thread_prio_apply(os->ctx, &ask), PORTS_OS_E_ARG);
    CHECK_EQ_I64(t, os->ops->thread_prio_apply(os->ctx, NULL), PORTS_OS_E_ARG);
}

CTEST_SUITE("osal_real",
    {"real_threads_ping_pong_and_timed_wait", t_real_threads_ping_pong_and_timed_wait},
    {"real_thread_runs_fn_and_handle_rules", t_real_thread_runs_fn_and_handle_rules},
    {"real_mutex_cond_lifecycle", t_real_mutex_cond_lifecycle},
    {"real_priority_asks_never_lower", t_real_priority_asks_never_lower})
