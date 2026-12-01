#include "lib/fmt/eutime/eutime.h"
#include "systems/club/books/closetool/src/closetool_internal.h"

static const char *const devices_args[] = {"month"};

static void put_month_line(core_buf_t *text, const closetool_run_t *run, uint8_t device, int32_t month) {
    closetool_put(text, "  ");
    closetool_put_month(text, month);
    closetool_put(text, ": ");
    if (!fiscal_active(run->fiscal, device, month)) {
        closetool_put_line(text, "not in use");
        return;
    }
    closetool_put_both_held(text, run, device, month);
    core_buf_put_char(text, '\n');
}

static void put_device(core_buf_t *text, const closetool_run_t *run, uint8_t device, int32_t first, int32_t last) {
    int32_t month;
    closetool_put_device_line(text, run, device);
    core_buf_put_char(text, '\n');
    for (month = first; month <= last; month = eutime_month_next(month)) put_month_line(text, run, device, month);
}

static int32_t months_back(int32_t month, int32_t count) {
    while (count-- > 0) month = eutime_month_first(month - 1);
    return month;
}

bool closetool_devices(closetool_run_t *run, const json_value_t *args, core_buf_t *text) {
    int32_t first = 0, last = 0;
    closetool_arg_t given;
    uint8_t device;
    if (!closetool_args_known(args, devices_args, sizeof devices_args / sizeof devices_args[0], text)) return false;
    given = closetool_arg_month(run, args, &first, text);
    if (given == CLOSETOOL_ARG_BAD) return false;
    if (run->fiscal == NULL) return !closetool_fail(text, "Not available: fiscal.");
    last = given == CLOSETOOL_ARG_GIVEN ? first : run->this_month;
    if (given == CLOSETOOL_ARG_ABSENT) first = months_back(last, CLOSETOOL_DEVICE_MONTHS_SHOWN - 1);
    closetool_put(text, "Devices: ");
    core_buf_put_u64(text, run->fiscal->n_devices);
    closetool_put_line(text, ".");
    for (device = 1; fiscal_device(run->fiscal, device) != NULL; device++) put_device(text, run, device, first, last);
    return true;
}
