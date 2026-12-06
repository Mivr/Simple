#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/view_export/tests/view_export_world.h"

enum { FEE_LINES = 158, ICE_MATCH = 240, PAGE_LINES = 801 };

static const char bank_lines_example[] =
    "account;booked;value;amount;balance_after;name;party_account;reference;bank_ref;kind;rows;match;explained_by\n"
    "bank-main;2026-11-30;2026-11-30;-245.80;;Example Ice Ltd;BG95EXMP12341012345678;Invoice 0000001234;5120001;"
    "transfer_out;1;240;invoice 0000001234 Example Ice Ltd\n";

static uint32_t line_on(const char *day, int64_t cents, const char *kind, const char *ref) {
    export_line_seed seed = {.account = 1, .kind = world_line_kind(kind), .rows = 1, .booked = day, .amount_cents = cents,
                             .balance_cents = BANKBOOK_NO_BALANCE, .ref = ref};
    uint32_t line = export_line(&seed);
    export_allocate(line, cents);
    return line;
}

static uint32_t settle(uint32_t line, const recon_member *reason) {
    uint32_t match = export_match("2026-11-01", RECON_MATCH_BALANCED);
    export_member(match, &(recon_member){.kind = BOOKS_MEMBER_LINE, .ref = line});
    export_member(match, reason);
    return match;
}

static bool bank_main(void) {
    export_line_seed ice = {.account = 1, .kind = world_line_kind("transfer_out"), .rows = 1, .booked = "2026-11-30",
                            .amount_cents = -24580, .balance_cents = BANKBOOK_NO_BALANCE, .name = "Example Ice Ltd",
                            .party = "BG95EXMP12341012345678", .reference = "Invoice 0000001234", .ref = "5120001"};
    export_invoice_seed invoice = {.issued = "2026-11-20", .number = "0000001234", .supplier = "Example Ice Ltd",
                                   .gross_cents = 24580, .currency = EXPORT_EUR, .kind = INVOICES_KIND_INVOICE};
    uint32_t line;
    if (!export_open() || export_account("bank-main", EXPORT_EUR, NULL) != 1) return false;
    export_closed("2026-11-01", export_utc("2026-12-09", 64800), NULL);
    line = line_on("2026-11-03", -100, "transfer_out", "01000000-0000-0000-0000-0000000000c7");
    (void)settle(line, &(recon_member){.kind = BOOKS_MEMBER_REASON, .reason = BOOKS_REASON_UNDOCUMENTED});
    for (uint32_t place = 0; place < FEE_LINES; place++) {
        (void)settle(line_on("2026-11-10", -100, "fee", NULL), &(recon_member){.kind = BOOKS_MEMBER_REASON, .reason = BOOKS_REASON_FEE});
    }
    line = export_line(&ice);
    export_matches()->n_matches = ICE_MATCH - 1u;
    return settle(line, &(recon_member){.kind = BOOKS_MEMBER_INVOICE, .ref = export_invoice(&invoice)}) == ICE_MATCH;
}

static void t_the_bank_lines_example_is_exact(ctest_t *test) {
    const char *text;
    CHECK(test, bank_main());
    CHECK_EQ_STR(test, world_part(BOOKS_PART_BANK_LINES, FEE_LINES + 1u), bank_lines_example);
    text = world_part(BOOKS_PART_BANK_LINES, 0);
    CHECK_EQ_U64(test, export_rows(text), FEE_LINES + 3u);
    CHECK_EQ_STR(test, export_row(text, 1),
                 "bank-main;2026-11-03;2026-11-03;-1.00;;;;;01000000-0000-0000-0000-0000000000c7;transfer_out;1;1;"
                 "no document");
    CHECK_EQ_STR(test, export_row(text, 2), "bank-main;2026-11-10;2026-11-10;-1.00;;;;;0;fee;1;2;fee");
}

static void t_the_manifest_counts_the_bank_lines(ctest_t *test) {
    const char *text;
    CHECK(test, bank_main());
    text = world_part(BOOKS_PART_MANIFEST, 0);
    CHECK_EQ_STR(test, export_row(text, 4), "Part bank_lines: 160 lines, in 0.00 EUR, out -404.80 EUR, 1 not matched.");
    export_allocate(FEE_LINES + 2u, -24580);
    CHECK_EQ_STR(test, export_row(world_part(BOOKS_PART_MANIFEST, 0), 4),
                 "Part bank_lines: 160 lines, in 0.00 EUR, out -404.80 EUR, all matched.");
    export_book()->lines[2].line.void_reason = 1;
    CHECK_EQ_STR(test, export_row(world_part(BOOKS_PART_MANIFEST, 0), 4),
                 "Part bank_lines: 159 lines, in 0.00 EUR, out -403.80 EUR, all matched.");
    CHECK_EQ_U64(test, export_rows(world_part(BOOKS_PART_BANK_LINES, 0)), FEE_LINES + 2u);
}

