#include <string.h>

#include "apps/club/app/club_app.h"
#include "apps/club/clubd/clubd_root.h"
#include "ctest/ctest.h"
#include "lib/sim/simfs/simfs.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"
#include "tools/parity/new/src/new_internal.h"
#include "tools/parity/new/tests/newkit.h"

enum { RECORDS = 64, CASE_TIME = 1750000000, MICROS = 1000000, FILE_ROOM = 1048576 };

static const char simulated_case[] =
    "case simulated\n"
    "at 1750000000\n"
    "call token:caller01 people.add {\"name\":\"Ann Example\",\"email\":\"ann@example.org\"}\n"
    "capture P_ID \"person \" \":\"\n"
    "ticks 3\n"
    "at +3600\n"
    "call token:caller01@example.org people.update {\"person\":$P_ID,\"name\":\"Ann B\"}\n"
    "call token:caller02 list_people {}\n"
    "at 1749000000\n"
    "call token:caller02 people.add {\"name\":\"Di Example\"}\n";

static const char twice_case[] =
    "case twice\n"
    "at 1760000000\n"
    "initialize\n"
    "call token:caller03 add_person {\"name\":\"Bo Example\"}\n"
    "ticks 2\n"
    "crash\n"
    "call - people.list {}\n"
    "call token:caller03 people.list {}\n"
    "tools/list -\n";

static newkit_record records[RECORDS];
static char first[1 << 20];
static unsigned char first_file[FILE_ROOM];
static unsigned char second_file[FILE_ROOM];

static size_t read_file(unsigned char *room) {
    ports_kfs_t files = newkit_files();
    size_t length = 0;
    if (files.ops->read_all(files.ctx, parity_new_file_name(), room, FILE_ROOM, &length) != PORTS_KFS_OK) {
        return 0;
    }
    return length;
}

static void t_a_case_runs_on_the_new_app(ctest_t *test) {
    CHECK_EQ_I64(test, newkit_run(simulated_case), PARITY_NEW_OK);
    CHECK_EQ_STR(test, newkit_line(0), "case simulated");
    CHECK_EQ_STR(test, newkit_line(1), "1 0 Added.\\nperson 2: Ann Example; email ann@example.org; active\\n");
    CHECK_EQ_STR(test, newkit_line(2), "2 0 2");
    CHECK_EQ_STR(test, newkit_line(3), "3 0 ");
    CHECK_EQ_STR(test, newkit_line(4), "4 0 Updated.\\nperson 2: Ann B; email ann@example.org; active\\n");
    CHECK(test, newkit_line_holds(5, "person 3: caller02; email caller02@example.org; active"));
    CHECK_EQ_STR(test, newkit_line(6), "6 0 Added.\\nperson 4: Di Example; no email; active\\n");
    CHECK_EQ_U64(test, newkit_records(NEWKIT_FRONT, MCP_HTTP_RECEIVED, records, RECORDS), 4);
    CHECK_EQ_I64(test, records[0].time_us, (int64_t)CASE_TIME * MICROS);
    CHECK_EQ_I64(test, records[1].time_us, (int64_t)(CASE_TIME + 3 + 3600) * MICROS);
    CHECK_EQ_U64(test, newkit_runner()->settle_count, 6);
    CHECK(test, newkit_runner()->settle[4].landed_s >= CASE_TIME + 3 + 3600);
    CHECK_EQ_I64(test, records[2].time_us, newkit_runner()->settle[4].landed_s * MICROS);
    CHECK_EQ_I64(test, records[3].time_us, (int64_t)(CASE_TIME - 1000000) * MICROS);
    CHECK_EQ_U64(test, newkit_runner()->counts.starts, 1);
    CHECK_EQ_U64(test, newkit_runner()->counts.requests, 4);
}

static void t_same_case_twice_same_transcript(ctest_t *test) {
    size_t first_bytes;
    CHECK_EQ_I64(test, newkit_run(twice_case), PARITY_NEW_OK);
    CHECK(test, strlen(newkit_transcript()) < sizeof first);
    strncpy(first, newkit_transcript(), sizeof first - 1u);
    first_bytes = read_file(first_file);
    CHECK(test, first_bytes > 0);
    CHECK_EQ_I64(test, newkit_run(twice_case), PARITY_NEW_OK);
    CHECK_EQ_STR(test, newkit_transcript(), first);
    CHECK_EQ_U64(test, read_file(second_file), first_bytes);
    CHECK(test, memcmp(first_file, second_file, first_bytes) == 0);
    CHECK(test, newkit_line_starts(1, "1 0 {\"jsonrpc\":\"2.0\",\"id\":1,\"result\":{\"protocolVersion\":\"2025-11-25\""));
    CHECK_EQ_STR(test, newkit_line(5), "5 1 Refused: no signed-in caller. This server answers tool calls only for requests "
                                       "that pass its sign-in proxy.");
    CHECK(test, newkit_line_holds(6, "person 2: Bo Example; no email; active"));
    CHECK(test, newkit_line_starts(7, "7 0 {\"jsonrpc\":\"2.0\",\"id\":1,\"result\":{\"tools\":[{\"name\":\"calendar\""));
    CHECK_EQ_U64(test, newkit_runner()->counts.starts, 2);
}

