#include "systems/club/books/closetool/src/closetool_docs.h"

const char closetool_status_description[] =
    "Shows the month-end checklist of one month (default: the previous month): each step (statements, fiscal report"
    "s, invoices read, bank lines matched, cash, shifts, paper invoices scanned, undocumented expenses reviewed, pa"
    "ckage sent) with done, waived, open or not yet due, the first gaps with the ids to act on and the tool to use,"
    " the target day of each step, and whether the month can be closed now. A closed month also shows who closed it"
    " and whether its figures changed since. Reads only.";

const char closetool_status_schema[] =
    "{\"type\":\"object\",\"properties\":{\"month\":{\"type\":\"string\",\"minLength\":7,\"maxLength\":7,\"descript"
    "ion\":\"A month as YYYY-MM. Default: the previous month (devices: the last three months); required by export, "
    "close and reopen.\"}},\"additionalProperties\":false}";

const char closetool_confirm_description[] =
    "Records a person's word on one step of a month: confirm paper_invoices_scanned, undocumented_reviewed or packa"
    "ge_sent (the last only after closing); waive a computed step (statements, fiscal, invoices, bank_matched, cash"
    ", shifts) with a note of at most 48 bytes, for the whole step or, for statements and fiscal, one account or de"
    "vice (and for a device, one report kind); or withdraw an earlier confirmation or waiver (mark withdraw). Refus"
    "ed for a closed month except package_sent. The change is immediate and lives only in this system.";

const char closetool_confirm_schema[] =
    "{\"type\":\"object\",\"properties\":{\"month\":{\"type\":\"string\",\"minLength\":7,\"maxLength\":7,\"descript"
    "ion\":\"A month as YYYY-MM. Default: the previous month (devices: the last three months); required by export, "
    "close and reopen.\"},\"item\":{\"type\":\"string\",\"enum\":[\"statements\",\"fiscal\",\"invoices\",\"bank_mat"
    "ched\",\"cash\",\"shifts\",\"paper_invoices_scanned\",\"undocumented_reviewed\",\"package_sent\"],\"descriptio"
    "n\":\"The checklist step, as status names it.\"},\"mark\":{\"type\":\"string\",\"enum\":[\"confirm\",\"waive\""
    ",\"withdraw\"],\"description\":\"confirm (default; paper_invoices_scanned, undocumented_reviewed, package_sent"
    "), waive (a computed step) or withdraw.\"},\"account\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":20,"
    "\"description\":\"With item statements: waive for this account only (label or id from books accounts).\"},\"de"
    "vice\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":16,\"description\":\"A fiscal device's label or id, "
    "as devices shows them.\"},\"kind\":{\"type\":\"string\",\"enum\":[\"payments\",\"vat\"],\"description\":\"A fi"
    "scal report kind: payments (by payment type) or vat (by VAT group).\"},\"note\":{\"type\":\"string\",\"maxLeng"
    "th\":48,\"description\":\"Why the step is waived: 1 to 48 bytes, required to waive; optional to confirm.\"}},"
    "\"required\":[\"item\"],\"additionalProperties\":false}";

const char closetool_devices_description[] =
    "Lists the fiscal devices (cash registers) with their vendor, the register each serves (door, bar, other), whet"
    "her this system mirrors their receipts (pos, with the POS register number) or not (none), serial and fiscal me"
    "mory number, the days each was in use, and for the last three months which of its two monthly reports are held"
    " and from where (printed, or summed from its Z reports). Reads only.";

const char closetool_devices_schema[] =
    "{\"type\":\"object\",\"properties\":{\"month\":{\"type\":\"string\",\"minLength\":7,\"maxLength\":7,\"descript"
    "ion\":\"A month as YYYY-MM. Default: the previous month (devices: the last three months); required by export, "
    "close and reopen.\"}},\"additionalProperties\":false}";

const char closetool_set_device_description[] =
    "Adds a fiscal device or changes one: give label, vendor (datecs, daisy or other), register (door, bar or other"
    "), mirror (pos when its receipts reach this system through the POS, with pos_register; none otherwise), serial"
    ", fiscal_memory and from_date to add; give device and any of label, pos_register, from_date and to_date to cha"
    "nge. Serial, fiscal memory number, vendor, mirror and register cannot change: a replaced or moved device is ad"
    "ded as a new record from the first of a month, with to_date set on the old one. The change is immediate and li"
    "ves only in this system.";

