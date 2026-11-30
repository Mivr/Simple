#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/club/invoices/invtool/tests/itfx.h"

enum { ARENA_BYTES = 262144, WRITE_CAP = 4096, INVTOOL_TOOLS_SEEN = 9 };

typedef struct {
    const char *name;
    const char *title;
    uint8_t flags;
    const char *description;
} tool_row_t;

static const char file_description[] =
    "Records one file found in the invoices folder so that it can be read: its Drive file id, its path in the "
    "folder, its MD5 checksum, size, MIME type and modified time. Files are kept once per checksum: a file whose "
    "content is already known adds nothing and the answer names the invoice id it has, so calling this again for "
    "the same file is safe. A new file gets an invoice id and waits to be read (list_invoice_files_to_read, "
    "submit_invoice_reading). The change is immediate and lives only in this system; nothing is read from Drive "
    "here.";

static const char waiting_description[] =
    "Lists the invoice files that are waiting to be read, oldest first, with each file's invoice id, MD5 checksum, "
    "MIME kind, size, Drive file id and path, so a reader can find the file and submit what it read with "
    "submit_invoice_reading. Give include_unreadable true to also list files a reader found unreadable and no "
    "person has corrected, to try them again. A long answer stops after a whole line and its last line gives the "
    "offset that continues it. Reads only; changes nothing.";

static const char reading_description[] =
    "Records what a reader read from one invoice file (invoice_id from list_invoice_files_to_read). outcome read "
    "gives the fields as printed: supplier_name, supplier_eik, supplier_vat_number, iban, bic, invoice_number, "
    "issue_date, tax_event_date, due_date (only when printed), net, vat, gross, currency, payment_method, "
    "document_kind and paid_on_document, each optional; confidence, an object from those field names to 0..100 (a "
    "field without one counts as 0); needs_review, the names of the fields a person must check (shown to people "
    "until a person corrects them); and extractors, local or local_and_claude (whether Claude was one of the "
    "extractors). reason is then an optional remark. outcome unreadable, not_an_invoice or skipped needs reason (at "
    "most 160 bytes) and no fields (extractors is still allowed). A file is read once: a second, different reading "
    "is refused once it was read or found not to be an invoice, and any reading is refused once a person corrected "
    "or marked it; unreadable and skipped files may be read again. Sending the same reading again changes nothing. "
    "The change is immediate and lives only in this system.";

static const char list_description[] =
    "Lists supplier invoices with what is needed to pay them: supplier, EIK, invoice number, date, gross amount, "
    "due date, payment method, IBAN and whether and how it was paid (by bank through a payment request, in cash "
    "through a cash ledger entry, elsewhere, or as printed on the document). status is unpaid (default: unpaid and "
    "payment requested, with totals to pay per supplier and IBAN), paid, problems (unreadable files and readings to "
    "check) or all (every file, also those that are not invoices). Optionally give from_date and to_date "
    "(YYYY-MM-DD, the invoice date; a file not read yet counts by the day it was found) and supplier (the EIK, or "
    "part of the name). Euro totals convert BGN at the fixed rate 1.95583. A long answer stops after a whole line "
    "and its last line gives the offset that continues it. Reads only; changes nothing.";

static const char get_description[] =
    "Shows one invoice file with everything known about it: the file (path, Drive link, size, checksum, times), its "
    "state, every field read with its confidence, which fields the reader asks a person to check, which a person "
    "corrected, which extractors read it (local models, or local models and Claude), the payment (request, cash "
    "ledger entry, elsewhere or as printed) and, for an unpaid invoice paid in cash, cash ledger entries of the "
    "same amount that may be its payment. Give invoice_id, or md5 (the file's checksum). Reads only; changes "
    "nothing.";

static const char correct_description[] =
    "Corrects fields of one invoice as a person read them; a corrected field always wins over what the reader read "
    "and is no longer flagged to check. Give invoice_id and any of supplier_name, supplier_eik, supplier_vat_number, "
    "iban, bic, invoice_number, issue_date, tax_event_date, due_date, net, vat, gross, currency, payment_method, "
    "document_kind and paid_on_document; \"\" clears a text or date and 0 clears an amount. Correcting a file that "
    "was not read, or was marked not an invoice, makes it an invoice read by you. While the invoice is in a payment "
    "request that is requested or paid, its supplier EIK, IBAN, gross, currency and kind cannot change. The change "
    "is immediate and lives only in this system.";

static const char link_description[] =
    "Records how one invoice was paid when it was not paid through a payment request: give cash_entry_id, the cash "
    "ledger entry (cash taken out) that paid it (one entry may pay several invoices), or paid_elsewhere, a short "
    "note on how it was paid (for example by the owner's own card), at most 160 bytes. Payment requests link their "
    "invoices themselves. Refused when the invoice already has a live payment; unlink it first with "
    "unlink_invoice_payment. The change is immediate and lives only in this system; no money moves.";