static void t_texts_with_separators_are_quoted(ctest_t *test) {
    export_line_seed seed = {.account = 1, .kind = world_line_kind("transfer_in"), .rows = 2, .booked = "2026-11-04",
                             .value = "2026-11-05", .amount_cents = 1250, .balance_cents = -7, .name = "Smith \"and\" Co; Ltd",
                             .party = "line\nbreak", .reference = "\"", .ref = "77"};
    CHECK(test, export_open());
    CHECK(test, export_account("main;eur", EXPORT_EUR, NULL) == 1);
    export_closed("2026-11-01", export_utc("2026-12-01", 0), NULL);
    (void)export_line(&seed);
    CHECK_EQ_STR(test, export_row(world_part(BOOKS_PART_BANK_LINES, 0), 1),
                 "\"main;eur\";2026-11-04;2026-11-05;12.50;-0.07;\"Smith \"\"and\"\" Co; Ltd\";\"line");
    CHECK_EQ_STR(test, export_row(world_part(BOOKS_PART_BANK_LINES, 0), 2), "break\";\"\"\"\";77;transfer_in;2;;");
}

static void t_explanations_join_every_member(ctest_t *test) {
    uint32_t line, match;
    CHECK(test, export_open());
    CHECK(test, export_account("", EXPORT_EUR, NULL) == 1);
    export_closed("2026-11-01", export_utc("2026-12-01", 0), NULL);
    line = line_on("2026-11-05", 5000, "transfer_in", NULL);
    match = settle(line, &(recon_member){.kind = BOOKS_MEMBER_REASON, .reason = BOOKS_REASON_CARD_INCOME,
                                         .night = export_day("2026-11-04")});
    export_member(match, &(recon_member){.kind = BOOKS_MEMBER_REQUEST, .ref = 7});
    match = settle(line, &(recon_member){.kind = BOOKS_MEMBER_REASON, .reason = BOOKS_REASON_OTHER});
    export_note(match, "kept; for now");
    (void)settle(line, &(recon_member){.kind = BOOKS_MEMBER_REASON, .reason = BOOKS_REASON_OWN_TRANSFER});
    CHECK_EQ_STR(test, export_row(world_part(BOOKS_PART_BANK_LINES, 0), 1),
                 ";2026-11-05;2026-11-05;50.00;;;;;0;transfer_in;1;1 2 3;\"card income 2026-11-04 + request 7 + other: "
                 "kept; for now + in transit\"");
    export_matches()->members[1].night = 0;
    CHECK(test, strstr(export_row(world_part(BOOKS_PART_BANK_LINES, 0), 1), ";\"card income + request 7") != NULL);
}

static void t_an_own_transfer_names_the_other_account(ctest_t *test) {
    export_line_seed theirs = {.account = 2, .kind = world_line_kind("transfer_in"), .rows = 1, .booked = "2026-11-12",
                               .amount_cents = 5000, .balance_cents = BANKBOOK_NO_BALANCE};
    uint32_t mine, other;
    CHECK(test, export_open());
    CHECK(test, export_account("main", EXPORT_EUR, NULL) == 1 && export_account("", EXPORT_EUR, NULL) == 2);
    export_closed("2026-11-01", export_utc("2026-12-01", 0), NULL);
    mine = line_on("2026-11-05", -5000, "transfer_out", NULL);
    other = export_line(&theirs);
    (void)settle(mine, &(recon_member){.kind = BOOKS_MEMBER_REASON, .reason = BOOKS_REASON_OWN_TRANSFER});
    (void)settle(other, &(recon_member){.kind = BOOKS_MEMBER_REASON, .reason = BOOKS_REASON_OWN_TRANSFER});
    CHECK_EQ_STR(test, export_row(world_part(BOOKS_PART_BANK_LINES, 0), 1),
                 "main;2026-11-05;2026-11-05;-50.00;;;;;0;transfer_out;1;1;own transfer account 2");
    CHECK_EQ_STR(test, export_row(world_part(BOOKS_PART_BANK_LINES, 0), 2),
                 ";2026-11-12;2026-11-12;50.00;;;;;0;transfer_in;1;2;own transfer main");
    export_book()->lines[other - 1u].line.booked_day = export_day("2026-11-13");
    CHECK_EQ_STR(test, export_row(world_part(BOOKS_PART_BANK_LINES, 0), 1),
                 "main;2026-11-05;2026-11-05;-50.00;;;;;0;transfer_out;1;1;in transit");
    export_book()->lines[other - 1u].line.booked_day = export_day("2026-11-12");
    export_book()->lines[other - 1u].line.account = 1;
    CHECK(test, strstr(export_row(world_part(BOOKS_PART_BANK_LINES, 0), 1), ";1;1;in transit") != NULL);
}