const char closetool_set_device_schema[] =
    "{\"type\":\"object\",\"properties\":{\"device\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":16,\"descri"
    "ption\":\"A fiscal device's label or id, as devices shows them.\"},\"label\":{\"type\":\"string\",\"minLength"
    "\":1,\"maxLength\":16,\"description\":\"1 to 16 lower-case letters, digits or '-', starting with a letter; use"
    "d in file names of the package.\"},\"vendor\":{\"type\":\"string\",\"enum\":[\"datecs\",\"daisy\",\"other\"],"
    "\"description\":\"The maker; only when adding.\"},\"register\":{\"type\":\"string\",\"enum\":[\"door\",\"bar\""
    ",\"other\"],\"description\":\"The register the device serves; only when adding.\"},\"mirror\":{\"type\":\"stri"
    "ng\",\"enum\":[\"pos\",\"none\"],\"description\":\"pos when its receipts reach this system through the POS, no"
    "ne otherwise; only when adding.\"},\"pos_register\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":65535,\"de"
    "scription\":\"The POS register number; required with mirror pos.\"},\"serial\":{\"type\":\"string\",\"minLengt"
    "h\":1,\"maxLength\":16,\"description\":\"The device serial: letters and digits; only when adding.\"},\"fiscal_"
    "memory\":{\"type\":\"string\",\"maxLength\":16,\"description\":\"The fiscal memory number: letters and digits;"
    " only when adding.\"},\"from_date\":{\"type\":\"string\",\"minLength\":10,\"maxLength\":10,\"description\":\"Y"
    "YYY-MM-DD: the first day in use; required when adding.\"},\"to_date\":{\"type\":\"string\",\"maxLength\":10,\""
    "description\":\"YYYY-MM-DD: the last day in use; \\\"\\\" while in use.\"}},\"additionalProperties\":false}";

const char closetool_submit_report_description[] =
    "Records the figures of one monthly report of one fiscal device: kind payments (figures cash, card, other, tota"
    "l, storno) or vat (figures group_a, group_b, group_v, group_g, each group's rate as printed, and the total vat"
    "); source printed (a report the device printed: give file_id, the invoices file record of the scan, unless it "
    "was read from the device journal) or zsum (the sum of the month's daily Z reports of a device this system does"
    " not mirror, from the journal month summary); the first and last Z numbers and how many Z reports. The papers "
    "reader submits what it read with review naming the figures to check; a person submits with checked true after "
    "comparing with the paper, and the reader can then no longer overwrite them. The answer compares the figures wi"
    "th the receipts this system mirrors, or with the device's own Z sum. Refused for a closed month. The change is"
    " immediate.";