static void t_keeps_the_new_file(ctest_t *test) {
    size_t file_bytes;
    CHECK_EQ_I64(test, newkit_run(simulated_case), PARITY_NEW_OK);
    file_bytes = newkit_file_bytes();
    CHECK(test, file_bytes > 0);
    CHECK_EQ_I64(test, newkit_run_again("case later\nat 1760000000\ncall token:caller04 people.list {}\n"), PARITY_NEW_OK);
    CHECK(test, newkit_line_holds(1, "Active people: 5.\\nperson 1: caller01"));
    CHECK(test, newkit_line_holds(1, "person 2: Ann B; email ann@example.org"));
    CHECK(test, newkit_line_holds(1, "person 5: caller04; email caller04@example.org"));
    CHECK(test, newkit_file_bytes() > file_bytes);
    CHECK_EQ_U64(test, newkit_records(NEWKIT_FRONT, MCP_HTTP_RECEIVED, records, RECORDS), 5);
}

static void t_an_unknown_token_stops_the_case(ctest_t *test) {
    CHECK_EQ_I64(test, newkit_run("case unknown\nat 1750000000\ncall token:nobody people.list {}\n"), PARITY_NEW_E_TOKEN);
    CHECK_EQ_STR(test, newkit_transcript(), "case unknown\n");
    CHECK_EQ_I64(test, parity_new_run(newkit_runner(), NULL, NULL), PARITY_NEW_E_ARG);
    CHECK_EQ_STR(test, parity_new_rc_text(PARITY_NEW_E_TOKEN), "a token name the key fixture does not hold");
    CHECK_EQ_STR(test, parity_new_rc_text((parity_new_rc)99), "unknown result");
}

static void t_a_runner_without_files_refuses_the_case(ctest_t *test) {
    static char spare_room[64];
    core_buf_t spare;
    const case_file *kept;
    CHECK(test, core_buf_init(&spare, spare_room, sizeof spare_room));
    CHECK_EQ_I64(test, newkit_run("case none\nat 1750000000\ntools/list -\n"), PARITY_NEW_OK);
    kept = newkit_runner()->file;
    CHECK(test, kept != NULL);
    parity_new_prepare(newkit_runner(), (ports_kfs_t){NULL, NULL}, (parity_new_bodies){NULL, NULL});
    CHECK_EQ_I64(test, parity_new_run(newkit_runner(), kept, &spare), PARITY_NEW_E_ARG);
}

static void t_the_disk_is_the_push_mark_and_the_file_room(ctest_t *test) {
    uint64_t mark = hostsim_push_mark(&clubd_root_config);
    CHECK(test, mark > HOSTSIM_DATA_BYTES);
    CHECK_EQ_U64(test, parity_new_disk_bytes(), mark + PARITY_NEW_FILE_ROOM);
    CHECK(test, simfs_storage_bytes(8, parity_new_disk_bytes()) <= PARITY_NEW_KIT_DATA + 65536u);
}

static void t_a_start_on_the_club_root_rests_until_front_is_declared(ctest_t *test) {
    parity_new_runner *runner = newkit_runner();
    uint32_t table_bytes = 0;
    CHECK(test, newkit_fresh_files());
    newkit_prepare();
    CHECK_EQ_I64(test, new_start_on(runner, &clubd_root_config, CASE_TIME), PARITY_NEW_OK);
    CHECK(test, hostsim_state(&runner->sim, CLUB_FRONT, "endpoints.table", &table_bytes) != NULL);
    CHECK(test, table_bytes > 0u);
    CHECK_EQ_I64(test, new_stop(runner), PARITY_NEW_OK);
}

static void t_a_start_on_an_unusable_root_is_refused(ctest_t *test) {
    root_config hostless = clubd_root_config;
    root_config unnamed = clubd_root_config;
    hostless.host = NULL;
    unnamed.endpoints_selector = NULL;
    CHECK(test, newkit_fresh_files());
    newkit_prepare();
    CHECK_EQ_I64(test, new_start_on(newkit_runner(), NULL, CASE_TIME), PARITY_NEW_E_OPEN);
    CHECK_EQ_I64(test, new_start_on(newkit_runner(), &hostless, CASE_TIME), PARITY_NEW_E_OPEN);
    CHECK_EQ_I64(test, new_start_on(newkit_runner(), &unnamed, CASE_TIME), PARITY_NEW_E_OPEN);
}

CTEST_SUITE("new_run",
            {"a_start_on_the_club_root_rests_until_front_is_declared", t_a_start_on_the_club_root_rests_until_front_is_declared},
            {"a_start_on_an_unusable_root_is_refused", t_a_start_on_an_unusable_root_is_refused},
            {"the_disk_is_the_push_mark_and_the_file_room", t_the_disk_is_the_push_mark_and_the_file_room},
            {"a_case_runs_on_the_new_app", t_a_case_runs_on_the_new_app},
            {"same_case_twice_same_transcript", t_same_case_twice_same_transcript},
            {"keeps_the_new_file", t_keeps_the_new_file},
            {"an_unknown_token_stops_the_case", t_an_unknown_token_stops_the_case},
            {"a_runner_without_files_refuses_the_case", t_a_runner_without_files_refuses_the_case})
