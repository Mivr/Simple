#include "systems/club/books/closetool/src/closetool_internal.h"

enum { BITS_IN_REVIEW = 8 };

static const char *const vendors[] = {"other", "datecs", "daisy", "other"};
static const char *const registers[] = {"other", "door", "bar", "other"};
static const char *const register_titles[] = {"Other", "Door", "Bar", "Other"};
static const char *const payment_figures[FISCAL_AMOUNTS] = {"cash", "card", "other", "total", "storno"};
static const char *const vat_figures[FISCAL_AMOUNTS] = {"group_a", "group_b", "group_v", "group_g", "vat"};

const char *closetool_vendor_word(uint8_t vendor) {
    return vendor < sizeof vendors / sizeof vendors[0] ? vendors[vendor] : "other";
}

const char *closetool_register_word(uint8_t register_kind) {
    return register_kind < sizeof registers / sizeof registers[0] ? registers[register_kind] : "other";
}

const char *closetool_register_title(uint8_t register_kind) {
    return register_kind < sizeof register_titles / sizeof register_titles[0] ? register_titles[register_kind]
                                                                              : "Other";
}

const char *closetool_kind_word(uint8_t kind) {
    return kind == FISCAL_REPORT_VAT ? "vat" : "payments";
}

const char *closetool_source_word(uint8_t source) {
    return source == FISCAL_SOURCE_ZSUM ? "Z sum" : "printed";
}

const char *closetool_figure_word(uint8_t kind, uint8_t index) {
    if (index >= FISCAL_AMOUNTS) return "figure";
    return kind == FISCAL_REPORT_VAT ? vat_figures[index] : payment_figures[index];
}

static void put_text_field(core_buf_t *text, const char *bytes, uint8_t length, size_t cap) {
    core_buf_put(text, bytes, length < cap ? length : cap);
}

static void put_mirror(core_buf_t *text, const fiscal_device_t *record) {
    if (record->mirror != FISCAL_MIRROR_POS) {
        closetool_put(text, "not mirrored");
        return;
    }
    closetool_put(text, "pos ");
    core_buf_put_u64(text, record->pos_register);
}

static void put_memory(core_buf_t *text, const fiscal_device_t *record) {
    if (record->memory_len == 0) {
        closetool_put(text, "none");
        return;
    }
    put_text_field(text, record->memory, record->memory_len, sizeof record->memory);
}

void closetool_put_device_line(core_buf_t *text, const closetool_run_t *run, uint8_t device) {
    const fiscal_device_t *record = fiscal_device(run->fiscal, device);
    if (record == NULL) return;
    closetool_put(text, "Device ");
    core_buf_put_u64(text, device);
    core_buf_put_char(text, ' ');
    closetool_put_device_label(text, run, device);
    closetool_put(text, " | ");
    closetool_put(text, closetool_vendor_word(record->vendor));
    closetool_put(text, " | ");
    closetool_put(text, closetool_register_word(record->register_kind));
    closetool_put(text, " | ");
    put_mirror(text, record);
    closetool_put(text, " | serial ");
    put_text_field(text, record->serial, record->serial_len, sizeof record->serial);
    closetool_put(text, " | memory ");
    put_memory(text, record);
    closetool_put(text, " | in use ");
    closetool_put_date(text, record->from_day);
    closetool_put(text, " to ");
    if (record->to_day == 0) {
        closetool_put(text, "now");
    } else {
        closetool_put_date(text, record->to_day);
    }
}

static unsigned review_count(uint8_t review) {
    unsigned count = 0, bit;
    for (bit = 0; bit < BITS_IN_REVIEW; bit++) count += (review >> bit) & 1u;
    return count;
}

static void put_printed(core_buf_t *text, const fiscal_report_t *report) {
    bool checked = (report->flags & FISCAL_FLAG_CHECKED) != 0;
    closetool_put(text, "printed (");
    if (report->file == 0) {
        closetool_put(text, "journal");
    } else {
        closetool_put(text, "file ");
        core_buf_put_u64(text, report->file);
    }
    if (checked) closetool_put(text, ", checked");
    if (!checked && report->review != 0) {
        closetool_put(text, ", ");
        closetool_put_count(text, review_count(report->review), "figure to check", "figures to check");
    }
    core_buf_put_char(text, ')');
}

