#include <string.h>

#include "systems/money/books/monthcheck/tests/monthcheck_world.h"

enum { POS_BASE = 10 };

static const char memory_text[] = "50000101";
static const char mark_note[] = "checked by hand";
static const char reopen_note[] = "late invoice found";

uint8_t world_account(const char *opened, const char *closed) {
    books_bankbook_account_set account;
    const bankbook_book *bank = &world_now()->bankbook.book;
    memset(&account, 0, sizeof account);
    account.account = (uint8_t)(bank->n_accounts + 1u);
    account.kind = BOOKS_ACCOUNT_BANK;
    account.currency = WORLD_EUR;
    account.opened_day = world_day(opened);
    account.closed_day = closed == NULL ? 0 : world_day(closed);
    if (!world_fold(WORLD_TO_BANK, BOOKS_BANKBOOK_ACCOUNT_SET, &account, sizeof account)) return 0;
    return bank->n_accounts == account.account ? account.account : 0;
}

uint16_t world_statement(const world_statement_spec *spec) {
    books_bankbook_statement_set statement;
    const bankbook_book *bank = &world_now()->bankbook.book;
    memset(&statement, 0, sizeof statement);
    statement.statement = (uint16_t)(bank->n_statements + 1u);
    statement.account = spec->account;
    statement.from_day = world_day(spec->from);
    statement.to_day = world_day(spec->until);
    statement.file = spec->file;
    statement.opening_cents = spec->opening;
    statement.closing_cents = spec->closing;
    statement.n_lines = spec->lines;
    if (!world_fold(WORLD_TO_BANK, BOOKS_BANKBOOK_STATEMENT_SET, &statement, sizeof statement)) return 0;
    return bank->n_statements == statement.statement ? statement.statement : 0;
}

uint32_t monthcheck_world_line(uint8_t account, uint16_t statement, const char *day, int64_t amount) {
    books_bankbook_line_set line;
    const bankbook_book *bank = &world_now()->bankbook.book;
    memset(&line, 0, sizeof line);
    line.line = bank->n_lines + 1u;
    line.statement = statement;
    line.account = account;
    line.booked_day = world_day(day);
    line.value_day = line.booked_day;
    line.amount_cents = amount;
    line.rows = 1;
    if (!world_fold(WORLD_TO_BANK, BOOKS_BANKBOOK_LINE_SET, &line, sizeof line)) return 0;
    return bank->n_lines == line.line ? line.line : 0;
}

uint32_t world_match(uint8_t kind, uint32_t ref, int64_t amount, const char *money_day) {
    books_recon_member_added member;
    const recon_matches *book = &world_now()->recon.matches;
    memset(&member, 0, sizeof member);
    member.match = book->n_matches + 1u;
    member.kind = kind;
    member.ref = ref;
    member.person = WORLD_PERSON;
    member.night = world_day(money_day);
    member.amount_cents = amount;
    if (!world_fold(WORLD_TO_RECON, BOOKS_RECON_MEMBER_ADDED, &member, sizeof member)) return 0;
    return book->n_matches == member.match ? member.match : 0;
}

bool monthcheck_world_reason(uint32_t match, uint8_t reason, uint8_t undocumented, int64_t amount) {
    books_recon_member_added member;
    const recon_matches *book = &world_now()->recon.matches;
    uint32_t before = book->n_members;
    memset(&member, 0, sizeof member);
    member.match = match;
    member.kind = BOOKS_MEMBER_REASON;
    member.reason = reason;
    member.undocumented = undocumented;
    member.person = WORLD_PERSON;
    member.amount_cents = amount;
    if (!world_fold(WORLD_TO_RECON, BOOKS_RECON_MEMBER_ADDED, &member, sizeof member)) return false;
    return book->n_members == before + 1u;
}

static void put_text(char *field, size_t capacity, uint8_t *length, const char *text) {
    size_t size = strlen(text) < capacity ? strlen(text) : capacity;
    memset(field, 0, capacity);
    memcpy(field, text, size);
    *length = (uint8_t)size;
}

