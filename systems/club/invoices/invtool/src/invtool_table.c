#include "systems/club/invoices/invtool/src/invtool_internal.h"

_Static_assert(INVOICES_CAP == 8192, "the schemas and the invoice_id and offset errors say 8192");
_Static_assert(INVOICES_SUPPLIER_MAX == 120, "the schemas and the supplier errors say 120 bytes");
_Static_assert(INVOICES_NUMBER_MAX == 32, "the schemas and the invoice_number error say 32 bytes");
_Static_assert(INVOICES_NOTE_MAX == 160, "the descriptions and the reason errors say 160 bytes");
_Static_assert(INVOICES_PATH_MAX == 255, "the schema and the path error say 255 bytes");
_Static_assert(INVOICES_DRIVE_ID_MAX == 64, "the drive_file_id error says 64");
_Static_assert(LEDGER_ENTRIES_CAP == 6144, "the cash_entry_id schema and error say 6144");
_Static_assert(INVOICES_CONFIDENCE_MAX == 100, "the confidence schema and error say 100");

static const char file_description[] =
    "Records one file found in the invoices folder so that it can be read: its Drive file id, its path in the "
    "folder, its MD5 checksum, size, MIME type and modified time. Files are kept once per checksum: a file whose "
    "content is already known adds nothing and the answer names the invoice id it has, so calling this again for "
    "the same file is safe. A new file gets an invoice id and waits to be read (list_invoice_files_to_read, "
    "submit_invoice_reading). The change is immediate and lives only in this system; nothing is read from Drive "
    "here.";

static const char file_schema[] =
    "{\"type\":\"object\",\"properties\":{"
    "\"drive_file_id\":{\"type\":\"string\",\"description\":\"The Drive file id.\"},"
    "\"path\":{\"type\":\"string\",\"description\":\"Path of the file inside the invoices folder, at most 255 "
    "bytes.\"},"
    "\"md5\":{\"type\":\"string\",\"description\":\"MD5 checksum of the content, 32 hexadecimal digits.\"},"
    "\"size_bytes\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":4294967295,\"description\":\"Size in "
    "bytes.\"},"
    "\"mime_type\":{\"type\":\"string\",\"description\":\"MIME type, for example application/pdf.\"},"
    "\"modified_utc_s\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":4102444799,\"description\":\"Modified "
    "time in Drive as Unix seconds; 0 or absent when not known.\"}},"
    "\"required\":[\"drive_file_id\",\"path\",\"md5\",\"size_bytes\",\"mime_type\"],\"additionalProperties\":false}";

static const char waiting_description[] =
    "Lists the invoice files that are waiting to be read, oldest first, with each file's invoice id, MD5 checksum, "
    "MIME kind, size, Drive file id and path, so a reader can find the file and submit what it read with "
    "submit_invoice_reading. Give include_unreadable true to also list files a reader found unreadable and no "
    "person has corrected, to try them again. A long answer stops after a whole line and its last line gives the "
    "offset that continues it. Reads only; changes nothing.";

static const char waiting_schema[] =
    "{\"type\":\"object\",\"properties\":{"
    "\"include_unreadable\":{\"type\":\"boolean\",\"description\":\"true to also list files found unreadable, to "
    "read them again.\"},"
    "\"offset\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":8192,\"description\":\"Files to skip; the last "
    "line of a cut answer gives it.\"}},\"additionalProperties\":false}";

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