static void put_zsum(core_buf_t *text, const fiscal_report_t *report) {
    if (report->z_count == 0) {
        closetool_put(text, "Z sum, no Z reports");
        return;
    }
    closetool_put(text, "Z sum Z ");
    core_buf_put_u64(text, report->first_z);
    core_buf_put_char(text, '-');
    core_buf_put_u64(text, report->last_z);
    closetool_put(text, " (");
    core_buf_put_u64(text, report->z_count);
    core_buf_put_char(text, ')');
}

static bool put_source(core_buf_t *text, const closetool_run_t *run, uint8_t device, uint8_t kind, int32_t month,
                       uint8_t source, bool joined) {
    static const uint16_t currencies[] = {CLOSETOOL_EUR, CLOSETOOL_BGN};
    size_t index;
    for (index = 0; index < sizeof currencies / sizeof currencies[0]; index++) {
        const fiscal_report_t *report = fiscal_report(run->fiscal, device, kind, month, currencies[index], source);
        if (report == NULL) continue;
        if (joined) closetool_put(text, " and ");
        joined = true;
        if (source == FISCAL_SOURCE_PRINTED) put_printed(text, report);
        if (source == FISCAL_SOURCE_ZSUM) put_zsum(text, report);
        if (report->currency == CLOSETOOL_BGN) closetool_put(text, " in BGN");
    }
    return joined;
}

bool closetool_live_waiver(const closetool_run_t *run, int32_t month, uint8_t item, uint8_t subject, uint8_t report) {
    const monthend_mark_t *mark = monthend_mark(run->months, month, item, subject, report);
    return mark != NULL && mark->action == MONTHEND_WAIVE;
}

static bool kind_waived(const closetool_run_t *run, uint8_t device, uint8_t kind, int32_t month) {
    return closetool_live_waiver(run, month, MONTHEND_ITEM_FISCAL, 0, MONTHEND_REPORT_BOTH) ||
           closetool_live_waiver(run, month, MONTHEND_ITEM_FISCAL, device, MONTHEND_REPORT_BOTH) ||
           closetool_live_waiver(run, month, MONTHEND_ITEM_FISCAL, device, kind);
}

void closetool_put_held(core_buf_t *text, const closetool_run_t *run, uint8_t device, uint8_t kind, int32_t month) {
    bool held;
    closetool_put(text, closetool_kind_word(kind));
    core_buf_put_char(text, ' ');
    held = put_source(text, run, device, kind, month, FISCAL_SOURCE_PRINTED, false);
    held = put_source(text, run, device, kind, month, FISCAL_SOURCE_ZSUM, held);
    if (held) return;
    closetool_put(text, kind_waived(run, device, kind, month) ? "waived" : "missing");
}

void closetool_put_both_held(core_buf_t *text, const closetool_run_t *run, uint8_t device, int32_t month) {
    closetool_put_held(text, run, device, FISCAL_REPORT_PAYMENTS, month);
    closetool_put(text, ", ");
    closetool_put_held(text, run, device, FISCAL_REPORT_VAT, month);
}

static void put_waiver_subject(core_buf_t *text, const closetool_run_t *run, const monthend_mark_t *mark) {
    if (mark->subject == 0) return;
    closetool_put(text, " for ");
    if (mark->item == MONTHEND_ITEM_STATEMENTS) {
        closetool_put_account_label(text, run, mark->subject);
        return;
    }
    closetool_put_device_label(text, run, mark->subject);
    if (mark->report == MONTHEND_REPORT_BOTH) return;
    closetool_put(text, " (");
    closetool_put(text, closetool_kind_word(mark->report));
    closetool_put(text, " report)");
}

void closetool_put_waiver(core_buf_t *text, const closetool_run_t *run, const monthend_mark_t *mark) {
    core_str_t note;
    note.ptr = mark->note;
    note.len = closetool_bounded(mark->note, sizeof mark->note);
    put_waiver_subject(text, run, mark);
    closetool_put(text, " by ");
    closetool_put_person(text, run, mark->person);
    closetool_put(text, " on ");
    closetool_put_date(text, closetool_local_day(mark->decided_utc));
    closetool_put(text, ": ");
    closetool_put_str(text, note);
    core_buf_put_char(text, '.');
}
