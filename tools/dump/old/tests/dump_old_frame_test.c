#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/simfs/simfs.h"
#include "tools/dump/old/tests/dumpfx.h"

enum { FILES = 4, DATA = 1 << 18, STORE = DATA + (1 << 16), PARTIAL = 50, IMAGE = 1 << 16, SYNC_LINES = 4 };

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

static void three_kinds_of_facts(void) {
    fx_event(2, FX_FIRST_NIGHT + 2, "Second Night", "second-night");
    fx_event(1, FX_FIRST_NIGHT + 1, "First Night", "first-night");
    fx_person(1, "Ana Example", "ana@example.com");
    fx_person(2, "Boris Example", "boris@example.com");
    fx_reservation(1, 1, "t-1", 4);
    fx_reservation(2, 1, "t-2", 2);
}

static dump_old_rc run(void) {
    dump_old_config config = {&g_hub, g_memory, sizeof g_memory, files(), fx_sink(), &g_writer};
    return dump_old_run(&config, &g_report);
}

static size_t log_image(unsigned char *into) {
    size_t size = 0;
    ports_kfs_t directory = files();
    return directory.ops->read_all(directory.ctx, app_log_name(), into, IMAGE, &size) == PORTS_KFS_OK ? size : 0;
}

static bool same_image(size_t size) {
    return log_image(g_after) == size && memcmp(g_before, g_after, size) == 0;
}

static void t_an_empty_log_dumps_initial_states(ctest_t *test) {
    start();
    CHECK(test, fx_write_log(files()));
    CHECK_EQ_I64(test, run(), DUMP_OLD_OK);
    CHECK_EQ_U64(test, g_report.events, 0);
    CHECK_EQ_U64(test, dump_old_fx_line_count(), 3 + SYNC_LINES);
    CHECK_EQ_STR(test, fx_line(0), "calendar.counts events=0 series=0 rejected=0");
    CHECK_EQ_STR(test, fx_line(1), "people.counts people=0 rejected=0");
    CHECK_EQ_U64(test, fx_count("reservations.counts records=0 last_change=0 dropped=0 rejected=0 "), 1);
    CHECK_EQ_STR(test, fx_line(3), "sync.icash initial=1");
}

static void t_one_line_per_record(ctest_t *test) {
    start();
    three_kinds_of_facts();
    CHECK(test, fx_write_log(files()));
    CHECK_EQ_I64(test, run(), DUMP_OLD_OK);
    CHECK_EQ_U64(test, g_report.events, fx_facts());
    CHECK_EQ_U64(test, fx_count("calendar.event "), 2);
    CHECK_EQ_U64(test, fx_count("people.person "), 2);
    CHECK_EQ_U64(test, fx_count("reservations.record "), 2);
    CHECK_EQ_U64(test, dump_old_fx_line_count(), 2 + 1 + 2 + 1 + 2 + 1 + SYNC_LINES);
    CHECK_EQ_U64(test, g_report.lines, dump_old_fx_line_count());
    CHECK(test, fx_has("calendar.counts events=2 series=0 rejected=0"));
    CHECK(test, fx_has("people.counts people=2 rejected=0"));
}

static void t_a_log_dump_equals_the_dump_of_the_folded_facts(ctest_t *test) {
    size_t lines;
    start();
    three_kinds_of_facts();
    CHECK(test, fx_write_log(files()));
    CHECK_EQ_I64(test, run(), DUMP_OLD_OK);
    lines = dump_old_fx_line_count();
    memset(&g_report, 0, sizeof g_report);
    CHECK_EQ_I64(test, dump_old_print(fx_writer(), &g_report), DUMP_OLD_OK);
    CHECK_EQ_U64(test, dump_old_fx_line_count(), 2 * lines);
    for (size_t index = 0; index < lines; index++) CHECK_EQ_STR(test, fx_line(index), fx_line(lines + index));
}