static const char unlink_description[] =
    "Removes the payment link of one invoice (a cash ledger entry, a paid-elsewhere note, or a payment request that "
    "was cancelled), so the invoice counts as unpaid again unless the document says it was paid. A link to a "
    "payment request that is still requested or already paid cannot be removed here; cancel the request in the "
    "bank tools. The change is immediate and lives only in this system; no money moves.";

static const char mark_description[] =
    "Marks one file of the invoice list as not an invoice (for example a delivery note, a statement, or a second "
    "scan of an invoice already listed), with a reason of at most 160 bytes. It then leaves the unpaid list and "
    "raises no notification; it stays in list_invoices with status all. Refused while the file has a payment link. "
    "To undo, give its fields with correct_invoice. The change is immediate and lives only in this system.";

static const tool_row_t k_rows[] = {
    {"submit_invoice_file", "Submit an invoice file", MCP_TOOL_IDEMPOTENT, file_description},
    {"list_invoice_files_to_read", "List invoice files to read", MCP_TOOL_READ_ONLY, waiting_description},
    {"submit_invoice_reading", "Submit what was read from an invoice file", MCP_TOOL_IDEMPOTENT, reading_description},
    {"list_invoices", "List invoices", MCP_TOOL_READ_ONLY, list_description},
    {"get_invoice", "Get one invoice", MCP_TOOL_READ_ONLY, get_description},
    {"correct_invoice", "Correct an invoice", 0, correct_description},
    {"link_invoice_payment", "Link an invoice to its payment", 0, link_description},
    {"unlink_invoice_payment", "Unlink an invoice from its payment", MCP_TOOL_DESTRUCTIVE, unlink_description},
    {"mark_not_an_invoice", "Mark a file as not an invoice", MCP_TOOL_DESTRUCTIVE, mark_description},
};

static _Alignas(64) unsigned char g_arena_memory[ARENA_BYTES];
static core_arena_t g_arena;
static char g_written[2][WRITE_CAP];

static bool str_is(core_str_t text, const char *expected) {
    return core_str_eq(text, core_str_from_cstr(expected));
}

static const json_value_t *g_schemas[INVTOOL_TOOLS_SEEN];

static bool parse_schemas(void) {
    size_t position;
    if (!core_arena_init(&g_arena, g_arena_memory, sizeof g_arena_memory)) return false;
    for (position = 0; position < INVTOOL_TOOLS_SEEN && position < invtool_toolset.n_tools; position++) {
        g_schemas[position] = NULL;
        core_str_t schema = invtool_toolset.tools[position].input_schema;
        if (json_parse(&g_arena, schema, NULL, &g_schemas[position], NULL) != JSON_OK) return false;
    }
    return true;
}

static const json_value_t *schema_of(size_t tool) {
    return tool < INVTOOL_TOOLS_SEEN ? g_schemas[tool] : NULL;
}

static const json_value_t *property(size_t tool, const char *name) {
    return json_obj_get(json_obj_get(schema_of(tool), core_str_from_cstr("properties")), core_str_from_cstr(name));
}

static bool limit_is(size_t tool, const char *name, const char *limit, uint64_t expected) {
    uint64_t value = 0;
    return json_get_u64(json_obj_get(property(tool, name), core_str_from_cstr(limit)), &value) && value == expected;
}

static bool type_is(size_t tool, const char *name, const char *expected) {
    core_str_t type = {NULL, 0};
    const json_value_t *given = json_obj_get(property(tool, name), core_str_from_cstr("type"));
    return json_get_str(given, &type) && str_is(type, expected);
}

static bool same_property(size_t first, size_t second, const char *name) {
    core_buf_t one, two;
    if (!core_buf_init(&one, g_written[0], WRITE_CAP) || !core_buf_init(&two, g_written[1], WRITE_CAP)) return false;
    if (!json_write(&one, property(first, name)) || !json_write(&two, property(second, name))) return false;
    return strcmp(core_buf_cstr(&one), core_buf_cstr(&two)) == 0;
}

static void t_the_toolset_has_nine_tools_in_a_fixed_order(ctest_t *test) {
    size_t position;
    CHECK(test, strcmp(invtool_toolset.name, "invoices") == 0);
    CHECK_EQ_U64(test, invtool_toolset.n_tools, 9);
    CHECK_EQ_U64(test, invtool_toolset.ctx_bytes, sizeof(invtool_ctx_t));
    for (position = 0; position < invtool_toolset.n_tools && position < sizeof k_rows / sizeof k_rows[0]; position++) {
        CHECK(test, str_is(invtool_toolset.tools[position].name, k_rows[position].name));
        CHECK(test, str_is(invtool_toolset.tools[position].title, k_rows[position].title));
        CHECK_EQ_U64(test, invtool_toolset.tools[position].flags, k_rows[position].flags);
        CHECK(test, str_is(invtool_toolset.tools[position].description, k_rows[position].description));
        CHECK(test, invtool_toolset.tools[position].call != NULL);
    }
}

