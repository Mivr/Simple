#include "systems/money/invoices/catalog/invoices_catalog.h"

const declare_tool invoices_rows[INVOICES_TOOLS] = {
    {.name = "submit_invoice_file",
     .title = "Submit an invoice file",
     .description = "Records one file found in the invoices folder so that it can be read: its Drive file id, its path in the folder, its M"
                    "D5 checksum, size, MIME type and modified time. Files are kept once per checksum: a file whose content is already know"
                    "n adds nothing and the answer names the invoice id it has, so calling this again for the same file is safe. A new file"
                    " gets an invoice id and waits to be read (list_invoice_files_to_read, submit_invoice_reading). The change is immediate"
                    " and lives only in this system; nothing is read from Drive here.",
     .schema = "{\"type\":\"object\",\"properties\":{\"drive_file_id\":{\"type\":\"string\",\"description\":\"The Drive file id.\"},\""
               "path\":{\"type\":\"string\",\"description\":\"Path of the file inside the invoices folder, at most 255 bytes.\"},\"md5"
               "\":{\"type\":\"string\",\"description\":\"MD5 checksum of the content, 32 hexadecimal digits.\"},\"size_bytes\":{\"typ"
               "e\":\"integer\",\"minimum\":1,\"maximum\":4294967295,\"description\":\"Size in bytes.\"},\"mime_type\":{\"type\":\"str"
               "ing\",\"description\":\"MIME type, for example application/pdf.\"},\"modified_utc_s\":{\"type\":\"integer\",\"minimum"
               "\":0,\"maximum\":4102444799,\"description\":\"Modified time in Drive as Unix seconds; 0 or absent when not known.\"}},"
               "\"required\":[\"drive_file_id\",\"path\",\"md5\",\"size_bytes\",\"mime_type\"],\"additionalProperties\":false}",
     .annotations = DECLARE_IDEMPOTENT},
    {.name = "list_invoice_files_to_read",
     .title = "List invoice files to read",
     .description = "Lists the invoice files that are waiting to be read, oldest first, with each file's invoice id, MD5 checksum, MIME kin"
                    "d, size, Drive file id and path, so a reader can find the file and submit what it read with submit_invoice_reading. Gi"
                    "ve include_unreadable true to also list files a reader found unreadable and no person has corrected, to try them again"
                    ". A long answer stops after a whole line and its last line gives the offset that continues it. Reads only; changes not"
                    "hing.",
     .schema = "{\"type\":\"object\",\"properties\":{\"include_unreadable\":{\"type\":\"boolean\",\"description\":\"true to also list "
               "files found unreadable, to read them again.\"},\"offset\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":8192,\"descr"
               "iption\":\"Files to skip; the last line of a cut answer gives it.\"}},\"additionalProperties\":false}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "submit_invoice_reading",
     .title = "Submit what was read from an invoice file",
     .description = "Records what a reader read from one invoice file (invoice_id from list_invoice_files_to_read). outcome read gives the "
                    "fields as printed: supplier_name, supplier_eik, supplier_vat_number, iban, bic, invoice_number, issue_date, tax_event_"
                    "date, due_date (only when printed), net, vat, gross, currency, payment_method, document_kind and paid_on_document, eac"
                    "h optional; confidence, an object from those field names to 0..100 (a field without one counts as 0); needs_review, th"
                    "e names of the fields a person must check (shown to people until a person corrects them); and extractors, local or loc"
                    "al_and_claude (whether Claude was one of the extractors). reason is then an optional remark. outcome unreadable, not_a"
                    "n_invoice or skipped needs reason (at most 160 bytes) and no fields (extractors is still allowed). A file is read once"
                    ": a second, different reading is refused once it was read or found not to be an invoice, and any reading is refused on"
                    "ce a person corrected or marked it; unreadable and skipped files may be read again. Sending the same reading again cha"
                    "nges nothing. The change is immediate and lives only in this system.",
     .schema = "{\"type\":\"object\",\"properties\":{\"invoice_id\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":8192,\"description"
               "\":\"The invoice id from list_invoice_files_to_read.\"},\"outcome\":{\"type\":\"string\",\"enum\":[\"read\",\"unreadab"
               "le\",\"not_an_invoice\",\"skipped\"],\"description\":\"What reading the file gave.\"},\"reason\":{\"type\":\"string\","
               "\"description\":\"Why the file was not read, at most 160 bytes; with outcome read an optional remark.\"},\"supplier_na"
               "me\":{\"type\":\"string\",\"description\":\"The supplier's name as printed, at most 120 bytes.\"},\"supplier_eik\":{\""
               "type\":\"string\",\"description\":\"The supplier's EIK (Bulgarian company number), 9 or 13 digits.\"},\"supplier_vat_n"
               "umber\":{\"type\":\"string\",\"description\":\"The supplier's VAT number, for example BG204123454.\"},\"iban\":{\"type"
               "\":\"string\",\"description\":\"The supplier's IBAN as printed; spaces are removed.\"},\"bic\":{\"type\":\"string\",\""
               "description\":\"The supplier's bank BIC, 8 or 11 characters.\"},\"invoice_number\":{\"type\":\"string\",\"description"
               "\":\"The invoice number as printed, at most 32 bytes.\"},\"issue_date\":{\"type\":\"string\",\"description\":\"Date of"
               " issue, YYYY-MM-DD.\"},\"tax_event_date\":{\"type\":\"string\",\"description\":\"Date of the tax event, YYYY-MM-DD.\"}"
               ",\"due_date\":{\"type\":\"string\",\"description\":\"Payment due date, YYYY-MM-DD, only when printed.\"},\"net\":{\"ty"
               "pe\":\"number\",\"description\":\"Net amount (tax base), at most two decimals.\"},\"vat\":{\"type\":\"number\",\"descr"
               "iption\":\"VAT amount, at most two decimals.\"},\"gross\":{\"type\":\"number\",\"description\":\"Total to pay, at most"
               " two decimals; negative for a credit note when printed so.\"},\"currency\":{\"type\":\"string\",\"enum\":[\"EUR\",\"BG"
               "N\",\"USD\",\"GBP\",\"CHF\",\"RON\",\"PLN\",\"CZK\",\"HUF\",\"SEK\",\"DKK\",\"NOK\",\"TRY\"],\"description\":\"Currenc"
               "y of the amounts; the primary one when two are printed.\"},\"payment_method\":{\"type\":\"string\",\"enum\":[\"bank_tr"
               "ansfer\",\"card\",\"cash\",\"other\"],\"description\":\"Payment method as printed.\"},\"document_kind\":{\"type\":\"st"
               "ring\",\"enum\":[\"invoice\",\"credit_note\",\"debit_note\",\"proforma\"],\"description\":\"Kind of document; default "
               "invoice.\"},\"paid_on_document\":{\"type\":\"boolean\",\"description\":\"true when the document itself says it was pai"
               "d (a paid mark, an attached till receipt, or card payment at a terminal).\"},\"confidence\":{\"type\":\"object\",\"add"
               "itionalProperties\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":100},\"description\":\"Per reading field name, how"
               " sure the reader is, 0 to 100.\"},\"needs_review\":{\"type\":\"array\",\"items\":{\"type\":\"string\",\"enum\":[\"supp"
               "lier_name\",\"supplier_eik\",\"supplier_vat_number\",\"iban\",\"bic\",\"invoice_number\",\"issue_date\",\"tax_event_da"
               "te\",\"due_date\",\"net\",\"vat\",\"gross\",\"currency\",\"payment_method\",\"document_kind\",\"paid_on_document\"]},"
               "\"uniqueItems\":true,\"description\":\"Reading fields a person must check.\"},\"extractors\":{\"type\":\"string\",\"en"
               "um\":[\"local\",\"local_and_claude\"],\"default\":\"local\",\"description\":\"local, or local_and_claude when Claude w"
               "as one of the extractors.\"}},\"required\":[\"invoice_id\",\"outcome\"],\"additionalProperties\":false}",
     .annotations = DECLARE_IDEMPOTENT},
    {.name = "list_invoices",
     .title = "List invoices",
     .description = "Lists supplier invoices with what is needed to pay them: supplier, EIK, invoice number, date, gross amount, due date, "
                    "payment method, IBAN and whether and how it was paid (by bank through a payment request, in cash through a cash ledger"
                    " entry, elsewhere, or as printed on the document). status is unpaid (default: unpaid and payment requested, with total"
                    "s to pay per supplier and IBAN), paid, problems (unreadable files and readings to check) or all (every file, also thos"
                    "e that are not invoices). Optionally give from_date and to_date (YYYY-MM-DD, the invoice date; a file not read yet cou"
                    "nts by the day it was found) and supplier (the EIK, or part of the name). Euro totals convert BGN at the fixed rate 1."
                    "95583. A long answer stops after a whole line and its last line gives the offset that continues it. Reads only; change"
                    "s nothing.",
     .schema = "{\"type\":\"object\",\"properties\":{\"status\":{\"type\":\"string\",\"enum\":[\"unpaid\",\"paid\",\"all\",\"problems"
               "\"],\"description\":\"unpaid (default), paid, all or problems.\"},\"from_date\":{\"type\":\"string\",\"description\":"
               "\"First invoice date, YYYY-MM-DD.\"},\"to_date\":{\"type\":\"string\",\"description\":\"Last invoice date, YYYY-MM-DD."
               "\"},\"supplier\":{\"type\":\"string\",\"description\":\"The supplier's EIK, or part of its name, at most 120 bytes.\"}"
               ",\"offset\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":8192,\"description\":\"Invoices to skip; the last line of "
               "a cut answer gives it.\"}},\"additionalProperties\":false}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "get_invoice",
     .title = "Get one invoice",
     .description = "Shows one invoice file with everything known about it: the file (path, Drive link, size, checksum, times), its state, "
                    "every field read with its confidence, which fields the reader asks a person to check, which a person corrected, which "
                    "extractors read it (local models, or local models and Claude), the payment (request, cash ledger entry, elsewhere or a"
                    "s printed) and, for an unpaid invoice paid in cash, cash ledger entries of the same amount that may be its payment. Gi"
                    "ve invoice_id, or md5 (the file's checksum). Reads only; changes nothing.",
     .schema = "{\"type\":\"object\",\"properties\":{\"invoice_id\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":8192,\"description"
               "\":\"The invoice id.\"},\"md5\":{\"type\":\"string\",\"description\":\"The file's MD5 checksum, 32 hexadecimal digits."
               "\"}},\"additionalProperties\":false}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "correct_invoice",
     .title = "Correct an invoice",
     .description = "Corrects fields of one invoice as a person read them; a corrected field always wins over what the reader read and is n"
                    "o longer flagged to check. Give invoice_id and any of supplier_name, supplier_eik, supplier_vat_number, iban, bic, inv"
                    "oice_number, issue_date, tax_event_date, due_date, net, vat, gross, currency, payment_method, document_kind and paid_o"
                    "n_document; \"\" clears a text or date and 0 clears an amount. Correcting a file that was not read, or was marked not "
                    "an invoice, makes it an invoice read by you. While the invoice is in a payment request that is requested or paid, its "
                    "supplier EIK, IBAN, gross, currency and kind cannot change. The change is immediate and lives only in this system.",
     .schema = "{\"type\":\"object\",\"properties\":{\"invoice_id\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":8192,\"description"
               "\":\"The invoice to correct.\"},\"supplier_name\":{\"type\":\"string\",\"description\":\"The supplier's name as printe"
               "d, at most 120 bytes.\"},\"supplier_eik\":{\"type\":\"string\",\"description\":\"The supplier's EIK (Bulgarian company"
               " number), 9 or 13 digits.\"},\"supplier_vat_number\":{\"type\":\"string\",\"description\":\"The supplier's VAT number,"
               " for example BG204123454.\"},\"iban\":{\"type\":\"string\",\"description\":\"The supplier's IBAN as printed; spaces ar"
               "e removed.\"},\"bic\":{\"type\":\"string\",\"description\":\"The supplier's bank BIC, 8 or 11 characters.\"},\"invoice"
               "_number\":{\"type\":\"string\",\"description\":\"The invoice number as printed, at most 32 bytes.\"},\"issue_date\":{"
               "\"type\":\"string\",\"description\":\"Date of issue, YYYY-MM-DD.\"},\"tax_event_date\":{\"type\":\"string\",\"descript"
               "ion\":\"Date of the tax event, YYYY-MM-DD.\"},\"due_date\":{\"type\":\"string\",\"description\":\"Payment due date, YY"
               "YY-MM-DD, only when printed.\"},\"net\":{\"type\":\"number\",\"description\":\"Net amount (tax base), at most two deci"
               "mals.\"},\"vat\":{\"type\":\"number\",\"description\":\"VAT amount, at most two decimals.\"},\"gross\":{\"type\":\"num"
               "ber\",\"description\":\"Total to pay, at most two decimals; negative for a credit note when printed so.\"},\"currency"
               "\":{\"type\":\"string\",\"enum\":[\"EUR\",\"BGN\",\"USD\",\"GBP\",\"CHF\",\"RON\",\"PLN\",\"CZK\",\"HUF\",\"SEK\",\"DK"
               "K\",\"NOK\",\"TRY\"],\"description\":\"Currency of the amounts; the primary one when two are printed.\"},\"payment_met"
               "hod\":{\"type\":\"string\",\"enum\":[\"bank_transfer\",\"card\",\"cash\",\"other\"],\"description\":\"Payment method a"
               "s printed.\"},\"document_kind\":{\"type\":\"string\",\"enum\":[\"invoice\",\"credit_note\",\"debit_note\",\"proforma\""
               "],\"description\":\"Kind of document; default invoice.\"},\"paid_on_document\":{\"type\":\"boolean\",\"description\":"
               "\"true when the document itself says it was paid (a paid mark, an attached till receipt, or card payment at a terminal"
               ").\"}},\"required\":[\"invoice_id\"],\"additionalProperties\":false}",
     .annotations = 0},
    {.name = "link_invoice_payment",
     .title = "Link an invoice to its payment",
     .description = "Records how one invoice was paid when it was not paid through a payment request: give cash_entry_id, the cash ledger e"
                    "ntry (cash taken out) that paid it (one entry may pay several invoices), or paid_elsewhere, a short note on how it was"
                    " paid (for example by the owner's own card), at most 160 bytes. Payment requests link their invoices themselves. Refus"
                    "ed when the invoice already has a live payment; unlink it first with unlink_invoice_payment. The change is immediate a"
                    "nd lives only in this system; no money moves.",
     .schema = "{\"type\":\"object\",\"properties\":{\"invoice_id\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":8192,\"description"
               "\":\"The invoice that was paid.\"},\"cash_entry_id\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":6144,\"descriptio"
               "n\":\"The cash ledger entry (cash taken out) that paid it.\"},\"paid_elsewhere\":{\"type\":\"string\",\"description\":"
               "\"How it was paid outside this system, at most 160 bytes.\"}},\"required\":[\"invoice_id\"],\"additionalProperties\":f"
               "alse}",
     .annotations = 0},
    {.name = "unlink_invoice_payment",
     .title = "Unlink an invoice from its payment",
     .description = "Removes the payment link of one invoice (a cash ledger entry, a paid-elsewhere note, or a payment request that was can"
                    "celled), so the invoice counts as unpaid again unless the document says it was paid. A link to a payment request that "
                    "is still requested or already paid cannot be removed here; cancel the request in the bank tools. The change is immedia"
                    "te and lives only in this system; no money moves.",
     .schema = "{\"type\":\"object\",\"properties\":{\"invoice_id\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":8192,\"description"
               "\":\"The invoice whose payment link is removed.\"}},\"required\":[\"invoice_id\"],\"additionalProperties\":false}",
     .annotations = DECLARE_DESTRUCTIVE},
    {.name = "mark_not_an_invoice",
     .title = "Mark a file as not an invoice",
     .description = "Marks one file of the invoice list as not an invoice (for example a delivery note, a statement, or a second scan of an"
                    " invoice already listed), with a reason of at most 160 bytes. It then leaves the unpaid list and raises no notificatio"
                    "n; it stays in list_invoices with status all. Refused while the file has a payment link. To undo, give its fields with"
                    " correct_invoice. The change is immediate and lives only in this system.",
     .schema = "{\"type\":\"object\",\"properties\":{\"invoice_id\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":8192,\"description"
               "\":\"The file's invoice id.\"},\"reason\":{\"type\":\"string\",\"description\":\"Why it is not an invoice, at most 160"
               " bytes.\"}},\"required\":[\"invoice_id\",\"reason\"],\"additionalProperties\":false}",
     .annotations = DECLARE_DESTRUCTIVE},
};

const declare_table invoices_table = {
    .tools = invoices_rows,
    .tool_count = INVOICES_TOOLS,
};
