#include "systems/club/money/moneytool/src/moneytool_impl.h"

static const char *const list_names[] = {"from_date", "to_date", "offset"};

typedef struct {
    int32_t from_night;
    int32_t to_night;
    uint32_t offset;
} moneytool_range_t;

static bool too_many_nights(int32_t nights, core_buf_t *text) {
    moneytool_put(text, "from_date, to_date: the range holds ");
    moneytool_put_u64(text, (uint64_t)nights);
    moneytool_put(text, " nights; at most ");
    moneytool_put_u64(text, MONEYTOOL_RANGE_MAX_NIGHTS);
    return moneytool_fail(text, ".");
}

static bool offset_from_args(const json_value_t *args, uint32_t *offset, core_buf_t *text) {
    const json_value_t *value = moneytool_arg(args, "offset");
    int64_t number = 0;
    if (value == NULL) return true;
    if (!json_get_i64(value, &number) || number < 0 || number > MONEYTOOL_RANGE_MAX_NIGHTS) {
        moneytool_put(text, "offset: give a whole number from 0 to ");
        moneytool_put_u64(text, MONEYTOOL_RANGE_MAX_NIGHTS);
        return moneytool_fail(text, ".");
    }
    *offset = (uint32_t)number;
    return true;
}

static bool range_from_args(const json_value_t *args, moneytool_range_t *range, core_buf_t *text) {
    int32_t nights;
    if (!moneytool_args_object(args, text)) return false;
    if (!moneytool_args_known(args, list_names, sizeof list_names / sizeof list_names[0], text)) return false;
    if (!moneytool_required(moneytool_arg_night(args, "from_date", &range->from_night, text), "from_date", text)) {
        return false;
    }
    if (!moneytool_required(moneytool_arg_night(args, "to_date", &range->to_night, text), "to_date", text)) {
        return false;
    }
    if (range->to_night < range->from_night) return moneytool_fail(text, "to_date: must not be before from_date.");
    nights = range->to_night - range->from_night + 1;
    if (nights > MONEYTOOL_RANGE_MAX_NIGHTS) return too_many_nights(nights, text);
    return offset_from_args(args, &range->offset, text);
}

bool moneytool_list_income(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    const moneytool_ctx_t *bound = moneytool_bound(ctx);
    moneytool_range_t range = {0, 0, 0};
    if (text == NULL || is_error == NULL) return false;
    *is_error = true;
    if (bound == NULL) {
        moneytool_put_line(text, "the money data is not available.");
    } else if (range_from_args(args, &range, text)) {
        *is_error = false;
        moneytool_write_range(bound, range.from_night, range.to_night, range.offset, text);
    }
    return !core_buf_overflow(text);
}