static const char reading_schema[] =
    "{\"type\":\"object\",\"properties\":{"
    "\"invoice_id\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":8192,\"description\":\"The invoice id from "
    "list_invoice_files_to_read.\"},"
    "\"outcome\":{\"type\":\"string\",\"enum\":[\"read\",\"unreadable\",\"not_an_invoice\",\"skipped\"],"
    "\"description\":\"What reading the file gave.\"},"
    "\"reason\":{\"type\":\"string\",\"description\":\"Why the file was not read, at most 160 bytes; with outcome "
    "read an optional remark.\"},"
    "\"supplier_name\":{\"type\":\"string\",\"description\":\"The supplier's name as printed, at most 120 bytes.\"},"
    "\"supplier_eik\":{\"type\":\"string\",\"description\":\"The supplier's EIK (Bulgarian company number), 9 or 13 "
    "digits.\"},"
    "\"supplier_vat_number\":{\"type\":\"string\",\"description\":\"The supplier's VAT number, for example "
    "BG204123454.\"},"
    "\"iban\":{\"type\":\"string\",\"description\":\"The supplier's IBAN as printed; spaces are removed.\"},"
    "\"bic\":{\"type\":\"string\",\"description\":\"The supplier's bank BIC, 8 or 11 characters.\"},"
    "\"invoice_number\":{\"type\":\"string\",\"description\":\"The invoice number as printed, at most 32 bytes.\"},"
    "\"issue_date\":{\"type\":\"string\",\"description\":\"Date of issue, YYYY-MM-DD.\"},"
    "\"tax_event_date\":{\"type\":\"string\",\"description\":\"Date of the tax event, YYYY-MM-DD.\"},"
    "\"due_date\":{\"type\":\"string\",\"description\":\"Payment due date, YYYY-MM-DD, only when printed.\"},"
    "\"net\":{\"type\":\"number\",\"description\":\"Net amount (tax base), at most two decimals.\"},"
    "\"vat\":{\"type\":\"number\",\"description\":\"VAT amount, at most two decimals.\"},"
    "\"gross\":{\"type\":\"number\",\"description\":\"Total to pay, at most two decimals; negative for a credit "
    "note when printed so.\"},"
    "\"currency\":{\"type\":\"string\",\"enum\":[\"EUR\",\"BGN\",\"USD\",\"GBP\",\"CHF\",\"RON\",\"PLN\",\"CZK\","
    "\"HUF\",\"SEK\",\"DKK\",\"NOK\",\"TRY\"],\"description\":\"Currency of the amounts; the primary one when two "
    "are printed.\"},"
    "\"payment_method\":{\"type\":\"string\",\"enum\":[\"bank_transfer\",\"card\",\"cash\",\"other\"],"
    "\"description\":\"Payment method as printed.\"},"
    "\"document_kind\":{\"type\":\"string\",\"enum\":[\"invoice\",\"credit_note\",\"debit_note\",\"proforma\"],"
    "\"description\":\"Kind of document; default invoice.\"},"
    "\"paid_on_document\":{\"type\":\"boolean\",\"description\":\"true when the document itself says it was paid (a "
    "paid mark, an attached till receipt, or card payment at a terminal).\"},"
    "\"confidence\":{\"type\":\"object\",\"additionalProperties\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":"
    "100},\"description\":\"Per reading field name, how sure the reader is, 0 to 100.\"},"
    "\"needs_review\":{\"type\":\"array\",\"items\":{\"type\":\"string\",\"enum\":[\"supplier_name\","
    "\"supplier_eik\",\"supplier_vat_number\",\"iban\",\"bic\",\"invoice_number\",\"issue_date\","
    "\"tax_event_date\",\"due_date\",\"net\",\"vat\",\"gross\",\"currency\",\"payment_method\",\"document_kind\","
    "\"paid_on_document\"]},\"uniqueItems\":true,\"description\":\"Reading fields a person must check.\"},"
    "\"extractors\":{\"type\":\"string\",\"enum\":[\"local\",\"local_and_claude\"],\"default\":\"local\","
    "\"description\":\"local, or local_and_claude when Claude was one of the extractors.\"}},"
    "\"required\":[\"invoice_id\",\"outcome\"],\"additionalProperties\":false}";

static const char list_description[] =
    "Lists supplier invoices with what is needed to pay them: supplier, EIK, invoice number, date, gross amount, "
    "due date, payment method, IBAN and whether and how it was paid (by bank through a payment request, in cash "
    "through a cash ledger entry, elsewhere, or as printed on the document). status is unpaid (default: unpaid and "
    "payment requested, with totals to pay per supplier and IBAN), paid, problems (unreadable files and readings to "
    "check) or all (every file, also those that are not invoices). Optionally give from_date and to_date "
    "(YYYY-MM-DD, the invoice date; a file not read yet counts by the day it was found) and supplier (the EIK, or "
    "part of the name). Euro totals convert BGN at the fixed rate 1.95583. A long answer stops after a whole line "
    "and its last line gives the offset that continues it. Reads only; changes nothing.";

static const char list_schema[] =
    "{\"type\":\"object\",\"properties\":{"
    "\"status\":{\"type\":\"string\",\"enum\":[\"unpaid\",\"paid\",\"all\",\"problems\"],\"description\":\"unpaid "
    "(default), paid, all or problems.\"},"
    "\"from_date\":{\"type\":\"string\",\"description\":\"First invoice date, YYYY-MM-DD.\"},"
    "\"to_date\":{\"type\":\"string\",\"description\":\"Last invoice date, YYYY-MM-DD.\"},"
    "\"supplier\":{\"type\":\"string\",\"description\":\"The supplier's EIK, or part of its name, at most 120 "
    "bytes.\"},"
    "\"offset\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":8192,\"description\":\"Invoices to skip; the last "
    "line of a cut answer gives it.\"}},\"additionalProperties\":false}";

