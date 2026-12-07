#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/simfs/simfs.h"
#include "tools/parity/golden/rows_bank.h"
#include "tools/parity/golden/rows_books.h"
#include "tools/parity/golden/rows_calendar.h"
#include "tools/parity/golden/rows_cash.h"
#include "tools/parity/golden/rows_feedback.h"
#include "tools/parity/golden/rows_invoices.h"
#include "tools/parity/golden/rows_labour.h"
#include "tools/parity/golden/rows_money.h"
#include "tools/parity/golden/rows_monthend.h"
#include "tools/parity/golden/rows_notifications.h"
#include "tools/parity/golden/rows_people.h"
#include "tools/parity/golden/rows_pos.h"
#include "tools/parity/golden/rows_reservations.h"
#include "tools/parity/golden/rows_server.h"
#include "tools/parity/golden/rows_shifts.h"
#include "tools/parity/golden/rows_sync.h"
#include "tools/parity/old/tests/oldkit.h"

enum { ROW_FILES = 16, GOLDEN_FILES = 32, GOLDEN_DATA = 2097152, GOLDEN_STORE = GOLDEN_DATA + 65536, READ_BYTES = 262144 };

typedef struct row_file {
    const char *name;
    const unsigned char *bytes;
    const size_t *length;
} row_file;

static const row_file row_files[ROW_FILES] = {
    {"bank.txt", golden_rows_bank, &golden_rows_bank_len},
    {"books.txt", golden_rows_books, &golden_rows_books_len},
    {"calendar.txt", golden_rows_calendar, &golden_rows_calendar_len},
    {"cash.txt", golden_rows_cash, &golden_rows_cash_len},
    {"feedback.txt", golden_rows_feedback, &golden_rows_feedback_len},
    {"invoices.txt", golden_rows_invoices, &golden_rows_invoices_len},
    {"labour.txt", golden_rows_labour, &golden_rows_labour_len},
    {"money.txt", golden_rows_money, &golden_rows_money_len},
    {"monthend.txt", golden_rows_monthend, &golden_rows_monthend_len},
    {"notifications.txt", golden_rows_notifications, &golden_rows_notifications_len},
    {"people.txt", golden_rows_people, &golden_rows_people_len},
    {"pos.txt", golden_rows_pos, &golden_rows_pos_len},
    {"reservations.txt", golden_rows_reservations, &golden_rows_reservations_len},
    {"server.txt", golden_rows_server, &golden_rows_server_len},
    {"shifts.txt", golden_rows_shifts, &golden_rows_shifts_len},
    {"sync.txt", golden_rows_sync, &golden_rows_sync_len}};

static simfs_t golden;
static simfs_t rows;
static _Alignas(16) unsigned char golden_store[GOLDEN_STORE];
static _Alignas(16) unsigned char rows_store[GOLDEN_STORE];
static char read_room[READ_BYTES];

static bool fresh(simfs_t *files, unsigned char *store) {
    size_t need = simfs_storage_bytes(GOLDEN_FILES, GOLDEN_DATA);
    return need <= GOLDEN_STORE && simfs_init(files, store, need, GOLDEN_FILES, GOLDEN_DATA);
}

static bool written_equals(const row_file *row) {
    ports_kfs_t port = simfs_port(&rows);
    size_t length = 0;
    if (port.ops->read_all(port.ctx, core_str_from_cstr(row->name), read_room, sizeof read_room, &length) != PORTS_KFS_OK) {
        return false;
    }
    return length == *row->length && memcmp(read_room, row->bytes, length) == 0;
}

static size_t lines_starting(const char *start) {
    size_t count = 0;
    size_t width = strlen(start);
    for (size_t index = 0; index < ROW_FILES; index++) {
        core_str_t rest = {(const char *)row_files[index].bytes, *row_files[index].length};
        core_str_t line;
        core_str_t tail;
        while (core_str_split_once(rest, core_str_from_cstr("\n"), &line, &tail)) {
            count += line.len >= width && memcmp(line.ptr, start, width) == 0 ? 1u : 0u;
            rest = tail;
        }
    }
    return count;
}

static size_t listed_files(void) {
    ports_kfs_t port = simfs_port(&rows);
    static ports_kfs_dirent_t entries[GOLDEN_FILES];
    uint32_t count = 0;
    bool more = false;
    if (port.ops->list(port.ctx, (core_str_t){NULL, 0}, entries, GOLDEN_FILES, &count, &more) != PORTS_KFS_OK || more) {
        return 0;
    }
    return count;
}

static void t_writes_the_golden_rows(ctest_t *test) {
    CHECK(test, oldkit_fresh_files() && fresh(&golden, golden_store) && fresh(&rows, rows_store));
    oldkit_prepare();
    CHECK_EQ_I64(test, parity_old_golden(oldkit_runner(), simfs_port(&golden), simfs_port(&rows)), PARITY_OLD_OK);
    CHECK_EQ_U64(test, listed_files(), ROW_FILES);
    for (size_t index = 0; index < ROW_FILES; index++) {
        CHECK(test, written_equals(&row_files[index]));
    }
    CHECK_EQ_U64(test, lines_starting("family.name "), 15);
    CHECK_EQ_U64(test, lines_starting("toolset.name "), 15);
    CHECK_EQ_U64(test, lines_starting("action.name "), 99);
    CHECK_EQ_U64(test, lines_starting("tool.name "), 99);
    CHECK_EQ_U64(test, lines_starting("tool.schema {"), 99);
    CHECK_EQ_U64(test, lines_starting("server.name simple-club"), 1);
    CHECK_EQ_U64(test, lines_starting("server.version 0.2.0"), 1);
    CHECK_EQ_U64(test, lines_starting("server.instructions Runs one venue: "), 1);
}

static void t_a_row_line_holds_one_escaped_field(ctest_t *test) {
    CHECK_EQ_U64(test, lines_starting("family.name people"), 1);
    CHECK_EQ_U64(test, lines_starting("action.tool list_people"), 1);
    CHECK_EQ_U64(test, lines_starting("tool.name list_people"), 1);
    CHECK_EQ_U64(test, lines_starting("tool.flags 1"), 41);
}

CTEST_SUITE("old_rows",
            {"writes_the_golden_rows", t_writes_the_golden_rows},
            {"a_row_line_holds_one_escaped_field", t_a_row_line_holds_one_escaped_field})
