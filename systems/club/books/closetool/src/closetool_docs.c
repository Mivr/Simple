#include "systems/club/books/closetool/src/closetool_docs.h"

const char closetool_status_description[] =
    "Shows the month-end checklist of one month (default: the previous month): each step (statements, fiscal report"
    "s, invoices read, bank lines matched, cash, shifts, paper invoices scanned, undocumented expenses reviewed, pa"
    "ckage sent) with done, waived, open or not yet due, the first gaps with the ids to act on and the tool to use,"
    " the target day of each step, and whether the month can be closed now. A closed month also shows who closed it"
    " and whether its figures changed since. Reads only.";

const char closetool_status_schema[] =
    "{\"type\":\"object\",\"properties\":{\"month\":{\"type\":\"string\",\"minLength\":7,\"maxLength\":7,\"description"
    "\":\"YYYY-MM. Default: previous month (devices: last three).\"}},\"additionalProperties\":false}";

const char closetool_confirm_description[] =
    "Records a person's word on one step of a month: confirm paper_invoices_scanned, undocumented_reviewed or packa"
    "ge_sent (the last only after closing); waive a computed step (statements, fiscal, invoices, bank_matched, cash"
    ", shifts) with a note of at most 48 bytes, for the whole step or, for statements and fiscal, one account or de"
    "vice (and for a device, one report kind); or withdraw an earlier confirmation or waiver (mark withdraw). Refus"
    "ed for a closed month except package_sent. The change is immediate and lives only in this system.";

const char closetool_confirm_schema[] =
    "{\"type\":\"object\",\"properties\":{\"month\":{\"type\":\"string\",\"minLength\":7,\"maxLength\":7,\"description"
    "\":\"YYYY-MM. Default: previous month (devices: last three).\"},\"item\":{\"type\":\"string\",\"enum\":[\"statemen"
    "ts\",\"fiscal\",\"invoices\",\"bank_matched\",\"cash\",\"shifts\",\"paper_invoices_scanned\",\"undocumented_review"
    "ed\",\"package_sent\"]},\"mark\":{\"type\":\"string\",\"enum\":[\"confirm\",\"waive\",\"withdraw\"],\"description"
    "\":\"Default confirm (manual steps); waive a computed step.\"},\"account\":{\"type\":\"string\",\"minLength\":1,\""
    "maxLength\":20,\"description\":\"With item statements: one account from books"
    " accounts.\"},\"device\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":16,\"description\":\"Label or id from"
    " devices.\"},\"kind\":{\"type\":\"string\",\"enum\":[\"payments\",\"vat\"],\"description\":\"payments by payment"
    " type, vat by VAT group.\"},\"note\":{\"type\":\"string\",\"maxLength\":48,\"description\":\"Required to"
    " waive.\"}},\"required\":[\"item\"],\"additionalProperties\":false}";

const char closetool_devices_description[] =
    "Lists the fiscal devices (cash registers) with their vendor, the register each serves (door, bar, other), whet"
    "her this system mirrors their receipts (pos, with the POS register number) or not (none), serial and fiscal me"
    "mory number, the days each was in use, and for the last three months which of its two monthly reports are held"
    " and from where (printed, or summed from its Z reports). Reads only.";

const char closetool_devices_schema[] =
    "{\"type\":\"object\",\"properties\":{\"month\":{\"type\":\"string\",\"minLength\":7,\"maxLength\":7,\"description"
    "\":\"YYYY-MM. Default: previous month (devices: last three).\"}},\"additionalProperties\":false}";

const char closetool_set_device_description[] =
    "Adds a fiscal device or changes one: give label, vendor (datecs, daisy or other), register (door, bar or other"
    "), mirror (pos when its receipts reach this system through the POS, with pos_register; none otherwise), serial"
    ", fiscal_memory and from_date to add; give device and any of label, pos_register, from_date and to_date to cha"
    "nge. Serial, fiscal memory number, vendor, mirror and register cannot change: a replaced or moved device is ad"
    "ded as a new record from the first of a month, with to_date set on the old one. The change is immediate and li"
    "ves only in this system.";

