#include <string.h>

#include "systems/money/books/view_export/tests/view_export_bench.h"
#include "systems/money/books/view_export/tests/view_export_fuzz_seed.h"

static const uint8_t member_kinds[] = {BOOKS_MEMBER_LINE, BOOKS_MEMBER_CASH, BOOKS_MEMBER_INVOICE, BOOKS_MEMBER_REQUEST,
                                       BOOKS_MEMBER_REASON, BOOKS_MEMBER_REASON};
static const uint16_t match_flags[] = {0, RECON_MATCH_BALANCED, RECON_MATCH_BALANCED, RECON_MATCH_DISSOLVED,
                                       RECON_MATCH_BALANCED | RECON_MATCH_DISSOLVED};

static void seed_member(fuzz_cursor *source, uint32_t match) {
    recon_member member = {.kind = member_kinds[fuzz_pick(source, sizeof member_kinds)], .ref = 1u + fuzz_pick(source, 9),
                           .reason = (uint8_t)fuzz_pick(source, 15), .amount_cents = fuzz_modest(source)};
    if (fuzz_pick(source, 4) != 0u) member.night = export_day(fuzz_night(source));
    export_member(match, &member);
}

static void seed_match(fuzz_cursor *source) {
    uint32_t match = export_match(fuzz_month(source), match_flags[fuzz_pick(source, sizeof match_flags / sizeof match_flags[0])]);
    uint32_t total = 1u + fuzz_pick(source, 4);
    for (uint32_t place = 0; place < total; place++) seed_member(source, match);
    if (fuzz_pick(source, 3) == 0u) export_note(match, fuzz_pick(source, 2) == 0u ? "kept; for now" : "plain");
}

static void own_transfer(uint32_t line) {
    uint32_t match = export_match("2026-11-01", RECON_MATCH_BALANCED);
    export_member(match, &(recon_member){.kind = BOOKS_MEMBER_LINE, .ref = line});
    export_member(match, &(recon_member){.kind = BOOKS_MEMBER_REASON, .reason = BOOKS_REASON_OWN_TRANSFER});
}

static void seed_pair(fuzz_cursor *source) {
    static const char *const days[] = {"2026-11-03", "2026-11-09", "2026-11-10", "2026-11-11", "2026-10-31"};
    int64_t cents = 1 + (int64_t)fuzz_pick(source, 3) * 2500;
    export_line_seed mine = {.account = 1, .kind = 1, .rows = 1, .booked = "2026-11-03", .amount_cents = -cents,
                             .balance_cents = BANKBOOK_NO_BALANCE};
    export_line_seed theirs = mine;
    theirs.account = (uint8_t)(1u + fuzz_pick(source, 3));
    theirs.booked = days[fuzz_pick(source, 5)];
    theirs.amount_cents = fuzz_pick(source, 4) == 0u ? -cents : cents;
    own_transfer(export_line(&mine));
    if (fuzz_pick(source, 4) != 0u) own_transfer(export_line(&theirs));
}

static void seed_cash_reason(fuzz_cursor *source) {
    static const uint8_t reasons[] = {BOOKS_REASON_UNDOCUMENTED, BOOKS_REASON_UNDOCUMENTED, BOOKS_REASON_SALARY};
    export_entry_seed seed = {.night = fuzz_night(source), .direction = LEDGER_SHARED_OUT, .amount_cents = 7800};
    uint32_t entry = export_entry(&seed);
    uint32_t match = export_match(fuzz_month(source), match_flags[fuzz_pick(source, sizeof match_flags / sizeof match_flags[0])]);
    export_member(match, &(recon_member){.kind = BOOKS_MEMBER_CASH, .ref = entry, .night = export_day(seed.night)});
    export_member(match, &(recon_member){.kind = BOOKS_MEMBER_REASON, .reason = reasons[fuzz_pick(source, 3)],
                                         .amount_cents = 7800});
}

void view_export_fuzz_seed_matches(fuzz_cursor *source) {
    uint32_t total = fuzz_pick(source, 9);
    for (uint32_t place = 0; place < total; place++) seed_match(source);
    if (fuzz_pick(source, 2) == 0u) seed_pair(source);
    total = fuzz_pick(source, 3);
    for (uint32_t place = 0; place < total; place++) seed_cash_reason(source);
}

