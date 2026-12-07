#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/simfs/simfs.h"
#include "systems/club/notify/alerts/alerts.h"
#include "tools/dump/old/tests/dumpfx.h"

enum { FILES = 4, DATA = 1 << 18, STORE = DATA + (1 << 16), IMAGE = 1 << 17, DONE_TIME = 1796003600 };

static hub_t g_hub;
static _Alignas(64) unsigned char g_memory[DUMP_OLD_MEMORY_BYTES];
static simfs_t g_sim;
static _Alignas(16) unsigned char g_store[STORE];
static dump_old_writer g_writer;
static dump_old_report g_report;
static unsigned char g_before[IMAGE];
static unsigned char g_after[IMAGE];

static const char long_note[] =
    "0123456789012345678901234567890123456789012345678901234567890123456789"
    "0123456789012345678901234567890123456789012345678901234567890123456789";

static ports_kfs_t files(void) {
    return simfs_port(&g_sim);
}

static void start(void) {
    dump_old_fx_reset();
    simfs_init(&g_sim, g_store, simfs_storage_bytes(FILES, DATA), FILES, DATA);
}

static void notify_seed(void) {
    fx_notify_opened(NOTIFY_KIND_INVOICE_UNPAID, 1, FX_FIRST_NIGHT, "Invoice 0001 not paid");
    fx_notify_opened(NOTIFY_KIND_COVERAGE, 2, FX_FIRST_NIGHT + 60, "Staffing");
    fx_notify_opened(NOTIFY_KIND_LABOUR_FINDING, 3, FX_FIRST_NIGHT + 120, "Labour rule");
    fx_notify_done(2, 11, DONE_TIME, "");
    fx_notify_done(3, 12, DONE_TIME + 60, long_note);
    fx_notify_rejected(9);
}

static dump_old_rc run_with(unsigned families) {
    dump_old_config config = {&g_hub, g_memory, sizeof g_memory, files(), fx_sink(), &g_writer};
    dump_old_families(&g_writer, families);
    return dump_old_run(&config, &g_report);
}

static size_t log_image(unsigned char *into) {
    size_t size = 0;
    ports_kfs_t directory = files();
    return directory.ops->read_all(directory.ctx, app_log_name(), into, IMAGE, &size) == PORTS_KFS_OK ? size : 0;
}

static void t_an_empty_log_dumps_the_notify_counts_at_zero(ctest_t *test) {
    start();
    CHECK(test, fx_write_log(files()));
    CHECK_EQ_I64(test, run_with(DUMP_OLD_NOTIFY), DUMP_OLD_OK);
    CHECK_EQ_U64(test, fx_count("notify."), 1);
    CHECK(test, fx_has("notify.counts records=0 open=0 rejected=0 ignored=0"));
}

static void t_the_notify_family_is_left_out_unless_asked_for(ctest_t *test) {
    start();
    notify_seed();
    CHECK(test, fx_write_log(files()));
    CHECK_EQ_I64(test, run_with(DUMP_OLD_PHASE3), DUMP_OLD_OK);
    CHECK_EQ_U64(test, fx_count("notify."), 0);
    CHECK_EQ_I64(test, run_with(DUMP_OLD_VENUE), DUMP_OLD_OK);
    CHECK_EQ_U64(test, fx_count("notify."), 0);
}

static void t_an_open_record_dumps_through_the_old_hub(ctest_t *test) {
    start();
    notify_seed();
    CHECK(test, fx_write_log(files()));
    CHECK_EQ_I64(test, run_with(DUMP_OLD_NOTIFY), DUMP_OLD_OK);
    CHECK_EQ_U64(test, g_report.events, fx_facts());
    CHECK_EQ_U64(test, fx_count("notify.record "), 3);
    CHECK(test, fx_has("notify.record id=1 kind=3585 state=1 raised=1796000000 done=0 amount=4128 night=20787 done_by=0 "
                       "subject=01000000000000000000000000000000 title=\"Invoice 0001 not paid\" note=\"\""));
}

