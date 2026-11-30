#ifndef LEDGERTOOL_SRC_IMPL_H
#define LEDGERTOOL_SRC_IMPL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/club/money/ledgertool/ledgertool.h"

enum {
    LEDGERTOOL_ARG_NAME_SHOWN = 64,
    LEDGERTOOL_CENTS_PER_EURO = 100,
    LEDGERTOOL_EURO_DIGITS_MAX = 7,
    LEDGERTOOL_LISTING_DEFAULT_SPAN = LEDGERTOOL_DEFAULT_NIGHTS - 1,
    LEDGERTOOL_COUNTS_DEFAULT_SPAN = LEDGERTOOL_RANGE_MAX_NIGHTS - 1
};

typedef enum { LEDGERTOOL_ARG_ABSENT, LEDGERTOOL_ARG_GIVEN, LEDGERTOOL_ARG_BAD } ledgertool_arg_t;

typedef enum { LEDGERTOOL_STORED, LEDGERTOOL_REFUSED, LEDGERTOOL_NOT_RECORDED } ledgertool_outcome_t;

typedef struct {
    ledgertool_outcome_t outcome;
    uint32_t id;
    uint8_t reason;
} ledgertool_result_t;

typedef struct {
    bool compare;
    size_t before;
    size_t matched;
    int32_t night;
} ledgertool_watch_t;

typedef struct {
    const char *one;
    const char *many;
} ledgertool_noun_t;

ledgertool_ctx_t *ledgertool_bound(void *ctx);
int64_t ledgertool_now(const ledgertool_ctx_t *ctx);
int32_t ledgertool_current_night(const ledgertool_ctx_t *ctx);
int32_t ledgertool_listing_night(int32_t night);

void ledgertool_put(core_buf_t *text, const char *literal);
void ledgertool_put_str(core_buf_t *text, core_str_t value);
void ledgertool_put_u64(core_buf_t *text, uint64_t value);
void ledgertool_put_count(core_buf_t *text, uint64_t count, const char *one, const char *many);
void ledgertool_put_cents(core_buf_t *text, int64_t cents);
void ledgertool_put_signed_cents(core_buf_t *text, int64_t cents);
void ledgertool_put_date(core_buf_t *text, int32_t night);
void ledgertool_put_weekday(core_buf_t *text, int32_t night);
void ledgertool_put_local_time(core_buf_t *text, int64_t utc);
void ledgertool_put_arg_name(core_buf_t *text, core_str_t name);
void ledgertool_put_line(core_buf_t *text, const char *line);
bool ledgertool_fail(core_buf_t *text, const char *message);
void ledgertool_put_person(core_buf_t *text, const ledgertool_ctx_t *ctx, uint32_t person);
void ledgertool_put_verdict(core_buf_t *text, int64_t difference);
void ledgertool_put_direction(core_buf_t *text, uint8_t direction);
void ledgertool_put_not_shown(core_buf_t *text, size_t not_shown, size_t next_offset, ledgertool_noun_t noun);

bool ledgertool_args_object(const json_value_t *args, core_buf_t *text);
bool ledgertool_args_known(const json_value_t *args, const char *const *names, size_t n_names, core_buf_t *text);
const json_value_t *ledgertool_arg(const json_value_t *args, const char *name);
bool ledgertool_required(ledgertool_arg_t got, const char *name, core_buf_t *text);
bool ledgertool_whole_number(const json_value_t *value, uint32_t max, uint32_t *out);
ledgertool_arg_t ledgertool_arg_listing_night(const json_value_t *args, const char *name, int32_t *night,
                                              core_buf_t *text);
ledgertool_arg_t ledgertool_arg_write_night(const ledgertool_ctx_t *ctx, const json_value_t *args, int32_t *night,
                                            core_buf_t *text);
bool ledgertool_write_night_ok(const ledgertool_ctx_t *ctx, int32_t night, core_buf_t *text);
ledgertool_arg_t ledgertool_arg_offset(const json_value_t *args, uint32_t max, uint32_t *offset, core_buf_t *text);
ledgertool_arg_t ledgertool_arg_entry_id(const ledgertool_ctx_t *ctx, const json_value_t *args, const char *name,
                                         uint32_t *entry, core_buf_t *text);