static void seed_report(fuzz_cursor *source, uint8_t device) {
    books_fiscal_report_set report;
    memset(&report, 0, sizeof report);
    report.device = device;
    report.kind = (uint8_t)(fuzz_pick(source, 10) == 0u ? fuzz_pick(source, 4) : 1u + fuzz_pick(source, 2));
    report.source = (uint8_t)(1u + fuzz_pick(source, 2));
    report.currency = fuzz_pick(source, 4) == 0u ? EXPORT_BGN : EXPORT_EUR;
    report.month_day = export_day(fuzz_month(source));
    report.file = fuzz_pick(source, 3) == 0u ? 0u : 1u + fuzz_pick(source, 8);
    report.flags = (uint8_t)fuzz_pick(source, 4);
    report.review = view_export_fuzz_byte(source);
    report.first_z = fuzz_pick(source, 200);
    report.last_z = report.first_z + fuzz_pick(source, 30);
    report.z_count = fuzz_pick(source, 3) == 0u ? 0u : (uint8_t)(report.last_z - report.first_z + 1u);
    for (size_t slot = 0; slot < BOOKS_AMOUNTS; slot++) report.amounts[slot] = fuzz_modest(source);
    for (size_t slot = 0; slot < BOOKS_RATES; slot++) report.rates[slot] = (uint16_t)fuzz_pick(source, 251) * 10u + (uint16_t)fuzz_pick(source, 10);
    export_report(&report);
}

void fuzz_seed_fiscal(fuzz_cursor *source) {
    static const char *const device_labels[] = {NULL, "", "bar-1", "door;1"};
    static const char *const froms[] = {"2025-06-01", "2026-11-20", "2026-12-05", "2025-06-01"};
    uint32_t total = fuzz_pick(source, 4);
    for (uint32_t place = 0; place < total; place++) {
        export_device_seed seed = {.label = device_labels[fuzz_pick(source, 4)], .serial = fuzz_pick(source, 2) == 0u ? "XB000101" : NULL,
                                   .from = froms[fuzz_pick(source, 4)], .vendor = (uint8_t)fuzz_pick(source, 5),
                                   .register_kind = (uint8_t)fuzz_pick(source, 5),
                                   .mirror = fuzz_pick(source, 2) == 0u ? BOOKS_MIRROR_POS : BOOKS_MIRROR_NONE,
                                   .pos_register = (uint16_t)fuzz_pick(source, 4)};
        uint8_t device = export_device(&seed);
        uint32_t reports = fuzz_pick(source, 6);
        for (uint32_t index = 0; index < reports; index++) seed_report(source, device);
    }
    total = fuzz_pick(source, 4);
    for (uint32_t place = 0; place < total; place++) {
        (void)export_receipt(fuzz_night(source), (uint8_t)(1u + fuzz_pick(source, 3)), (int32_t)(fuzz_modest(source) % 90000),
                             (int32_t)(fuzz_modest(source) % 90000));
    }
}

static void seed_waivers(fuzz_cursor *source) {
    static const char *const notes[] = {"Checked by hand", "", "a; b"};
    uint32_t total = fuzz_pick(source, 5);
    for (uint32_t place = 0; place < total; place++) {
        monthend_mark_row mark = {.item = (uint8_t)(1u + fuzz_pick(source, 8)), .subject = (uint8_t)fuzz_pick(source, 4),
                                  .report = (uint8_t)fuzz_pick(source, 3), .person = fuzz_pick(source, 3) == 0u ? 0u : EXPORT_PERSON + fuzz_pick(source, 2),
                                  .decided_utc = export_utc(fuzz_night(source), (int32_t)fuzz_pick(source, 86400u / 64u) * 64)};
        const char *note = notes[fuzz_pick(source, 3)];
        memcpy(mark.note, note, strlen(note));
        export_waive(fuzz_month(source), &mark);
        if (fuzz_pick(source, 6) == 0u) export_months()->marks[export_months()->n_marks - 1u].action = BOOKS_MARK_CONFIRM;
    }
}

static void seed_closed(fuzz_cursor *source, const char *month) {
    books_month_figures figures = {.bank_net_cents = fuzz_modest(source), .cash_net_cents = fuzz_modest(source),
                                   .invoices_euro_cents = fuzz_modest(source), .receipts_cents = fuzz_modest(source),
                                   .fiscal_cents = fuzz_modest(source)};
    monthend_month_row *row;
    export_closed(month, export_utc("2026-12-09", (int32_t)fuzz_pick(source, 24) * 3600 + (int32_t)fuzz_pick(source, 60) * 60), &figures);
    row = &export_months()->months[export_months()->n_months - 1u];
    row->closes = (uint8_t)(1u + fuzz_pick(source, 3));
    row->closed_by = fuzz_pick(source, 4) == 0u ? 0u : EXPORT_PERSON + fuzz_pick(source, 2);
}

void fuzz_seed_months(fuzz_cursor *source) {
    static const char *const eiks[] = {"204000028", "175000011", "2040000280001"};
    if (fuzz_pick(source, 4) != 0u) seed_closed(source, "2026-11-01");
    if (fuzz_pick(source, 3) == 0u) seed_closed(source, "2026-10-01");
    seed_waivers(source);
    for (size_t place = 0; place < 3u; place++) {
        if (fuzz_pick(source, 2) == 0u) export_class(eiks[place], (uint8_t)fuzz_pick(source, 12));
    }
}