const char closetool_submit_report_schema[] =
    "{\"type\":\"object\",\"properties\":{\"device\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":16,\"descri"
    "ption\":\"A fiscal device's label or id, as devices shows them.\"},\"month\":{\"type\":\"string\",\"minLength"
    "\":7,\"maxLength\":7,\"description\":\"A month as YYYY-MM. Default: the previous month (devices: the last thre"
    "e months); required by export, close and reopen.\"},\"kind\":{\"type\":\"string\",\"enum\":[\"payments\",\"vat"
    "\"],\"description\":\"A fiscal report kind: payments (by payment type) or vat (by VAT group).\"},\"source\":{"
    "\"type\":\"string\",\"enum\":[\"printed\",\"zsum\"],\"description\":\"printed (default): a report the device p"
    "rinted; zsum: the sum of the month's Z reports.\"},\"currency\":{\"type\":\"string\",\"enum\":[\"EUR\",\"BGN\""
    "],\"description\":\"The currency printed; default EUR.\"},\"figures\":{\"type\":\"object\",\"description\":\"T"
    "he report's figures in the currency printed; missing ones are 0.\",\"properties\":{\"cash\":{\"type\":\"number"
    "\",\"minimum\":-100000000,\"maximum\":100000000,\"description\":\"payments: cash.\"},\"card\":{\"type\":\"numb"
    "er\",\"minimum\":-100000000,\"maximum\":100000000,\"description\":\"payments: card.\"},\"other\":{\"type\":\"n"
    "umber\",\"minimum\":-100000000,\"maximum\":100000000,\"description\":\"payments: other payment types.\"},\"tot"
    "al\":{\"type\":\"number\",\"minimum\":-100000000,\"maximum\":100000000,\"description\":\"payments: total.\"},"
    "\"storno\":{\"type\":\"number\",\"minimum\":-100000000,\"maximum\":100000000,\"description\":\"payments: storn"
    "o total.\"},\"group_a\":{\"type\":\"number\",\"minimum\":-100000000,\"maximum\":100000000,\"description\":\"va"
    "t: turnover of group A.\"},\"group_b\":{\"type\":\"number\",\"minimum\":-100000000,\"maximum\":100000000,\"des"
    "cription\":\"vat: turnover of group B.\"},\"group_v\":{\"type\":\"number\",\"minimum\":-100000000,\"maximum\":"
    "100000000,\"description\":\"vat: turnover of group V.\"},\"group_g\":{\"type\":\"number\",\"minimum\":-1000000"
    "00,\"maximum\":100000000,\"description\":\"vat: turnover of group G.\"},\"rate_a\":{\"type\":\"string\",\"maxL"
    "ength\":5,\"description\":\"Rate of group A as printed, percent with two decimals (20.00); vat only.\"},\"rate"
    "_b\":{\"type\":\"string\",\"maxLength\":5,\"description\":\"Rate of group B as printed, percent with two decim"
    "als (20.00); vat only.\"},\"rate_v\":{\"type\":\"string\",\"maxLength\":5,\"description\":\"Rate of group V as"
    " printed, percent with two decimals (20.00); vat only.\"},\"rate_g\":{\"type\":\"string\",\"maxLength\":5,\"de"
    "scription\":\"Rate of group G as printed, percent with two decimals (20.00); vat only.\"},\"vat\":{\"type\":\""
    "number\",\"minimum\":-100000000,\"maximum\":100000000,\"description\":\"vat: the VAT of all groups.\"}},\"addi"
    "tionalProperties\":false},\"other_groups\":{\"type\":\"boolean\",\"description\":\"vat: true when the report s"
    "hows turnover in groups Д to З.\"},\"first_z\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":4294967295,\"de"
    "scription\":\"The first Z number of the period; 0 when not printed.\"},\"last_z\":{\"type\":\"integer\",\"mini"
    "mum\":0,\"maximum\":4294967295,\"description\":\"The last Z number of the period; 0 when not printed.\"},\"z_c"
    "ount\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":255,\"description\":\"How many Z reports the period hol"
    "ds.\"},\"file_id\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":8192,\"description\":\"printed: the invoice"
    "s file record of the scan; omit when read from the journal.\"},\"review\":{\"type\":\"array\",\"maxItems\":5,"
    "\"items\":{\"type\":\"string\",\"enum\":[\"cash\",\"card\",\"other\",\"total\",\"storno\",\"group_a\",\"group_"
    "b\",\"group_v\",\"group_g\",\"vat\"]},\"description\":\"Figures the reader flags for a person to check.\"},\"c"
    "hecked\":{\"type\":\"boolean\",\"description\":\"true when a person compared the figures with the paper; defau"
    "lt false.\"}},\"required\":[\"device\",\"kind\"],\"additionalProperties\":false}";

const char closetool_fiscal_description[] =
    "For one month, per register (door, bar, other): the figures of each device's two reports as entered and where "
    "they came from; for devices whose receipts this system mirrors, the same figures computed from those receipts "
    "for the calendar month (fiscal days end at midnight, not at the end of the bar night) and the difference of ea"
    "ch; for devices it does not mirror, the sum of their Z reports, a printed report against it, and any gap in th"
    "e Z numbers; and the figures waiting for a person's check. The VAT split from receipts assumes the tip line is"
    " the only group A item. Reads only.";

const char closetool_fiscal_schema[] =
    "{\"type\":\"object\",\"properties\":{\"month\":{\"type\":\"string\",\"minLength\":7,\"maxLength\":7,\"descript"
    "ion\":\"A month as YYYY-MM. Default: the previous month (devices: the last three months); required by export, "
    "close and reopen.\"}},\"additionalProperties\":false}";

const char closetool_set_class_description[] =
    "Sets the expense class of a supplier, by EIK, for the profit and loss: stock, rent, utilities, security, servi"
    "ces, marketing, equipment, fees or other; none removes it. Applies to all its invoices, past and future, close"
    "d months included: their profit and loss and a package built again show the new class (the answer lists the cl"
    "osed months affected). The change is immediate and lives only in this system.";