ledgertool_arg_t ledgertool_arg_bool(const json_value_t *args, const char *name, bool *value, core_buf_t *text);
ledgertool_arg_t ledgertool_arg_text(const json_value_t *args, const char *name, size_t min_bytes, size_t max_bytes,
                                     core_str_t *value);
ledgertool_arg_t ledgertool_arg_euro(const json_value_t *args, const char *name, int64_t max_cents, int64_t *cents);
ledgertool_arg_t ledgertool_arg_count_euro(const json_value_t *args, const char *name, int64_t *cents,
                                           core_buf_t *text);
ledgertool_arg_t ledgertool_arg_direction(const json_value_t *args, uint8_t *direction, core_buf_t *text);
ledgertool_arg_t ledgertool_arg_kind(const json_value_t *args, uint8_t *kind, core_buf_t *text);
ledgertool_arg_t ledgertool_arg_category(const json_value_t *args, uint8_t *category, core_buf_t *text);
ledgertool_arg_t ledgertool_arg_till(const json_value_t *args, uint8_t *till, core_buf_t *text);
bool ledgertool_range(const ledgertool_ctx_t *ctx, const json_value_t *args, int32_t default_span, int32_t *from_night,
                      int32_t *to_night, core_buf_t *text);
bool ledgertool_range_required(const json_value_t *args, int32_t *from_night, int32_t *to_night, core_buf_t *text);

uint16_t ledgertool_note_len(const ledgertool_ctx_t *ctx, uint32_t entry);
bool ledgertool_entry_view(ledgertool_ctx_t *ctx, uint32_t entry, ledger_view_t *view);
uint32_t ledgertool_count_after_entry(ledgertool_ctx_t *ctx, uint32_t entry);
uint32_t ledgertool_first_count_after(const ledgertool_ctx_t *ctx, int32_t night);
int32_t ledgertool_last_night_not_voided(const ledgertool_ctx_t *ctx);
void ledgertool_put_entry_line(core_buf_t *text, const ledgertool_ctx_t *ctx, const ledger_view_t *view);
void ledgertool_put_count_line(core_buf_t *text, const ledgertool_ctx_t *ctx, const ledger_count_view_t *view);
void ledgertool_put_pieces(core_buf_t *text, const ledger_count_t *count);

ledgertool_result_t ledgertool_submit(ledgertool_ctx_t *ctx, uint16_t type, const void *payload, size_t bytes,
                                      uint16_t expected);
bool ledgertool_send_note(ledgertool_ctx_t *ctx, uint32_t owner, uint8_t field, core_str_t note);
void ledgertool_watch_start(ledgertool_ctx_t *ctx, int32_t night, bool compare, ledgertool_watch_t *watch);
void ledgertool_put_changed_counts(core_buf_t *text, ledgertool_ctx_t *ctx, const ledgertool_watch_t *watch);
void ledgertool_put_balance_now(core_buf_t *text, const ledgertool_ctx_t *ctx);
void ledgertool_put_nearly_full(core_buf_t *text, const ledgertool_ctx_t *ctx);
void ledgertool_put_note_warning(core_buf_t *text, bool note_ok);
void ledgertool_put_texts_full(core_buf_t *text, const char *advice);

bool ledgertool_entry_args(ledgertool_ctx_t *ctx, const json_value_t *args, ledger_entry_t *entry, core_str_t *note,
                           bool *before_count, core_buf_t *text);
void ledgertool_put_entry_refusal(core_buf_t *text, const ledgertool_ctx_t *ctx, const ledger_entry_t *entry,
                                  uint8_t reason);
void ledgertool_put_entry_after(core_buf_t *text, ledgertool_ctx_t *ctx, uint32_t entry,
                                const ledgertool_watch_t *watch, bool note_ok);
bool ledgertool_book(ledgertool_ctx_t *ctx, const ledger_entry_t *entry, core_str_t note, bool before_count,
                     ledgertool_result_t *result, ledgertool_watch_t *watch);

bool ledgertool_list_cash_ledger(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool ledgertool_get_cash_balance(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool ledgertool_get_cash_summary(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool ledgertool_list_cash_counts(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool ledgertool_add_cash_entry(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool ledgertool_void_cash_entry(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool ledgertool_record_cash_count(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool ledgertool_book_till_cash(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);

void ledgertool_put_till_section(core_buf_t *text, const ledgertool_ctx_t *ctx, int32_t from_night,
                                 int32_t to_night, uint32_t offset, size_t start);
#endif