static const char get_description[] =
    "Shows one invoice file with everything known about it: the file (path, Drive link, size, checksum, times), its "
    "state, every field read with its confidence, which fields the reader asks a person to check, which a person "
    "corrected, which extractors read it (local models, or local models and Claude), the payment (request, cash "
    "ledger entry, elsewhere or as printed) and, for an unpaid invoice paid in cash, cash ledger entries of the "
    "same amount that may be its payment. Give invoice_id, or md5 (the file's checksum). Reads only; changes "
    "nothing.";

static const char get_schema[] =
    "{\"type\":\"object\",\"properties\":{"
    "\"invoice_id\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":8192,\"description\":\"The invoice id.\"},"
    "\"md5\":{\"type\":\"string\",\"description\":\"The file's MD5 checksum, 32 hexadecimal digits.\"}},"
    "\"additionalProperties\":false}";

static const char correct_description[] =
    "Corrects fields of one invoice as a person read them; a corrected field always wins over what the reader read "
    "and is no longer flagged to check. Give invoice_id and any of supplier_name, supplier_eik, supplier_vat_number, "
    "iban, bic, invoice_number, issue_date, tax_event_date, due_date, net, vat, gross, currency, payment_method, "
    "document_kind and paid_on_document; \"\" clears a text or date and 0 clears an amount. Correcting a file that "
    "was not read, or was marked not an invoice, makes it an invoice read by you. While the invoice is in a payment "
    "request that is requested or paid, its supplier EIK, IBAN, gross, currency and kind cannot change. The change "
    "is immediate and lives only in this system.";

static const char correct_schema[] =
    "{\"type\":\"object\",\"properties\":{"
    "\"invoice_id\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":8192,\"description\":\"The invoice to "
    "correct.\"},"
    "\"supplier_name\":{\"type\":\"string\",\"description\":\"The supplier's name as printed, at most 120 bytes.\"},"
    "\"supplier_eik\":{\"type\":\"string\",\"description\":\"The supplier's EIK (Bulgarian company number), 9 or 13 "
    "digits.\"},"
    "\"supplier_vat_number\":{\"type\":\"string\",\"description\":\"The supplier's VAT number, for example "
    "BG204123454.\"},"
    "\"iban\":{\"type\":\"string\",\"description\":\"The supplier's IBAN as printed; spaces are removed.\"},"
    "\"bic\":{\"type\":\"string\",\"description\":\"The supplier's bank BIC, 8 or 11 characters.\"},"
    "\"invoice_number\":{\"type\":\"string\",\"description\":\"The invoice number as printed, at most 32 bytes.\"},"
    "\"issue_date\":{\"type\":\"string\",\"description\":\"Date of issue, YYYY-MM-DD.\"},"
    "\"tax_event_date\":{\"type\":\"string\",\"description\":\"Date of the tax event, YYYY-MM-DD.\"},"
    "\"due_date\":{\"type\":\"string\",\"description\":\"Payment due date, YYYY-MM-DD, only when printed.\"},"
    "\"net\":{\"type\":\"number\",\"description\":\"Net amount (tax base), at most two decimals.\"},"
    "\"vat\":{\"type\":\"number\",\"description\":\"VAT amount, at most two decimals.\"},"
    "\"gross\":{\"type\":\"number\",\"description\":\"Total to pay, at most two decimals; negative for a credit "
    "note when printed so.\"},"
    "\"currency\":{\"type\":\"string\",\"enum\":[\"EUR\",\"BGN\",\"USD\",\"GBP\",\"CHF\",\"RON\",\"PLN\",\"CZK\","
    "\"HUF\",\"SEK\",\"DKK\",\"NOK\",\"TRY\"],\"description\":\"Currency of the amounts; the primary one when two "
    "are printed.\"},"
    "\"payment_method\":{\"type\":\"string\",\"enum\":[\"bank_transfer\",\"card\",\"cash\",\"other\"],"
    "\"description\":\"Payment method as printed.\"},"
    "\"document_kind\":{\"type\":\"string\",\"enum\":[\"invoice\",\"credit_note\",\"debit_note\",\"proforma\"],"
    "\"description\":\"Kind of document; default invoice.\"},"
    "\"paid_on_document\":{\"type\":\"boolean\",\"description\":\"true when the document itself says it was paid (a "
    "paid mark, an attached till receipt, or card payment at a terminal).\"}},"
    "\"required\":[\"invoice_id\"],\"additionalProperties\":false}";

static const char link_description[] =
    "Records how one invoice was paid when it was not paid through a payment request: give cash_entry_id, the cash "
    "ledger entry (cash taken out) that paid it (one entry may pay several invoices), or paid_elsewhere, a short "
    "note on how it was paid (for example by the owner's own card), at most 160 bytes. Payment requests link their "
    "invoices themselves. Refused when the invoice already has a live payment; unlink it first with "
    "unlink_invoice_payment. The change is immediate and lives only in this system; no money moves.";

