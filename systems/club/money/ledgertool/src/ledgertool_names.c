#include "systems/club/money/ledgertool/src/ledgertool_impl.h"

enum { NAME_BYTES_MAX = 32 };

static ledgertool_arg_t name_arg(const json_value_t *args, const char *name, core_str_t *given) {
    return ledgertool_arg_text(args, name, 1, NAME_BYTES_MAX, given);
}

static bool is(core_str_t given, const char *word) {
    return core_str_eq(given, core_str_from_cstr(word));
}

static ledgertool_arg_t refused(core_buf_t *text, const char *message) {
    ledgertool_put_line(text, message);
    return LEDGERTOOL_ARG_BAD;
}

ledgertool_arg_t ledgertool_arg_direction(const json_value_t *args, uint8_t *direction, core_buf_t *text) {
    core_str_t given;
    ledgertool_arg_t got = name_arg(args, "direction", &given);
    if (got == LEDGERTOOL_ARG_ABSENT) return got;
    if (got == LEDGERTOOL_ARG_GIVEN && is(given, "in")) *direction = LEDGER_IN;
    else if (got == LEDGERTOOL_ARG_GIVEN && is(given, "out")) *direction = LEDGER_OUT;
    else return refused(text, "direction: give in or out.");
    return LEDGERTOOL_ARG_GIVEN;
}

ledgertool_arg_t ledgertool_arg_kind(const json_value_t *args, uint8_t *kind, core_buf_t *text) {
    core_str_t given;
    ledgertool_arg_t got = name_arg(args, "kind", &given);
    if (got == LEDGERTOOL_ARG_ABSENT) return got;
    if (got == LEDGERTOOL_ARG_GIVEN && ledger_kind_from_name(given, kind)) return got;
    return refused(text, "kind: give one of income, expense, refund, transfer, correction, opening.");
}

ledgertool_arg_t ledgertool_arg_category(const json_value_t *args, uint8_t *category, core_buf_t *text) {
    core_str_t given;
    ledgertool_arg_t got = name_arg(args, "category", &given);
    if (got == LEDGERTOOL_ARG_ABSENT) return got;
    if (got == LEDGERTOOL_ARG_GIVEN && ledger_category_from_name(given, category)) return got;
    return refused(text, "category: give one of operations, supplies, materials, delivery_handling, "
                         "supplier_delivery, transport_waste, staff_advance, owner_transfer, pass_through, "
                         "count_reconciliation.");
}

ledgertool_arg_t ledgertool_arg_till(const json_value_t *args, uint8_t *till, core_buf_t *text) {
    core_str_t given;
    ledgertool_arg_t got = name_arg(args, "till", &given);
    if (got == LEDGERTOOL_ARG_ABSENT) return got;
    if (got == LEDGERTOOL_ARG_GIVEN && is(given, "door")) *till = LEDGER_TILL_DOOR;
    else if (got == LEDGERTOOL_ARG_GIVEN && is(given, "bar")) *till = LEDGER_TILL_BAR;
    else return refused(text, "till: give door or bar.");
    return LEDGERTOOL_ARG_GIVEN;
}
