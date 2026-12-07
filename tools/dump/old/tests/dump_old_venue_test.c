#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/simfs/simfs.h"
#include "systems/club/feedback/requests/requests.h"
#include "systems/club/staff/contracts/contracts.h"
#include "tools/dump/old/tests/dumpfx.h"

enum { FILES = 4, DATA = 1 << 18, STORE = DATA + (1 << 16), IMAGE = 1 << 17, MONTH = 20788, VENUE_LINES = 3 };

static hub_t g_hub;
static _Alignas(64) unsigned char g_memory[DUMP_OLD_MEMORY_BYTES];
static simfs_t g_sim;
static _Alignas(16) unsigned char g_store[STORE];
static dump_old_writer g_writer;
static dump_old_report g_report;
static unsigned char g_before[IMAGE];
static unsigned char g_after[IMAGE];

static ports_kfs_t files(void) {
    return simfs_port(&g_sim);
}

static void start(void) {
    dump_old_fx_reset();
    simfs_init(&g_sim, g_store, simfs_storage_bytes(FILES, DATA), FILES, DATA);
}

static void feedback_seed(void) {
    fx_request_open(1, 3, "Dark mode", "Please add a dark mode.");
    fx_request_open(2, 4, "Export", "Export the week to a file.");
    fx_request_status(1, REQUESTS_STATUS_NEW, REQUESTS_STATUS_ACCEPTED, "ok");
    fx_request_comment(1, 2, "Same here");
    fx_feedback_rejected(0);
}

static void staff_seed(void) {
    fx_position(1, 7000, "barman");
    fx_position(2, 6500, "door");
    fx_defaults(4, 1796000000, 2);
    fx_shift_row(5, 1, 1, 11);
    fx_shift_note(5, 1, 1, "opens");
    fx_contract(1, CONTRACTS_FULL_TIME, 11);
    fx_role(1, CONTRACTS_ROLE_BAR);
    fx_planned(MONTH, 0, 11);
    fx_approval(MONTH, 1, FX_FIRST_NIGHT);
}

static dump_old_rc run_with(unsigned families) {
    dump_old_config config = {&g_hub, g_memory, sizeof g_memory, files(), fx_sink(), &g_writer};
    dump_old_families(&g_writer, families);
    return dump_old_run(&config, &g_report);
}

static dump_old_rc run(void) {
    return run_with(DUMP_OLD_VENUE);
}

static size_t log_image(unsigned char *into) {
    size_t size = 0;
    ports_kfs_t directory = files();
    return directory.ops->read_all(directory.ctx, app_log_name(), into, IMAGE, &size) == PORTS_KFS_OK ? size : 0;
}

static void t_an_empty_log_dumps_the_venue_counts(ctest_t *test) {
    start();
    CHECK(test, fx_write_log(files()));
    CHECK_EQ_I64(test, run(), DUMP_OLD_OK);
    CHECK_EQ_U64(test, g_report.events, 0);
    CHECK_EQ_U64(test, fx_count("feedback."), 1);
    CHECK_EQ_U64(test, fx_count("shifts."), 1);
    CHECK_EQ_U64(test, fx_count("contracts."), 1);
    CHECK(test, fx_has("feedback.counts requests=0 comments=0 changes=0 rejected=0"));
    CHECK(test, fx_has("shifts.counts events=0 series=0 notes=0 rejected=0 unapplied=0"));
    CHECK(test, fx_has("contracts.counts contracts=0 approvals=0 rows=0 rejected=0 approvals_made=0 staged=0 staging_month=0"));
}

static void t_the_venue_families_are_left_out_unless_asked_for(ctest_t *test) {
    start();
    feedback_seed();
    staff_seed();
    CHECK(test, fx_write_log(files()));
    CHECK_EQ_I64(test, run_with(DUMP_OLD_PHASE3), DUMP_OLD_OK);
    CHECK_EQ_U64(test, fx_count("feedback."), 0);
    CHECK_EQ_U64(test, fx_count("shifts."), 0);
    CHECK_EQ_U64(test, fx_count("contracts."), 0);
    CHECK_EQ_U64(test, fx_count("calendar.counts "), 1);
    CHECK_EQ_U64(test, fx_count("sync."), FX_SYNC_ROWS);
}

static void t_the_feedback_seed_dumps_through_the_old_hub(ctest_t *test) {
    start();
    feedback_seed();
    CHECK(test, fx_write_log(files()));
    CHECK_EQ_I64(test, run(), DUMP_OLD_OK);
    CHECK_EQ_U64(test, g_report.events, fx_facts());
    CHECK_EQ_U64(test, fx_count("feedback.request "), 2);
    CHECK(test, fx_has("feedback.request id=2 kind=1 status=1 prev_status=0 author=4 changed_by=4 duplicate_of=0 "
                       "created=1796000002 changed=1796000002 edited=0 commented=1796000300 comments=1 "
                       "title_complete=1 title=\"Export\" body_complete=1 body=\"Export the week to a file.\""));
    CHECK(test, fx_has("feedback.change index=1 request=1 at=1796000200 by=7 from=1 status=2 duplicate_of=0 edits=0 note=\"ok\""));
    CHECK(test, fx_has("feedback.comment id=1 request=2 author=5 at=1796000300 complete=1 text=\"Same here\""));
    CHECK(test, fx_has("feedback.counts requests=2 comments=1 changes=1 rejected=1"));
}