static void t_sync_slices_are_initial(ctest_t *test) {
    start();
    three_kinds_of_facts();
    CHECK(test, fx_write_log(files()));
    CHECK_EQ_I64(test, run(), DUMP_OLD_OK);
    CHECK_EQ_U64(test, fx_count("sync."), SYNC_LINES);
    CHECK(test, fx_has("sync.icash initial=1"));
    CHECK(test, fx_has("sync.d1 initial=1"));
    CHECK(test, fx_has("sync.access initial=1"));
    CHECK(test, fx_has("sync.viva initial=1"));
}

static void t_a_sync_slice_that_is_not_initial_stops_the_dump(ctest_t *test) {
    dump_old_writer *writer;
    for (size_t row = 0; row < FX_SYNC_ROWS; row++) {
        dump_old_fx_reset();
        fx_dirty_sync(row);
        writer = fx_writer();
        memset(&g_report, 0, sizeof g_report);
        CHECK_EQ_I64(test, dump_old_print(writer, &g_report), DUMP_OLD_SYNC);
        CHECK_EQ_STR(test, g_report.printer, "sync");
        CHECK_EQ_U64(test, fx_count("sync."), row);
    }
}

static void t_a_missing_sync_slice_stops_the_dump(ctest_t *test) {
    dump_old_fx_reset();
    fx_forget_slice(CLUB_SLICE_VIVA);
    memset(&g_report, 0, sizeof g_report);
    CHECK_EQ_I64(test, dump_old_print(fx_writer(), &g_report), DUMP_OLD_SLICE);
    CHECK_EQ_STR(test, g_report.printer, "sync");
}

static void t_the_old_log_is_never_written_even_with_a_torn_tail(ctest_t *test) {
    ports_kfs_t directory;
    size_t size;
    start();
    three_kinds_of_facts();
    CHECK(test, fx_write_log(files()));
    directory = files();
    CHECK_EQ_I64(test, directory.ops->append_sync(directory.ctx, app_log_name(), "abcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwx", PARTIAL),
                 PORTS_KFS_OK);
    size = log_image(g_before);
    CHECK_EQ_I64(test, run(), DUMP_OLD_OK);
    CHECK_EQ_U64(test, g_report.torn_bytes, PARTIAL);
    CHECK_EQ_U64(test, g_report.events, fx_facts());
    CHECK(test, same_image(size));
}

static void t_a_healthy_log_is_left_as_it_was(ctest_t *test) {
    size_t size;
    start();
    three_kinds_of_facts();
    CHECK(test, fx_write_log(files()));
    size = log_image(g_before);
    CHECK_EQ_I64(test, run(), DUMP_OLD_OK);
    CHECK_EQ_U64(test, g_report.torn_bytes, 0);
    CHECK(test, same_image(size));
}

static void t_a_missing_log_is_refused_and_not_created(ctest_t *test) {
    ports_kfs_t directory;
    size_t size = 0;
    start();
    directory = files();
    CHECK_EQ_I64(test, run(), DUMP_OLD_OPEN);
    CHECK_EQ_I64(test, g_report.files, PORTS_KFS_E_NOT_FOUND);
    CHECK_EQ_U64(test, dump_old_fx_line_count(), 0);
    CHECK_EQ_I64(test, directory.ops->read_at(directory.ctx, app_log_name(), 0, NULL, 0, &size), PORTS_KFS_E_NOT_FOUND);
}

static void t_a_corrupt_record_is_refused(ctest_t *test) {
    ports_kfs_t directory;
    size_t size;
    start();
    three_kinds_of_facts();
    CHECK(test, fx_write_log(files()));
    size = log_image(g_before);
    g_before[size / 2u] ^= 0x5au;
    directory = files();
    CHECK_EQ_I64(test, directory.ops->replace(directory.ctx, app_log_name(), g_before, size, 0600), PORTS_KFS_OK);
    CHECK_EQ_I64(test, run(), DUMP_OLD_OPEN);
    CHECK_EQ_I64(test, g_report.log, DLOG_CORRUPT);
    CHECK_EQ_U64(test, dump_old_fx_line_count(), 0);
}