const char closetool_set_device_schema[] =
    "{\"type\":\"object\",\"properties\":{\"device\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":16,\"descriptio"
    "n\":\"Label or id from devices.\"},\"label\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":16,\"description\""
    ":\"a-z, 0-9 or '-', starting with a letter; used in package file names.\"},\"vendor\":{\"type\":\"string\",\"enum"
    "\":[\"datecs\",\"daisy\",\"other\"],\"description\":\"Only when adding.\"},\"register\":{\"type\":\"string\",\"enu"
    "m\":[\"door\",\"bar\",\"other\"],\"description\":\"Only when adding.\"},\"mirror\":{\"type\":\"string\",\"enum\":["
    "\"pos\",\"none\"],\"description\":\"pos if its receipts come through the POS; only when"
    " adding.\"},\"pos_register\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":65535,\"description\":\"Required"
    " with mirror pos.\"},\"serial\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":16,\"description\":\"Letters"
    " and digits; only when adding.\"},\"fiscal_memory\":{\"type\":\"string\",\"maxLength\":16,\"description\":\"Letter"
    "s and digits; only when adding.\"},\"from_date\":{\"type\":\"string\",\"minLength\":10,\"maxLength\":10,\"descript"
    "ion\":\"YYYY-MM-DD: first day in use; required when adding.\"},\"to_date\":{\"type\":\"string\",\"maxLength\":10,"
    "\"description\":\"YYYY-MM-DD: last day in use; \\\"\\\" while in use.\"}},\"additionalProperties\":false}";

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
    "{\"type\":\"object\",\"properties\":{\"device\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":16,\"descriptio"
    "n\":\"Label or id from devices.\"},\"month\":{\"type\":\"string\",\"minLength\":7,\"maxLength\":7,\"description\":"
    "\"YYYY-MM. Default: previous month (devices: last three).\"},\"kind\":{\"type\":\"string\",\"enum\":[\"payments\","
    "\"vat\"],\"description\":\"payments by payment type, vat by VAT group.\"},\"source\":{\"type\":\"string\",\"enum\""
    ":[\"printed\",\"zsum\"],\"description\":\"Default printed; zsum: the month's Z reports"
    " summed.\"},\"currency\":{\"type\":\"string\",\"enum\":[\"EUR\",\"BGN\"],\"description\":\"Default"
    " EUR.\"},\"figures\":{\"type\":\"object\",\"description\":\"In the currency printed; missing ones are 0."
    " payments: cash, card, other, total, storno. vat: group_*, rate_* (percent as printed) and vat (all"
    " groups).\",\"properties\":{\"cash\":{\"type\":\"number\",\"minimum\":-100000000,\"maximum\":100000000},\"card\":{"
    "\"type\":\"number\",\"minimum\":-100000000,\"maximum\":100000000},\"other\":{\"type\":\"number\",\"minimum\":-1000"
    "00000,\"maximum\":100000000},\"total\":{\"type\":\"number\",\"minimum\":-100000000,\"maximum\":100000000},\"storno"
    "\":{\"type\":\"number\",\"minimum\":-100000000,\"maximum\":100000000},\"group_a\":{\"type\":\"number\",\"minimum\""
    ":-100000000,\"maximum\":100000000},\"group_b\":{\"type\":\"number\",\"minimum\":-100000000,\"maximum\":100000000},"
    "\"group_v\":{\"type\":\"number\",\"minimum\":-100000000,\"maximum\":100000000},\"group_g\":{\"type\":\"number\",\""
    "minimum\":-100000000,\"maximum\":100000000},\"rate_a\":{\"type\":\"string\",\"maxLength\":5},\"rate_b\":{\"type\":"
    "\"string\",\"maxLength\":5},\"rate_v\":{\"type\":\"string\",\"maxLength\":5},\"rate_g\":{\"type\":\"string\",\"max"
    "Length\":5},\"vat\":{\"type\":\"number\",\"minimum\":-100000000,\"maximum\":100000000}},\"additionalProperties\":f"
    "alse},\"other_groups\":{\"type\":\"boolean\",\"description\":\"vat: turnover in groups Д to"
    " З.\"},\"first_z\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":4294967295,\"description\":\"0 when not"
    " printed.\"},\"last_z\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":4294967295,\"description\":\"0 when not"
    " printed.\"},\"z_count\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":255},\"file_id\":{\"type\":\"integer\",\""
    "minimum\":1,\"maximum\":8192,\"description\":\"printed: the scan in invoices"
    " files.\"},\"review\":{\"type\":\"array\",\"maxItems\":5,\"items\":{\"type\":\"string\",\"enum\":[\"cash\",\"card"
    "\",\"other\",\"total\",\"storno\",\"group_a\",\"group_b\",\"group_v\",\"group_g\",\"vat\"]},\"description\":\"Figu"
    "res for a person to check.\"},\"checked\":{\"type\":\"boolean\",\"description\":\"A person compared them with the"
    " paper.\"}},\"required\":[\"device\",\"kind\"],\"additionalProperties\":false}";

