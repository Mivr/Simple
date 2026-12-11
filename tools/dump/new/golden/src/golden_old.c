#include <string.h>

#include "systems/club/root/app/app.h"
#include "tools/dump/new/fixture/dumpfixture.h"
#include "tools/dump/new/golden/golden_old.h"

enum { LOG_MODE = 0600 };

static golden_old_rc open_files(golden_old_work *work) {
    bool ready = simfs_init(&work->files, work->storage, sizeof work->storage, GOLDEN_OLD_FILES, GOLDEN_OLD_DATA_BYTES);
    return ready ? GOLDEN_OLD_OK : GOLDEN_OLD_FILES_FAILED;
}

golden_old_rc golden_old_replace_seed(golden_old_work *work, const unsigned char *log, size_t bytes) {
    size_t kept = fixture_without_notify_head(log, bytes, work->stripped, sizeof work->stripped);
    return kept == 0 ? GOLDEN_OLD_ARG : golden_old_replace_log(work, work->stripped, kept);
}

golden_old_rc golden_old_replace_log(golden_old_work *work, const unsigned char *bytes, size_t count) {
    ports_kfs_t files = simfs_port(&work->files);
    if (work == NULL || bytes == NULL) return GOLDEN_OLD_ARG;
    return files.ops->replace(files.ctx, app_log_name(), bytes, count, LOG_MODE) == PORTS_KFS_OK ? GOLDEN_OLD_OK
                                                                                                  : GOLDEN_OLD_FILES_FAILED;
}

static golden_old_rc rich_log(golden_old_work *work) {
    size_t bytes = 0;
    dump_fixture_start();
    fixture_calendar();
    fixture_people();
    fixture_reservations();
    fixture_changes();
    return golden_old_replace_log(work, fixture_image(&bytes), bytes);
}

static golden_old_rc venue_log(golden_old_work *work) {
    size_t bytes = 0;
    dump_fixture_start();
    fixture_people();
    fixture_feedback();
    fixture_shifts();
    fixture_contracts();
    work->families = DUMP_OLD_VENUE;
    return golden_old_replace_log(work, fixture_image(&bytes), bytes);
}

static golden_old_rc notify_log(golden_old_work *work) {
    size_t bytes = 0;
    dump_fixture_start();
    fixture_people();
    fixture_notifications();
    fixture_notify_states();
    work->families = DUMP_OLD_NOTIFY;
    return golden_old_replace_log(work, fixture_image(&bytes), bytes);
}

static golden_old_rc viva_log(golden_old_work *work) {
    size_t bytes = 0;
    dump_fixture_start();
    fixture_viva_raises(GOLDEN_OLD_VIVA_NIGHTS);
    work->families = DUMP_OLD_NOTIFY;
    return golden_old_replace_log(work, fixture_image(&bytes), bytes);
}

static golden_old_rc money_log(golden_old_work *work) {
    size_t bytes = 0;
    dump_fixture_start();
    fixture_sales();
    fixture_ledger();
    fixture_pos();
    fixture_bank();
    fixture_invoices();
    fixture_books();
    fixture_recon();
    fixture_month_end();
    fixture_money_raises();
    work->families = DUMP_OLD_NOTIFY | DUMP_OLD_MONEY;
    return golden_old_replace_log(work, fixture_image(&bytes), bytes);
}

static golden_old_rc empty_log(golden_old_work *work) {
    size_t bytes = 0;
    dump_fixture_start();
    return golden_old_replace_log(work, fixture_image(&bytes), bytes);
}

static golden_old_rc raw_seed_log(golden_old_work *work) {
    parity_old_prepare(&work->runner, simfs_port(&work->files), (parity_old_bodies){NULL, NULL});
    return parity_old_seed(&work->runner) == PARITY_OLD_OK ? GOLDEN_OLD_OK : GOLDEN_OLD_SEED_FAILED;
}

static golden_old_rc seed_log(golden_old_work *work) {
    size_t bytes = 0;
    golden_old_rc made = raw_seed_log(work);
    if (made == GOLDEN_OLD_OK) made = golden_old_read_log(work, work->room, sizeof work->room, &bytes);
    return made == GOLDEN_OLD_OK ? golden_old_replace_seed(work, work->room, bytes) : made;
}

static golden_old_rc fixture_log(golden_old_work *work, golden_old_log kind) {
    if (kind == GOLDEN_OLD_EMPTY) return empty_log(work);
    if (kind == GOLDEN_OLD_RICH) return rich_log(work);
    if (kind == GOLDEN_OLD_VENUE) return venue_log(work);
    if (kind == GOLDEN_OLD_NOTIFY) return notify_log(work);
    if (kind == GOLDEN_OLD_MONEY) return money_log(work);
    return kind == GOLDEN_OLD_VIVA ? viva_log(work) : GOLDEN_OLD_ARG;
}

golden_old_rc golden_old_make_log(golden_old_work *work, golden_old_log kind) {
    golden_old_rc opened;
    if (work == NULL) return GOLDEN_OLD_ARG;
    opened = open_files(work);
    if (opened != GOLDEN_OLD_OK) return opened;
    work->families = DUMP_OLD_PHASE3;
    if (kind == GOLDEN_OLD_RAW_SEED) return raw_seed_log(work);
    return kind == GOLDEN_OLD_SEED ? seed_log(work) : fixture_log(work, kind);
}

golden_old_rc golden_old_read_log(golden_old_work *work, unsigned char *room, size_t capacity, size_t *count) {
    ports_kfs_t files = simfs_port(&work->files);
    ports_kfs_err_t result = files.ops->read_all(files.ctx, app_log_name(), room, capacity, count);
    return result == PORTS_KFS_OK ? GOLDEN_OLD_OK : GOLDEN_OLD_FILES_FAILED;
}

static bool take_line(void *context, core_str_t line) {
    golden_old_work *work = context;
    if (line.len + 1u > sizeof work->text - work->length) {
        work->overflow = true;
        return false;
    }
    memcpy(work->text + work->length, line.ptr, line.len);
    work->text[work->length + line.len] = '\n';
    work->length += line.len + 1u;
    return true;
}

golden_old_rc golden_old_dump(golden_old_work *work) {
    dump_old_config config = {&work->hub, work->memory, sizeof work->memory, simfs_port(&work->files), {work, take_line},
                              &work->writer};
    dump_old_report report;
    if (work == NULL) return GOLDEN_OLD_ARG;
    dump_old_families(&work->writer, work->families);
    work->length = 0;
    work->overflow = false;
    if (dump_old_run(&config, &report) != DUMP_OLD_OK) return work->overflow ? GOLDEN_OLD_TEXT_FULL : GOLDEN_OLD_DUMP_FAILED;
    return GOLDEN_OLD_OK;
}