static dump_old_config valid_config(void) {
    return (dump_old_config){&g_hub, g_memory, sizeof g_memory, files(), fx_sink(), &g_writer};
}

static void t_arguments_are_checked(ctest_t *test) {
    dump_old_config config;
    start();
    config = valid_config();
    CHECK_EQ_I64(test, dump_old_run(NULL, &g_report), DUMP_OLD_ARG);
    CHECK_EQ_I64(test, dump_old_run(&config, NULL), DUMP_OLD_ARG);
    config.hub = NULL;
    CHECK_EQ_I64(test, dump_old_run(&config, &g_report), DUMP_OLD_ARG);
    config = valid_config();
    config.memory = NULL;
    CHECK_EQ_I64(test, dump_old_run(&config, &g_report), DUMP_OLD_ARG);
    config = valid_config();
    config.writer = NULL;
    CHECK_EQ_I64(test, dump_old_run(&config, &g_report), DUMP_OLD_ARG);
    config = valid_config();
    config.sink.line = NULL;
    CHECK_EQ_I64(test, dump_old_run(&config, &g_report), DUMP_OLD_ARG);
    config = valid_config();
    config.files.ops = NULL;
    CHECK_EQ_I64(test, dump_old_run(&config, &g_report), DUMP_OLD_ARG);
}

static void t_too_little_memory_is_refused_by_the_hub(ctest_t *test) {
    dump_old_config config;
    start();
    CHECK(test, fx_write_log(files()));
    config = valid_config();
    config.memory_bytes = dump_old_memory_bytes() - 64u;
    CHECK_EQ_I64(test, dump_old_run(&config, &g_report), DUMP_OLD_OPEN);
    CHECK_EQ_I64(test, g_report.hub, HUB_E_MEMORY);
    CHECK_EQ_U64(test, dump_old_fx_line_count(), 0);
}

static void t_the_memory_the_old_hub_needs_fits_the_constant(ctest_t *test) {
    CHECK(test, dump_old_memory_bytes() > 0);
    CHECK(test, dump_old_memory_bytes() <= DUMP_OLD_MEMORY_BYTES);
}

static void t_a_refusing_sink_stops_the_run(ctest_t *test) {
    start();
    three_kinds_of_facts();
    CHECK(test, fx_write_log(files()));
    fx_refuse_after(2);
    CHECK_EQ_I64(test, run(), DUMP_OLD_SINK);
    CHECK_EQ_U64(test, dump_old_fx_line_count(), 2);
    CHECK_EQ_STR(test, g_report.printer, "calendar");
}

CTEST_SUITE("dump_old_frame", {"an_empty_log_dumps_initial_states", t_an_empty_log_dumps_initial_states},
            {"one_line_per_record", t_one_line_per_record},
            {"a_log_dump_equals_the_dump_of_the_folded_facts", t_a_log_dump_equals_the_dump_of_the_folded_facts},
            {"sync_slices_are_initial", t_sync_slices_are_initial},
            {"a_sync_slice_that_is_not_initial_stops_the_dump", t_a_sync_slice_that_is_not_initial_stops_the_dump},
            {"a_missing_sync_slice_stops_the_dump", t_a_missing_sync_slice_stops_the_dump},
            {"the_old_log_is_never_written_even_with_a_torn_tail", t_the_old_log_is_never_written_even_with_a_torn_tail},
            {"a_healthy_log_is_left_as_it_was", t_a_healthy_log_is_left_as_it_was},
            {"a_missing_log_is_refused_and_not_created", t_a_missing_log_is_refused_and_not_created},
            {"a_corrupt_record_is_refused", t_a_corrupt_record_is_refused},
            {"arguments_are_checked", t_arguments_are_checked},
            {"too_little_memory_is_refused_by_the_hub", t_too_little_memory_is_refused_by_the_hub},
            {"the_memory_the_old_hub_needs_fits_the_constant", t_the_memory_the_old_hub_needs_fits_the_constant},
            {"a_refusing_sink_stops_the_run",
             t_a_refusing_sink_stops_the_run})