static void t_every_schema_is_a_closed_object_with_the_contract_limits(ctest_t *test) {
    size_t position;
    CHECK(test, parse_schemas());
    for (position = 0; position < invtool_toolset.n_tools; position++) {
        bool open = true;
        const json_value_t *closed = json_obj_get(schema_of(position), core_str_from_cstr("additionalProperties"));
        CHECK(test, json_get_bool(closed, &open));
        CHECK(test, !open);
    }
    CHECK(test, limit_is(0, "size_bytes", "maximum", 4294967295u));
    CHECK(test, limit_is(0, "modified_utc_s", "maximum", 4102444799u));
    CHECK(test, limit_is(1, "offset", "maximum", INVOICES_CAP));
    CHECK(test, limit_is(2, "invoice_id", "maximum", INVOICES_CAP));
    CHECK(test, limit_is(3, "offset", "maximum", INVOICES_CAP));
    CHECK(test, limit_is(6, "cash_entry_id", "maximum", LEDGER_ENTRIES_CAP));
}

static void t_shared_properties_merge_into_one_family(ctest_t *test) {
    static const size_t with_invoice[] = {2, 4, 5, 6, 7, 8};
    uint8_t field;
    size_t position;
    CHECK(test, parse_schemas());
    for (position = 0; position < sizeof with_invoice / sizeof with_invoice[0]; position++) {
        CHECK(test, type_is(with_invoice[position], "invoice_id", "integer"));
        CHECK(test, limit_is(with_invoice[position], "invoice_id", "minimum", 1));
    }
    CHECK(test, type_is(2, "reason", "string") && type_is(8, "reason", "string"));
    CHECK(test, type_is(1, "offset", "integer") && type_is(3, "offset", "integer"));
    CHECK(test, type_is(0, "md5", "string") && type_is(4, "md5", "string"));
    for (field = 1; field <= INVOICES_FIELDS; field++) {
        core_str_t name = invoices_field_name(field);
        char named[32];
        memcpy(named, name.ptr, name.len);
        named[name.len] = 0;
        CHECK(test, property(2, named) != NULL);
        CHECK(test, same_property(2, 5, named));
    }
}

static bool zeroed(const invtool_ctx_t *ctx) {
    static const invtool_ctx_t zero;
    return memcmp(ctx, &zero, sizeof zero) == 0;
}

static void t_bind_fails_and_zeroes_without_each_slice(ctest_t *test) {
    static const uint8_t slices[] = {INVOICES_SLICE,    INVOICES_TEXTS_SLICE, LEDGER_SLICE,
                                     LEDGER_TEXTS_SLICE, CLUB_SLICE_PEOPLE,   PAYREQ_SLICE};
    size_t position;
    CHECK(test, itfx_open(itfx_local("2026-12-01", 8, 0)));
    for (position = 0; position < sizeof slices / sizeof slices[0]; position++) {
        CHECK(test, !itfx_bind_without(slices[position]));
        CHECK(test, zeroed(itfx_ctx()));
    }
    CHECK(test, itfx_bind_without(ITFX_NO_SLICE));
    CHECK(test, !zeroed(itfx_ctx()));
    CHECK(test, !invtool_toolset.bind(itfx_ctx(), NULL));
    CHECK(test, zeroed(itfx_ctx()));
    CHECK(test, !invtool_toolset.bind(NULL, NULL));
}

static void t_a_tool_without_an_answer_buffer_fails(ctest_t *test) {
    bool is_error = false;
    size_t position;
    CHECK(test, itfx_open(itfx_local("2026-12-01", 8, 0)));
    for (position = 0; position < invtool_toolset.n_tools; position++) {
        CHECK(test, !invtool_toolset.tools[position].call(itfx_ctx(), NULL, NULL, &is_error));
    }
}

CTEST_SUITE("invtool_table",
            {"the_toolset_has_nine_tools_in_a_fixed_order", t_the_toolset_has_nine_tools_in_a_fixed_order},
            {"every_schema_is_a_closed_object_with_the_contract_limits",
             t_every_schema_is_a_closed_object_with_the_contract_limits},
            {"shared_properties_merge_into_one_family", t_shared_properties_merge_into_one_family},
            {"bind_fails_and_zeroes_without_each_slice", t_bind_fails_and_zeroes_without_each_slice},
            {"a_tool_without_an_answer_buffer_fails", t_a_tool_without_an_answer_buffer_fails})
