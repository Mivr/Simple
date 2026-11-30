#include "systems/club/money/ledgertool/src/ledgertool_impl.h"

static bool range_fits(int32_t from_night, int32_t to_night, core_buf_t *text) {
    int64_t nights = (int64_t)to_night - from_night + 1;
    if (to_night < from_night) return ledgertool_fail(text, "to_date: must not be before from_date.");
    if (nights <= LEDGERTOOL_RANGE_MAX_NIGHTS) return true;
    ledgertool_put(text, "from_date, to_date: the range holds ");
    ledgertool_put_u64(text, (uint64_t)nights);
    ledgertool_put(text, " nights; at most ");
    ledgertool_put_u64(text, LEDGERTOOL_RANGE_MAX_NIGHTS);
    ledgertool_put_line(text, ".");
    return false;
}

bool ledgertool_range(const ledgertool_ctx_t *ctx, const json_value_t *args, int32_t default_span, int32_t *from_night,
                      int32_t *to_night, core_buf_t *text) {
    ledgertool_arg_t from_got = ledgertool_arg_listing_night(args, "from_date", from_night, text);
    ledgertool_arg_t to_got;
    if (from_got == LEDGERTOOL_ARG_BAD) return false;
    to_got = ledgertool_arg_listing_night(args, "to_date", to_night, text);
    if (to_got == LEDGERTOOL_ARG_BAD) return false;
    if (to_got == LEDGERTOOL_ARG_ABSENT) *to_night = ledgertool_listing_night(ledgertool_current_night(ctx));
    if (from_got == LEDGERTOOL_ARG_ABSENT) *from_night = ledgertool_listing_night(*to_night - default_span);
    return range_fits(*from_night, *to_night, text);
}

bool ledgertool_range_required(const json_value_t *args, int32_t *from_night, int32_t *to_night, core_buf_t *text) {
    if (!ledgertool_required(ledgertool_arg_listing_night(args, "from_date", from_night, text), "from_date", text)) {
        return false;
    }
    if (!ledgertool_required(ledgertool_arg_listing_night(args, "to_date", to_night, text), "to_date", text)) {
        return false;
    }
    return range_fits(*from_night, *to_night, text);
}