static void t_the_shifts_seed_dumps_through_the_old_hub(ctest_t *test) {
    start();
    staff_seed();
    CHECK(test, fx_write_log(files()));
    CHECK_EQ_I64(test, run(), DUMP_OLD_OK);
    CHECK(test, fx_has("shifts.position number=2 pay_cents=6500 name=\"door\""));
    CHECK(test, fx_has("shifts.defaults series=a5000000000000000000000000000004 since=1796000000 lines=2 heads=4"));
    CHECK(test, fx_has("shifts.event id=a5000000000000000000000000000005 start=0 end=0 state=1 rows=1"));
    CHECK(test, fx_has("shifts.row event=a5000000000000000000000000000005 position=1 slot=1 flags=1 person=11 "
                       "start_offset=-15 end_offset=90 pay_cents=2500"));
    CHECK(test, fx_has("shifts.note event=a5000000000000000000000000000005 position=1 slot=1 text=\"opens\""));
    CHECK(test, fx_has("shifts.counts events=1 series=1 notes=1 rejected=0 unapplied=0"));
}

static void t_the_contracts_seed_dumps_through_the_old_hub(ctest_t *test) {
    start();
    staff_seed();
    CHECK(test, fx_write_log(files()));
    CHECK_EQ_I64(test, run(), DUMP_OLD_OK);
    CHECK_EQ_U64(test, fx_count("contracts.contract "), 1);
    CHECK(test, fx_has("contracts.role position=1 role=1"));
    CHECK(test, fx_has("contracts.approval month=20788 person=1 shifts=1 minutes=450 hash=1311768467294899695 late=0 "
                       "approved_on=20787"));
    CHECK(test, fx_has("contracts.row month=20788 index=0 start=1796000000 end=1796028800 person=11 position=1 slot=1 "
                       "event_first=1"));
    CHECK(test, fx_has("contracts.counts contracts=1 approvals=1 rows=1 rejected=0 approvals_made=1 staged=0 staging_month=0"));
}

static void t_a_log_dump_equals_the_dump_of_the_folded_facts(ctest_t *test) {
    dump_old_writer *writer;
    size_t lines;
    start();
    feedback_seed();
    staff_seed();
    CHECK(test, fx_write_log(files()));
    CHECK_EQ_I64(test, run(), DUMP_OLD_OK);
    lines = dump_old_fx_line_count();
    memset(&g_report, 0, sizeof g_report);
    writer = fx_writer();
    dump_old_families(writer, DUMP_OLD_VENUE);
    CHECK_EQ_I64(test, dump_old_print(writer, &g_report), DUMP_OLD_OK);
    CHECK_EQ_U64(test, dump_old_fx_line_count(), 2 * lines);
    for (size_t index = 0; index < lines; index++) CHECK_EQ_STR(test, fx_line(index), fx_line(lines + index));
}

static void t_the_old_log_is_unchanged_after_a_venue_dump(ctest_t *test) {
    size_t size;
    start();
    feedback_seed();
    staff_seed();
    CHECK(test, fx_write_log(files()));
    size = log_image(g_before);
    CHECK(test, size > 0);
    CHECK_EQ_I64(test, run(), DUMP_OLD_OK);
    CHECK_EQ_U64(test, g_report.torn_bytes, 0);
    CHECK_EQ_U64(test, log_image(g_after), size);
    CHECK(test, memcmp(g_before, g_after, size) == 0);
}

CTEST_SUITE("dump_old_venue", {"an_empty_log_dumps_the_venue_counts", t_an_empty_log_dumps_the_venue_counts},
            {"the_venue_families_are_left_out_unless_asked_for", t_the_venue_families_are_left_out_unless_asked_for},
            {"the_feedback_seed_dumps_through_the_old_hub", t_the_feedback_seed_dumps_through_the_old_hub},
            {"the_shifts_seed_dumps_through_the_old_hub", t_the_shifts_seed_dumps_through_the_old_hub},
            {"the_contracts_seed_dumps_through_the_old_hub", t_the_contracts_seed_dumps_through_the_old_hub},
            {"a_log_dump_equals_the_dump_of_the_folded_facts", t_a_log_dump_equals_the_dump_of_the_folded_facts},
            {"the_old_log_is_unchanged_after_a_venue_dump", t_the_old_log_is_unchanged_after_a_venue_dump})
