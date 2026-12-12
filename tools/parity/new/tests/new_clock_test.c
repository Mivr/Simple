#include <string.h>

#include "apps/club/app/club_app.h"
#include "ctest/ctest.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"
#include "systems/venue/people/catalog/people_catalog.h"
#include "tools/parity/new/tests/newkit.h"

enum { RECORDS = 256, CASE_TIME = 1750000000, MICROS = 1000000, STALL = 100, TICKS = 3 };

static const char quiet_case[] =
    "case quiet\n"
    "at 1750000000\n"
    "tools/list -\n"
    "crash\n"
    "call token:caller01 people.list {}\n"
    "ticks 1\n"
    "crash\n"
    "tools/list token:caller01\n";

static const char clock_case[] =
    "case clock\n"
    "at 1750000000\n"
    "call token:caller01 people.list {}\n"
    "ticks 3\n"
    "at +100\n"
    "call token:caller01 people.list {}\n"
    "at 1740000000\n"
    "call token:caller01 people.list {}\n";

static const char restart_case[] =
    "case restart\n"
    "at 1750000000\n"
    "call token:caller01 people.list {}\n"
    "crash\n"
    "call token:caller01 people.list {}\n"
    "ticks 3\n";

static newkit_record records[RECORDS];

static size_t ticks_missing(uint16_t system, uint16_t kind, uint32_t missed) {
    size_t count = newkit_records(system, kind, records, RECORDS);
    size_t found = 0;
    for (size_t index = 0; index < count; index++) {
        found += records[index].missed == missed ? 1u : 0u;
    }
    return found;
}

static size_t ticks_carrying_at(uint16_t system, uint16_t kind, int64_t time_us) {
    size_t count = newkit_records(system, kind, records, RECORDS);
    size_t found = 0;
    for (size_t index = 0; index < count; index++) {
        found += records[index].missed > 0u && records[index].time_us == time_us ? 1u : 0u;
    }
    return found;
}

static size_t ticks_carrying(uint16_t system, uint16_t kind, uint32_t least) {
    size_t count = newkit_records(system, kind, records, RECORDS);
    size_t found = 0;
    int64_t after_stall = (int64_t)(CASE_TIME + TICKS + STALL) * MICROS;
    for (size_t index = 0; index < count; index++) {
        found += records[index].missed >= least && records[index].time_us >= after_stall ? 1u : 0u;
    }
    return found;
}

static bool ticks_in_order(uint16_t system, uint16_t kind) {
    size_t count = newkit_records(system, kind, records, RECORDS);
    for (size_t index = 1; index < count; index++) {
        if (records[index].time_us < records[index - 1u].time_us) return false;
    }
    return count > 1u;
}

static void t_runs_to_quiescence_between_steps(ctest_t *test) {
    CHECK_EQ_I64(test, newkit_run(quiet_case), PARITY_NEW_OK);
    CHECK(test, newkit_line_holds(1, "{\"name\":\"people\""));
    CHECK(test, newkit_line_holds(1, "{\"name\":\"reservations\""));
    CHECK_EQ_STR(test, newkit_line(3), "3 0 Active people: 1.\\nperson 1: caller01; email caller01@example.org; active\\n");
    CHECK_EQ_STR(test, newkit_line(4), "4 0 ");
    CHECK(test, newkit_line_holds(6, "{\"name\":\"reservations\""));
    CHECK_EQ_U64(test, newkit_runner()->counts.starts, 3);
    CHECK_EQ_U64(test, newkit_runner()->counts.quiesced, 3 + 4);
    CHECK_EQ_U64(test, hostsim_rule_used(&newkit_runner()->sim, newkit_runner()->keys_rule), 3);
    CHECK_EQ_U64(test, newkit_runner()->sim.client_count, 1);
    CHECK(test, hostsim_settled(&newkit_runner()->sim, 1));
    CHECK_EQ_U64(test, newkit_runner()->counts.recycled, 2);
}

static void t_ticks_carry_missed_seconds_as_the_case_moves_the_clock(ctest_t *test) {
    CHECK_EQ_I64(test, newkit_run(clock_case), PARITY_NEW_OK);
    CHECK_EQ_U64(test, ticks_carrying(NEWKIT_FRONT, MCP_CLOCK_TICK, STALL), 1);
    CHECK_EQ_U64(test, ticks_carrying_at(NEWKIT_FRONT, MCP_CLOCK_TICK, (int64_t)(CASE_TIME + 1) * MICROS), 1);
    CHECK_EQ_U64(test, ticks_missing(NEWKIT_FRONT, MCP_CLOCK_TICK, 0), newkit_records(NEWKIT_FRONT, MCP_CLOCK_TICK, records, RECORDS) - 2u);
    CHECK_EQ_U64(test, ticks_carrying_at(NEWKIT_VENUE, PEOPLE_CLOCK_TICK, (int64_t)CASE_TIME * MICROS), 1);
    CHECK_EQ_U64(test, ticks_carrying(NEWKIT_VENUE, PEOPLE_CLOCK_TICK, 1), 0);
    CHECK_EQ_U64(test, newkit_runner()->counts.stalls, 1);
    CHECK_EQ_U64(test, newkit_records(NEWKIT_FRONT, MCP_HTTP_RECEIVED, records, RECORDS), 3);
    CHECK_EQ_I64(test, records[0].time_us, (int64_t)CASE_TIME * MICROS);
    CHECK_EQ_I64(test, records[1].time_us, (int64_t)(CASE_TIME + TICKS + STALL) * MICROS);
    CHECK_EQ_I64(test, records[2].time_us, (int64_t)1740000000 * MICROS);
}

static void t_a_tick_after_a_restart_is_never_earlier_than_the_ticks_before(ctest_t *test) {
    CHECK_EQ_I64(test, newkit_run(restart_case), PARITY_NEW_OK);
    CHECK_EQ_U64(test, newkit_runner()->counts.starts, 2);
    CHECK(test, ticks_in_order(NEWKIT_FRONT, MCP_CLOCK_TICK));
    CHECK(test, ticks_in_order(NEWKIT_VENUE, PEOPLE_CLOCK_TICK));
}

CTEST_SUITE("new_clock",
            {"a_tick_after_a_restart_is_never_earlier_than_the_ticks_before",
             t_a_tick_after_a_restart_is_never_earlier_than_the_ticks_before},
            {"runs_to_quiescence_between_steps", t_runs_to_quiescence_between_steps},
            {"ticks_carry_missed_seconds_as_the_case_moves_the_clock",
             t_ticks_carry_missed_seconds_as_the_case_moves_the_clock})
