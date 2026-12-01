#include "systems/club/books/closetool/src/closetool_export.h"

enum { PART_MANIFEST = 0, PART_FILES = 1, PART_BANK = 2, PART_FISCAL = 3, PART_PURCHASES = 4, PART_CASH = 5 };

static const char *const export_args[] = {"month", "part", "offset"};
static const char *const part_words[] = {"manifest", "files", "bank_lines", "fiscal", "purchases", "cash"};
static const closetool_part_t parts[] = {NULL,
                                          closetool_export_files,
                                          closetool_export_bank,
                                          closetool_export_fiscal,
                                          closetool_export_purchases,
                                          closetool_export_cash};

static bool read_export(closetool_run_t *run, const json_value_t *args, int32_t *month, uint8_t *part, size_t *offset,
                        core_buf_t *text) {
    closetool_arg_t given;
    if (!closetool_args_known(args, export_args, sizeof export_args / sizeof export_args[0], text)) return false;
    if (!closetool_month_needed(run, args, true, month, text)) return false;
    given = closetool_arg_word(args, "part", part_words, sizeof part_words / sizeof part_words[0], part);
    if (given == CLOSETOOL_ARG_BAD) {
        return closetool_fail(text, "part: give manifest, files, bank_lines, fiscal, purchases or cash.");
    }
    if (given == CLOSETOOL_ARG_ABSENT) return closetool_required("part", text);
    return closetool_arg_offset(args, offset, text);
}

bool closetool_export(closetool_run_t *run, const json_value_t *args, core_buf_t *text) {
    closetool_csv_t csv;
    int32_t month = 0;
    uint8_t part = 0;
    size_t offset = 0;
    if (!read_export(run, args, &month, &part, &offset, text)) return false;
    if (!monthend_month_closed(run->months, month)) {
        closetool_put(text, "Refused: ");
        closetool_put_month(text, month);
        return closetool_fail(text, " is not closed; close it first.");
    }
    if (part == PART_MANIFEST) {
        closetool_export_manifest(run, month, text);
        return true;
    }
    closetool_csv_start(&csv, text, offset);
    parts[part](run, month, &csv);
    closetool_page_finish(&csv.page);
    return true;
}