const char closetool_set_class_schema[] =
    "{\"type\":\"object\",\"properties\":{\"eik\":{\"type\":\"string\",\"minLength\":9,\"maxLength\":13,\"descripti"
    "on\":\"The supplier's EIK: 9 or 13 digits.\"},\"class\":{\"type\":\"string\",\"enum\":[\"stock\",\"rent\",\"ut"
    "ilities\",\"security\",\"services\",\"marketing\",\"equipment\",\"fees\",\"other\",\"none\"],\"description\":"
    "\"The expense class; none removes it.\"}},\"required\":[\"eik\",\"class\"],\"additionalProperties\":false}";

const char closetool_pnl_description[] =
    "Computes the profit and loss of one month. view accounting (default) shows what the documents support: sales n"
    "et of VAT from the fiscal reports (or from the receipts where a report is missing, labelled so), tips apart, p"
    "urchases from invoices by supplier class (by tax event date; fee invoices apart), fees, salaries, contribution"
    "s and other taxes from explained bank and cash money, and the result; VAT paid or refunded is shown below the "
    "result, not in it. view real also subtracts the undocumented expenses (money explained as undocumented: shift "
    "pay, purchases without invoice, other) and shows shift pay owed by the shifts against shift pay paid. view bot"
    "h shows the two side by side. The month need not be closed; an open month's figures can change. Reads only; th"
    "e real view is never exported.";

const char closetool_pnl_schema[] =
    "{\"type\":\"object\",\"properties\":{\"month\":{\"type\":\"string\",\"minLength\":7,\"maxLength\":7,\"descript"
    "ion\":\"A month as YYYY-MM. Default: the previous month (devices: the last three months); required by export, "
    "close and reopen.\"},\"view\":{\"type\":\"string\",\"enum\":[\"accounting\",\"real\",\"both\"],\"description\""
    ":\"accounting (default), real or both side by side.\"}},\"additionalProperties\":false}";

const char closetool_export_description[] =
    "For the pack program: returns one part of the accountant's package of a closed month as CSV (UTF-8, ';' separa"
    "ted, decimal point, dates YYYY-MM-DD, one header row): manifest (text), files (which source files to copy and "
    "the name each gets), bank_lines, fiscal, purchases or cash. Long parts come in pages; call again with offset. "
    "Only documented records are exported: undocumented expenses and the real profit and loss never are; the cash p"
    "art ends with one line for the month's cash without documents as a net amount. Staff schedules and hours come "
    "from labour.export. Reads only.";

const char closetool_export_schema[] =
    "{\"type\":\"object\",\"properties\":{\"month\":{\"type\":\"string\",\"minLength\":7,\"maxLength\":7,\"descript"
    "ion\":\"A month as YYYY-MM. Default: the previous month (devices: the last three months); required by export, "
    "close and reopen.\"},\"part\":{\"type\":\"string\",\"enum\":[\"manifest\",\"files\",\"bank_lines\",\"fiscal\","
    "\"purchases\",\"cash\"],\"description\":\"The part to return.\"},\"offset\":{\"type\":\"integer\",\"minimum\":"
    "0,\"maximum\":65535,\"description\":\"Rows to skip; the last line of a cut answer gives it.\"}},\"required\":["
    "\"month\",\"part\"],\"additionalProperties\":false}";

const char closetool_close_description[] =
    "Closes a month once every step is done or waived and it is the 8th of the next month or later: stores the mont"
    "h's figures, after which bank statements, lines, matches and fiscal reports of that month are refused until it"
    " is reopened. Refused with the open steps listed when the month is not ready. Then build the package with the "
    "pack program. The change is immediate.";

const char closetool_close_schema[] =
    "{\"type\":\"object\",\"properties\":{\"month\":{\"type\":\"string\",\"minLength\":7,\"maxLength\":7,\"descript"
    "ion\":\"A month as YYYY-MM. Default: the previous month (devices: the last three months); required by export, "
    "close and reopen.\"}},\"required\":[\"month\"],\"additionalProperties\":false}";

const char closetool_reopen_description[] =
    "Reopens a closed month so that its books can be changed; give the reason (at most 56 bytes). The package alrea"
    "dy sent becomes out of date: close the month again and send the new package. The change is immediate.";

const char closetool_reopen_schema[] =
    "{\"type\":\"object\",\"properties\":{\"month\":{\"type\":\"string\",\"minLength\":7,\"maxLength\":7,\"descript"
    "ion\":\"A month as YYYY-MM. Default: the previous month (devices: the last three months); required by export, "
    "close and reopen.\"},\"reason\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":56,\"description\":\"Why it"
    " is reopened: 1 to 56 bytes without line breaks.\"}},\"required\":[\"month\",\"reason\"],\"additionalPropertie"
    "s\":false}";
