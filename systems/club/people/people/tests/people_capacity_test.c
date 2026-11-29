#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/people/people/people.h"

const ev_t *pfx_ev(uint16_t type, const void *payload, size_t n);
const ev_t *pfx_add(const char *name, const char *email);
const ev_t *pfx_rename(uint32_t person, const char *name);
const ev_t *pfx_set_email(uint32_t person, const char *email);
const ev_t *pfx_remove(uint32_t person);
const ev_t *pfx_fact(uint16_t type, uint32_t person, const char *text);
unsigned pfx_react(const people_slice_t *s, const ev_t *command, ev_t *out, uint8_t cap);
uint32_t pfx_person(people_slice_t *s, const char *name, const char *email);
uint8_t pfx_reason(const people_slice_t *s, const ev_t *command);

enum { LOG_CAP = 64 };

static people_slice_t g_s, g_again;
static ev_t g_log[LOG_CAP];
static unsigned g_n_log;

static uint32_t add_numbered(uint32_t i) {
    char email[32] = "staff000@example.com";
    email[5] = (char)('0' + i / 100);
    email[6] = (char)('0' + i / 10 % 10);
    email[7] = (char)('0' + i % 10);
    return pfx_person(&g_s, "", email);
}

static void fill_through_the_reactor(uint32_t n) {
    uint32_t i;
    memset(&g_s, 0, sizeof g_s);
    for (i = 1; i <= n; i++) (void)add_numbered(i);
}

static void t_the_128th_add_succeeds_with_id_128(ctest_t *t) {
    fill_through_the_reactor(PEOPLE_CAP - 1u);
    CHECK_EQ_U64(t, people_count(&g_s), 127);
    CHECK_EQ_U64(t, add_numbered(128), 128);
    CHECK_EQ_U64(t, people_count(&g_s), 128);
    CHECK(t, people_active(&g_s, 128));
    CHECK_EQ_U64(t, people_by_email(&g_s, people_email(&g_s, 128)), 128);
}

static void t_the_129th_add_is_full(ctest_t *t) {
    fill_through_the_reactor(PEOPLE_CAP);
    CHECK_EQ_U64(t, pfx_reason(&g_s, pfx_add("Late Example", "late@example.com")), PEOPLE_REJECT_FULL);
    CHECK_EQ_U64(t, pfx_reason(&g_s, pfx_add("Late Example", "")), PEOPLE_REJECT_FULL);
}

static void t_removed_people_still_count(ctest_t *t) {
    ev_t out[2];
    uint32_t i;
    fill_through_the_reactor(PEOPLE_CAP);
    for (i = 1; i <= PEOPLE_CAP; i += 2) {
        CHECK_EQ_U64(t, pfx_react(&g_s, pfx_remove(i), out, 2), 1);
        people_fold(&g_s, &out[0]);
    }
    CHECK(t, !people_active(&g_s, 1));
    CHECK_EQ_U64(t, people_count(&g_s), 128);
    CHECK_EQ_U64(t, pfx_reason(&g_s, pfx_add("Late Example", "")), PEOPLE_REJECT_FULL);
}

static void fold_twice_is_fold_once(ctest_t *t, uint16_t type, uint32_t person, const char *text) {
    const ev_t *e;
    memset(&g_s, 0, sizeof g_s);
    (void)pfx_person(&g_s, "Ana Example", "ana@example.com");
    e = pfx_fact(type, person, text);
    people_fold(&g_s, e);
    g_again = g_s;
    people_fold(&g_s, e);
    CHECK_EQ_MEM(t, &g_s, sizeof g_s, &g_again, sizeof g_again);
}

static void t_state_facts_applied_twice_leave_the_same_bytes(ctest_t *t) {
    fold_twice_is_fold_once(t, PEOPLE_ADDED, 2, "Mira Example");
    fold_twice_is_fold_once(t, PEOPLE_NAMED, 1, "Ana Renamed");
    fold_twice_is_fold_once(t, PEOPLE_EMAIL_SET, 1, "ana.new@example.com");
    fold_twice_is_fold_once(t, PEOPLE_EMAIL_SET, 1, "");
    fold_twice_is_fold_once(t, PEOPLE_REMOVED, 1, "");
}

static void t_the_same_set_twice_adds_nothing(ctest_t *t) {
    ev_t out[2], rename = *pfx_rename(1, "Ana Renamed"), email = *pfx_set_email(1, "ana.new@example.com");
    memset(&g_s, 0, sizeof g_s);
    (void)pfx_person(&g_s, "Ana Example", "ana@example.com");
    CHECK_EQ_U64(t, pfx_react(&g_s, &rename, out, 2), 1);
    people_fold(&g_s, &out[0]);
    CHECK_EQ_U64(t, pfx_react(&g_s, &email, out, 2), 1);
    people_fold(&g_s, &out[0]);
    g_again = g_s;
    CHECK_EQ_U64(t, pfx_react(&g_s, &rename, out, 2), 0);
    CHECK_EQ_U64(t, pfx_react(&g_s, &email, out, 2), 0);
    CHECK_EQ_MEM(t, &g_s, sizeof g_s, &g_again, sizeof g_again);
}

static void live(const ev_t *command) {
    ev_t out[2];
    unsigned n = pfx_react(&g_s, command, out, 2), i;
    for (i = 0; i < n && i < 2 && g_n_log < LOG_CAP; i++) {
        people_fold(&g_s, &out[i]);
        g_log[g_n_log++] = out[i];
    }
}

static void run_a_mixed_script(void) {
    memset(&g_s, 0, sizeof g_s);
    g_n_log = 0;
    live(pfx_add("Ana Example", "ana@example.com"));
    live(pfx_add("", "mira@example.com"));
    live(pfx_add("Иван Пример", ""));
    live(pfx_rename(2, "Mira Example"));
    live(pfx_set_email(3, "ivan@example.com"));
    live(pfx_set_email(1, "MIRA@example.com"));
    live(pfx_remove(2));
    live(pfx_set_email(1, "MIRA@example.com"));
    live(pfx_rename(2, "Mira Again"));
    live(pfx_add("Mira Again", "mira.again@example.com"));
    live(pfx_set_email(3, ""));
    live(pfx_remove(9));
}

static void t_replaying_the_facts_rebuilds_the_same_bytes(ctest_t *t) {
    unsigned i;
    run_a_mixed_script();
    CHECK_EQ_U64(t, g_n_log, 15);
    CHECK_EQ_U64(t, g_s.n_people, 4);
    CHECK_EQ_U64(t, g_s.n_rejected, 3);
    memset(&g_again, 0, sizeof g_again);
    for (i = 0; i < g_n_log; i++) people_fold(&g_again, &g_log[i]);
    CHECK_EQ_MEM(t, &g_again, sizeof g_again, &g_s, sizeof g_s);
}

CTEST_SUITE("people_capacity",
    {"the_128th_add_succeeds_with_id_128", t_the_128th_add_succeeds_with_id_128},
    {"the_129th_add_is_full", t_the_129th_add_is_full},
    {"removed_people_still_count", t_removed_people_still_count},
    {"state_facts_applied_twice_leave_the_same_bytes", t_state_facts_applied_twice_leave_the_same_bytes},
    {"the_same_set_twice_adds_nothing", t_the_same_set_twice_adds_nothing},
    {"replaying_the_facts_rebuilds_the_same_bytes", t_replaying_the_facts_rebuilds_the_same_bytes})