static void t_a_pair_needs_an_own_transfer_on_both_sides(ctest_t *test) {
    export_line_seed theirs = {.account = 2, .kind = world_line_kind("transfer_in"), .rows = 1, .booked = "2026-11-12",
                               .amount_cents = 5000, .balance_cents = BANKBOOK_NO_BALANCE};
    uint32_t mine;
    CHECK(test, export_open());
    CHECK(test, export_account("main", EXPORT_EUR, NULL) == 1 && export_account("side", EXPORT_EUR, NULL) == 2);
    export_closed("2026-11-01", export_utc("2026-12-01", 0), NULL);
    mine = line_on("2026-11-05", -5000, "transfer_out", NULL);
    (void)settle(mine, &(recon_member){.kind = BOOKS_MEMBER_REASON, .reason = BOOKS_REASON_OWN_TRANSFER});
    (void)settle(export_line(&theirs), &(recon_member){.kind = BOOKS_MEMBER_REASON, .reason = BOOKS_REASON_FEE});
    CHECK(test, strstr(export_row(world_part(BOOKS_PART_BANK_LINES, 0), 1), ";1;1;in transit") != NULL);
    export_matches()->members[3].reason = BOOKS_REASON_OWN_TRANSFER;
    CHECK(test, strstr(export_row(world_part(BOOKS_PART_BANK_LINES, 0), 1), ";1;1;own transfer side") != NULL);
}

static size_t page_of(ctest_t *test, uint32_t offset, uint32_t *next) {
    char cut[96];
    const char *text = world_part(BOOKS_PART_BANK_LINES, offset);
    size_t rows = export_rows(text);
    CHECK(test, strncmp(export_row(text, 0), "account;booked;", 15) == 0);
    if (offset + rows - 1u >= PAGE_LINES) {
        *next = 0;
        return rows - 1u;
    }
    *next = offset + (uint32_t)rows - 2u;
    snprintf(cut, sizeof cut, "%u more rows not shown; call again with offset %u.", (unsigned)(PAGE_LINES - *next), (unsigned)*next);
    CHECK_EQ_STR(test, export_row(text, rows - 1u), cut);
    CHECK(test, strlen(text) <= VIEW_EXPORT_TEXT_BUDGET);
    return rows - 2u;
}

static void t_a_long_part_comes_in_pages(ctest_t *test) {
    uint32_t offset = 0, next = 0, pages = 0;
    size_t total = 0;
    CHECK(test, export_open());
    CHECK(test, export_account("bank-main", EXPORT_EUR, NULL) == 1);
    export_closed("2026-11-01", export_utc("2026-12-01", 0), NULL);
    for (uint32_t place = 0; place < PAGE_LINES; place++) (void)line_on("2026-11-10", -100, "fee", "01000000-0000-0000-0000-0000000000c7");
    do {
        total += page_of(test, offset, &next);
        offset = next;
        pages++;
    } while (next != 0 && pages < 20);
    CHECK_EQ_U64(test, total, PAGE_LINES);
    CHECK(test, pages > 2u);
    CHECK_EQ_STR(test, export_row(world_part(BOOKS_PART_BANK_LINES, 0), 274), "528 more rows not shown; call again with offset 273.");
}

static void t_a_row_that_does_not_fit_ends_the_page(ctest_t *test) {
    export_line_seed wide = {.account = 1, .kind = world_line_kind("fee"), .rows = 1, .booked = "2026-11-10", .amount_cents = -100,
                             .balance_cents = BANKBOOK_NO_BALANCE, .name = "Example Long Name Ltd",
                             .ref = "01000000-0000-0000-0000-0000000000c7"};
    const char *text;
    CHECK(test, export_open());
    CHECK(test, export_account("bank-main", EXPORT_EUR, NULL) == 1);
    export_closed("2026-11-01", export_utc("2026-12-01", 0), NULL);
    for (uint32_t place = 0; place < 272u; place++) (void)line_on("2026-11-10", -100, "fee", wide.ref);
    (void)export_line(&wide);
    (void)line_on("2026-11-10", -100, "fee", NULL);
    text = world_part(BOOKS_PART_BANK_LINES, 0);
    CHECK_EQ_U64(test, export_rows(text), 274);
    CHECK_EQ_STR(test, export_row(text, 273), "2 more rows not shown; call again with offset 272.");
    text = world_part(BOOKS_PART_BANK_LINES, 272);
    CHECK_EQ_U64(test, export_rows(text), 3);
    CHECK(test, strstr(text, "Example Long Name Ltd") != NULL);
}

CTEST_SUITE("view_export_bank", {"the_bank_lines_example_is_exact", t_the_bank_lines_example_is_exact},
            {"the_manifest_counts_the_bank_lines", t_the_manifest_counts_the_bank_lines},
            {"texts_with_separators_are_quoted", t_texts_with_separators_are_quoted},
            {"explanations_join_every_member", t_explanations_join_every_member},
            {"an_own_transfer_names_the_other_account", t_an_own_transfer_names_the_other_account},
            {"a_pair_needs_an_own_transfer_on_both_sides", t_a_pair_needs_an_own_transfer_on_both_sides},
            {"a_long_part_comes_in_pages", t_a_long_part_comes_in_pages},
            {"a_row_that_does_not_fit_ends_the_page", t_a_row_that_does_not_fit_ends_the_page})