static void t_a_done_record_keeps_its_person_time_and_note(ctest_t *test) {
    start();
    notify_seed();
    CHECK(test, fx_write_log(files()));
    CHECK_EQ_I64(test, run_with(DUMP_OLD_NOTIFY), DUMP_OLD_OK);
    CHECK(test, fx_has("notify.record id=2 kind=1539 state=2 raised=1796000060 done=1796003600 amount=4128 night=20787 "
                       "done_by=11 subject=02000000000000000000000000000000 title=\"Staffing\" note=\"\""));
    CHECK_EQ_U64(test, fx_count("notify.record id=3 kind=1537 state=2 raised=1796000120 done=1796003660"), 1);
}

static void t_a_note_of_several_parts_is_printed_whole(ctest_t *test) {
    static char expected[512];
    start();
    notify_seed();
    CHECK(test, fx_write_log(files()));
    CHECK_EQ_I64(test, run_with(DUMP_OLD_NOTIFY), DUMP_OLD_OK);
    CHECK(test, sizeof long_note - 1u > TEXTPARTS_PART_BYTES);
    memset(expected, 0, sizeof expected);
    strcat(expected, "title=\"Labour rule\" note=\"");
    strcat(expected, long_note);
    strcat(expected, "\"");
    for (size_t index = 0; index < dump_old_fx_line_count(); index++) {
        if (strncmp(fx_line(index), "notify.record id=3 ", 19) == 0) {
            CHECK(test, strstr(fx_line(index), expected) != NULL);
        }
    }
}

static void t_the_counts_hold_open_rejected_and_ignored(ctest_t *test) {
    start();
    notify_seed();
    fx_notify_opened(NOTIFY_KIND_INVOICE_UNPAID, 1, FX_FIRST_NIGHT + 300, "Invoice 0001 not paid");
    CHECK(test, fx_write_log(files()));
    CHECK_EQ_I64(test, run_with(DUMP_OLD_NOTIFY), DUMP_OLD_OK);
    CHECK(test, fx_has("notify.counts records=3 open=1 rejected=1 ignored=1"));
}

static void t_a_log_dump_equals_the_dump_of_the_folded_facts(ctest_t *test) {
    dump_old_writer *writer;
    size_t lines;
    start();
    notify_seed();
    CHECK(test, fx_write_log(files()));
    CHECK_EQ_I64(test, run_with(DUMP_OLD_NOTIFY), DUMP_OLD_OK);
    lines = dump_old_fx_line_count();
    memset(&g_report, 0, sizeof g_report);
    writer = fx_writer();
    dump_old_families(writer, DUMP_OLD_NOTIFY);
    CHECK_EQ_I64(test, dump_old_print(writer, &g_report), DUMP_OLD_OK);
    CHECK_EQ_U64(test, dump_old_fx_line_count(), 2 * lines);
    for (size_t index = 0; index < lines; index++) CHECK_EQ_STR(test, fx_line(index), fx_line(lines + index));
}

static void t_the_old_log_is_unchanged_after_a_notify_dump(ctest_t *test) {
    size_t size;
    start();
    notify_seed();
    CHECK(test, fx_write_log(files()));
    size = log_image(g_before);
    CHECK(test, size > 0);
    CHECK_EQ_I64(test, run_with(DUMP_OLD_NOTIFY), DUMP_OLD_OK);
    CHECK_EQ_U64(test, g_report.torn_bytes, 0);
    CHECK_EQ_U64(test, log_image(g_after), size);
    CHECK(test, memcmp(g_before, g_after, size) == 0);
}

CTEST_SUITE("dump_old_notify",
            {"an_empty_log_dumps_the_notify_counts_at_zero", t_an_empty_log_dumps_the_notify_counts_at_zero},
            {"the_notify_family_is_left_out_unless_asked_for", t_the_notify_family_is_left_out_unless_asked_for},
            {"an_open_record_dumps_through_the_old_hub", t_an_open_record_dumps_through_the_old_hub},
            {"a_done_record_keeps_its_person_time_and_note", t_a_done_record_keeps_its_person_time_and_note},
            {"a_note_of_several_parts_is_printed_whole", t_a_note_of_several_parts_is_printed_whole},
            {"the_counts_hold_open_rejected_and_ignored", t_the_counts_hold_open_rejected_and_ignored},
            {"a_log_dump_equals_the_dump_of_the_folded_facts", t_a_log_dump_equals_the_dump_of_the_folded_facts},
            {"the_old_log_is_unchanged_after_a_notify_dump", t_the_old_log_is_unchanged_after_a_notify_dump})