const char closetool_fiscal_description[] =
    "For one month, per register (door, bar, other): the figures of each device's two reports as entered and where "
    "they came from; for devices whose receipts this system mirrors, the same figures computed from those receipts "
    "for the calendar month (fiscal days end at midnight, not at the end of the bar night) and the difference of ea"
    "ch; for devices it does not mirror, the sum of their Z reports, a printed report against it, and any gap in th"
    "e Z numbers; and the figures waiting for a person's check. The VAT split from receipts assumes the tip line is"
    " the only group A item. Reads only.";

const char closetool_fiscal_schema[] =
    "{\"type\":\"object\",\"properties\":{\"month\":{\"type\":\"string\",\"minLength\":7,\"maxLength\":7,\"description"
    "\":\"YYYY-MM. Default: previous month (devices: last three).\"}},\"additionalProperties\":false}";

const char closetool_set_class_description[] =
    "Sets the expense class of a supplier, by EIK, for the profit and loss: stock, rent, utilities, security, servi"
    "ces, marketing, equipment, fees or other; none removes it. Applies to all its invoices, past and future, close"
    "d months included: their profit and loss and a package built again show the new class (the answer lists the cl"
    "osed months affected). The change is immediate and lives only in this system.";

const char closetool_set_class_schema[] =
    "{\"type\":\"object\",\"properties\":{\"eik\":{\"type\":\"string\",\"minLength\":9,\"maxLength\":13,\"description\""
    ":\"9 or 13 digits.\"},\"class\":{\"type\":\"string\",\"enum\":[\"stock\",\"rent\",\"utilities\",\"security\",\"ser"
    "vices\",\"marketing\",\"equipment\",\"fees\",\"other\",\"none\"],\"description\":\"none removes"
    " it.\"}},\"required\":[\"eik\",\"class\"],\"additionalProperties\":false}";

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
    "{\"type\":\"object\",\"properties\":{\"month\":{\"type\":\"string\",\"minLength\":7,\"maxLength\":7,\"description"
    "\":\"YYYY-MM. Default: previous month (devices: last three).\"},\"view\":{\"type\":\"string\",\"enum\":[\"accounti"
    "ng\",\"real\",\"both\"],\"description\":\"Default accounting.\"}},\"additionalProperties\":false}";

const char closetool_export_description[] =
    "For the pack program: returns one part of the accountant's package of a closed month as CSV (UTF-8, ';' separa"
    "ted, decimal point, dates YYYY-MM-DD, one header row): manifest (text), files (which source files to copy and "
    "the name each gets), bank_lines, fiscal, purchases or cash. Long parts come in pages; call again with offset. "
    "Only documented records are exported: undocumented expenses and the real profit and loss never are; the cash p"
    "art ends with one line for the month's cash without documents as a net amount. Staff schedules and hours come "
    "from labour.export. Reads only.";

const char closetool_export_schema[] =
    "{\"type\":\"object\",\"properties\":{\"month\":{\"type\":\"string\",\"minLength\":7,\"maxLength\":7,\"description"
    "\":\"YYYY-MM. Default: previous month (devices: last three).\"},\"part\":{\"type\":\"string\",\"enum\":[\"manifest"
    "\",\"files\",\"bank_lines\",\"fiscal\",\"purchases\",\"cash\"]},\"offset\":{\"type\":\"integer\",\"minimum\":0,\"m"
    "aximum\":65535,\"description\":\"From a cut answer's last line.\"}},\"required\":[\"month\",\"part\"],\"additional"
    "Properties\":false}";

const char closetool_close_description[] =
    "Closes a month once every step is done or waived and it is the 8th of the next month or later: stores the mont"
    "h's figures, after which bank statements, lines, matches and fiscal reports of that month are refused until it"
    " is reopened. Refused with the open steps listed when the month is not ready. Then build the package with the "
    "pack program. The change is immediate.";

const char closetool_close_schema[] =
    "{\"type\":\"object\",\"properties\":{\"month\":{\"type\":\"string\",\"minLength\":7,\"maxLength\":7,\"description"
    "\":\"YYYY-MM. Default: previous month (devices: last three).\"}},\"required\":[\"month\"],\"additionalProperties\""
    ":false}";

const char closetool_reopen_description[] =
    "Reopens a closed month so that its books can be changed; give the reason (at most 56 bytes). The package alrea"
    "dy sent becomes out of date: close the month again and send the new package. The change is immediate.";

const char closetool_reopen_schema[] =
    "{\"type\":\"object\",\"properties\":{\"month\":{\"type\":\"string\",\"minLength\":7,\"maxLength\":7,\"description"
    "\":\"YYYY-MM. Default: previous month (devices: last three).\"},\"reason\":{\"type\":\"string\",\"minLength\":1,\""
    "maxLength\":56,\"description\":\"No line breaks.\"}},\"required\":[\"month\",\"reason\"],\"additionalProperties\":"
    "false}";