uint8_t world_device(uint8_t register_kind, uint8_t mirror, const char *from) {
    books_fiscal_device_set device;
    const fiscal_book *book = &world_now()->fiscal.book;
    char serial[] = "DT000770";
    char label[] = "till0";
    memset(&device, 0, sizeof device);
    device.device = (uint8_t)(book->n_devices + 1u);
    serial[sizeof serial - 2u] = (char)('0' + device.device);
    label[sizeof label - 2u] = (char)('0' + device.device);
    device.register_kind = register_kind;
    device.mirror = mirror;
    device.pos_register = mirror == BOOKS_MIRROR_POS ? (uint16_t)(device.device + POS_BASE) : 0;
    device.vendor = mirror == BOOKS_MIRROR_POS ? BOOKS_VENDOR_DAISY : BOOKS_VENDOR_DATECS;
    device.from_day = world_day(from);
    put_text(device.label, sizeof device.label, &device.label_len, label);
    put_text(device.serial, sizeof device.serial, &device.serial_len, serial);
    put_text(device.memory, sizeof device.memory, &device.memory_len, memory_text);
    if (!world_fold(WORLD_TO_FISCAL, BOOKS_FISCAL_DEVICE_SET, &device, sizeof device)) return 0;
    return book->n_devices == device.device ? device.device : 0;
}

bool world_report(const world_report_spec *spec) {
    books_fiscal_report_set report;
    const fiscal_book *book = &world_now()->fiscal.book;
    uint32_t rejected = book->n_rejected;
    memset(&report, 0, sizeof report);
    report.device = spec->device;
    report.kind = spec->kind;
    report.currency = FISCAL_EURO;
    report.month_day = world_day(spec->month);
    report.file = spec->file;
    report.source = spec->source;
    memcpy(report.amounts, spec->amounts, sizeof report.amounts);
    if (spec->kind == BOOKS_REPORT_VAT) report.rates[FISCAL_GROUP_B] = FISCAL_RATE_STANDARD;
    if (!world_fold(WORLD_TO_FISCAL, BOOKS_FISCAL_REPORT_SET, &report, sizeof report)) return false;
    return book->n_rejected == rejected;
}

bool world_mark(const world_mark_spec *spec) {
    books_monthend_marked mark;
    const monthend_months *months = &world_now()->monthend.months;
    uint32_t rejected = months->n_rejected;
    memset(&mark, 0, sizeof mark);
    mark.month_day = world_day(spec->month);
    mark.item = spec->item;
    mark.action = spec->action;
    mark.subject = spec->subject;
    mark.report = spec->report;
    mark.person = WORLD_PERSON;
    if (spec->action != BOOKS_MARK_WITHDRAW) memcpy(mark.note, mark_note, sizeof mark_note - 1u);
    world_time(spec->decided_s);
    if (!world_fold(WORLD_TO_MONTHS, BOOKS_MONTHEND_MARKED, &mark, sizeof mark)) return false;
    return months->n_rejected == rejected;
}

bool world_close(const char *month, int64_t decided_s) {
    books_monthend_closed closing;
    const monthend_months *months = &world_now()->monthend.months;
    uint32_t rejected = months->n_rejected;
    memset(&closing, 0, sizeof closing);
    closing.month_day = world_day(month);
    closing.person = WORLD_PERSON;
    if (!world_figures(month, &closing.figures)) return false;
    world_time(decided_s);
    if (!world_fold(WORLD_TO_MONTHS, BOOKS_MONTHEND_CLOSED, &closing, sizeof closing)) return false;
    return months->n_rejected == rejected;
}

bool world_reopen(const char *month, int64_t decided_s) {
    books_monthend_reopened reopening;
    const monthend_months *months = &world_now()->monthend.months;
    uint32_t rejected = months->n_rejected;
    memset(&reopening, 0, sizeof reopening);
    reopening.month_day = world_day(month);
    reopening.person = WORLD_PERSON;
    memcpy(reopening.note, reopen_note, sizeof reopen_note - 1u);
    world_time(decided_s);
    if (!world_fold(WORLD_TO_MONTHS, BOOKS_MONTHEND_REOPENED, &reopening, sizeof reopening)) return false;
    return months->n_rejected == rejected;
}
