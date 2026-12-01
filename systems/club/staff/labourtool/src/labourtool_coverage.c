#include "systems/club/staff/labourtool/src/labourtool_coverage.h"

static const char *const coverage_names[] = {"date", "from_date", "to_date", "offset"};

typedef struct {
    int32_t date;
    int32_t from_day;
    int32_t to_day;
    labourtool_arg_t has_date;
    labourtool_arg_t has_from;
    labourtool_arg_t has_to;
    size_t offset;
} coverage_args_t;

static bool read_args(const json_value_t *args, coverage_args_t *out, core_buf_t *text) {
    if (!labourtool_args_known(args, coverage_names, sizeof coverage_names / sizeof coverage_names[0], text)) {
        return false;
    }
    out->has_date = labourtool_arg_day(args, "date", &out->date, text);
    if (out->has_date == LABOURTOOL_ARG_BAD) return false;
    out->has_from = labourtool_arg_day(args, "from_date", &out->from_day, text);
    if (out->has_from == LABOURTOOL_ARG_BAD) return false;
    out->has_to = labourtool_arg_day(args, "to_date", &out->to_day, text);
    if (out->has_to == LABOURTOOL_ARG_BAD) return false;
    return labourtool_arg_offset(args, &out->offset, text);
}

static bool combined_ok(const coverage_args_t *read, core_buf_t *text) {
    bool from = read->has_from == LABOURTOOL_ARG_GIVEN, to = read->has_to == LABOURTOOL_ARG_GIVEN;
    if (read->has_date == LABOURTOOL_ARG_GIVEN && (from || to)) {
        return labourtool_fail(text, "date: give either date or from_date and to_date.");
    }
    if (from && !to) return labourtool_fail(text, "to_date: required with from_date.");
    if (to && !from) return labourtool_fail(text, "from_date: required with to_date.");
    if (!from) return true;
    if (read->to_day < read->from_day) return labourtool_fail(text, "to_date: must not be before from_date.");
    if (read->to_day - read->from_day >= LABOURTOOL_COVERAGE_NIGHTS_MAX) {
        return labourtool_fail(text, "to_date: give at most 31 nights from from_date.");
    }
    return true;
}

static void put_amounts(core_buf_t *text, const contracts_coverage_t *coverage) {
    labourtool_takings_t bar = labourtool_takings(&coverage->registers[CONTRACTS_COVER_BAR]);
    labourtool_takings_t door = labourtool_takings(&coverage->registers[CONTRACTS_COVER_DOOR]);
    labourtool_put(text, "bar ");
    labourtool_put_cents(text, bar.cents);
    labourtool_put(text, " EUR in ");
    labourtool_put_count(text, bar.receipts, "receipt", "receipts");
    labourtool_put(text, ", door ");
    labourtool_put_cents(text, door.cents);
    labourtool_put(text, " EUR in ");
    labourtool_put_count(text, door.receipts, "receipt", "receipts");
}

static void put_night_head(core_buf_t *text, const contracts_coverage_t *coverage) {
    labourtool_put(text, "Night ");
    labourtool_put_date(text, coverage->night);
    labourtool_put(text, " (");
    labourtool_put_weekday(text, coverage->night);
    labourtool_put(text, "): ");
    if (!labourtool_has_receipts(coverage)) {
        labourtool_put_line(text, "no receipts.");
        return;
    }
    put_amounts(text, coverage);
    labourtool_put(text, ". ");
    if (labourtool_any_fails(coverage)) {
        labourtool_put(text, "Fails: ");
        labourtool_put_failures(text, coverage);
    } else {
        labourtool_put(text, labourtool_any_incomplete(coverage) ? "incomplete" : "ok");
    }
    labourtool_put_line(text, ".");
}

static bool one_night(labourtool_run_t *run, int32_t night, core_buf_t *text) {
    const contracts_coverage_t *coverage = &run->ctx->coverage;
    bool counted = labourtool_cover_night(run, night);
    put_night_head(text, coverage);
    if (!counted || !labourtool_has_receipts(coverage)) return true;
    labourtool_put_register_detail(text, run, CONTRACTS_COVER_BAR);
    labourtool_put_register_detail(text, run, CONTRACTS_COVER_DOOR);
    if (coverage->clock_change != 0) {
        labourtool_put_line(text,
                            "Hours are counted from 12:00; on this night an hour label is one off against the shift "
                            "times.");
    }
    return true;
}

bool labourtool_coverage(labourtool_run_t *run, const json_value_t *args, core_buf_t *text) {
    coverage_args_t read = {0, 0, 0, LABOURTOOL_ARG_ABSENT, LABOURTOOL_ARG_ABSENT, LABOURTOOL_ARG_ABSENT, 0};
    if (!read_args(args, &read, text) || !combined_ok(&read, text)) return false;
    if (read.has_date == LABOURTOOL_ARG_GIVEN) return one_night(run, read.date, text);
    if (read.has_from != LABOURTOOL_ARG_GIVEN) {
        read.from_day = run->tonight - LABOURTOOL_DEFAULT_NIGHTS;
        read.to_day = run->tonight - 1;
    }
    return labourtool_coverage_range(run, read.from_day, read.to_day, read.offset, text);
}