static const char link_schema[] =
    "{\"type\":\"object\",\"properties\":{"
    "\"invoice_id\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":8192,\"description\":\"The invoice that was "
    "paid.\"},"
    "\"cash_entry_id\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":6144,\"description\":\"The cash ledger "
    "entry (cash taken out) that paid it.\"},"
    "\"paid_elsewhere\":{\"type\":\"string\",\"description\":\"How it was paid outside this system, at most 160 "
    "bytes.\"}},\"required\":[\"invoice_id\"],\"additionalProperties\":false}";

static const char unlink_description[] =
    "Removes the payment link of one invoice (a cash ledger entry, a paid-elsewhere note, or a payment request that "
    "was cancelled), so the invoice counts as unpaid again unless the document says it was paid. A link to a "
    "payment request that is still requested or already paid cannot be removed here; cancel the request in the "
    "bank tools. The change is immediate and lives only in this system; no money moves.";

static const char unlink_schema[] =
    "{\"type\":\"object\",\"properties\":{"
    "\"invoice_id\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":8192,\"description\":\"The invoice whose "
    "payment link is removed.\"}},\"required\":[\"invoice_id\"],\"additionalProperties\":false}";

static const char mark_description[] =
    "Marks one file of the invoice list as not an invoice (for example a delivery note, a statement, or a second "
    "scan of an invoice already listed), with a reason of at most 160 bytes. It then leaves the unpaid list and "
    "raises no notification; it stays in list_invoices with status all. Refused while the file has a payment link. "
    "To undo, give its fields with correct_invoice. The change is immediate and lives only in this system.";

static const char mark_schema[] =
    "{\"type\":\"object\",\"properties\":{"
    "\"invoice_id\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":8192,\"description\":\"The file's invoice "
    "id.\"},"
    "\"reason\":{\"type\":\"string\",\"description\":\"Why it is not an invoice, at most 160 bytes.\"}},"
    "\"required\":[\"invoice_id\",\"reason\"],\"additionalProperties\":false}";

const mcp_tool_t invtool_tools[INVTOOL_TOOLS] = {
    {{"submit_invoice_file", 19}, {"Submit an invoice file", 22}, {file_description, sizeof file_description - 1u},
     {file_schema, sizeof file_schema - 1u}, invtool_submit_invoice_file, MCP_TOOL_IDEMPOTENT},
    {{"list_invoice_files_to_read", 26}, {"List invoice files to read", 26},
     {waiting_description, sizeof waiting_description - 1u}, {waiting_schema, sizeof waiting_schema - 1u},
     invtool_list_invoice_files_to_read, MCP_TOOL_READ_ONLY},
    {{"submit_invoice_reading", 22}, {"Submit what was read from an invoice file", 41},
     {reading_description, sizeof reading_description - 1u}, {reading_schema, sizeof reading_schema - 1u},
     invtool_submit_invoice_reading, MCP_TOOL_IDEMPOTENT},
    {{"list_invoices", 13}, {"List invoices", 13}, {list_description, sizeof list_description - 1u},
     {list_schema, sizeof list_schema - 1u}, invtool_list_invoices, MCP_TOOL_READ_ONLY},
    {{"get_invoice", 11}, {"Get one invoice", 15}, {get_description, sizeof get_description - 1u},
     {get_schema, sizeof get_schema - 1u}, invtool_get_invoice, MCP_TOOL_READ_ONLY},
    {{"correct_invoice", 15}, {"Correct an invoice", 18}, {correct_description, sizeof correct_description - 1u},
     {correct_schema, sizeof correct_schema - 1u}, invtool_correct_invoice, 0},
    {{"link_invoice_payment", 20}, {"Link an invoice to its payment", 30},
     {link_description, sizeof link_description - 1u}, {link_schema, sizeof link_schema - 1u},
     invtool_link_invoice_payment, 0},
    {{"unlink_invoice_payment", 22}, {"Unlink an invoice from its payment", 34},
     {unlink_description, sizeof unlink_description - 1u}, {unlink_schema, sizeof unlink_schema - 1u},
     invtool_unlink_invoice_payment, MCP_TOOL_DESTRUCTIVE},
    {{"mark_not_an_invoice", 19}, {"Mark a file as not an invoice", 29},
     {mark_description, sizeof mark_description - 1u}, {mark_schema, sizeof mark_schema - 1u},
     invtool_mark_not_an_invoice, MCP_TOOL_DESTRUCTIVE},
};
