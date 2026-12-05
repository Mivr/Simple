#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/jdom/jdom.h"
#include "lib/view/argcode/argcode.h"
#include "lib/view/argday/argday.h"
#include "systems/money/books/ask_close/src/ask_close_glue.h"

static const char *const ask_close_vendor_words[] = {"datecs", "daisy", "other"};
static const char *const ask_close_register_words[] = {"door", "bar", "other"};
static const char *const ask_close_mirror_words[] = {"pos", "none"};
static const args_keys ask_close_vendors = {.names = ask_close_vendor_words, .count = 3};
static const args_keys ask_close_registers = {.names = ask_close_register_words, .count = 3};
static const args_keys ask_close_mirrors = {.names = ask_close_mirror_words, .count = 2};

static const char ask_close_day_text[] = ": give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.";

static void ask_close_label(const ask_close_run *run, books_monthend_set_device *request) {
    args_field field = {.name = "label",
                        .wrong = "label: give 1 to 16 lower-case letters, digits or '-', starting with a letter."};
    core_str_t label = {NULL, 0};
    if (argcode_device_label(run->reader, &field, &label) != ARGS_GIVEN) return;
    request->label_len = (uint8_t)label.len;
    memcpy(request->label, label.ptr, label.len);
    request->given |= BOOKS_DEVICE_GIVEN_LABEL;
}

static void ask_close_kinds(const ask_close_run *run, books_monthend_set_device *request) {
    args_field vendor = {.name = "vendor", .wrong = "vendor: give datecs, daisy or other."};
    args_field kind = {.name = "register", .wrong = "register: give door, bar or other."};
    args_field mirror = {.name = "mirror", .wrong = "mirror: give pos or none."};
    request->vendor = ask_close_chosen(run, &vendor, &ask_close_vendors, 0);
    request->register_kind = ask_close_chosen(run, &kind, &ask_close_registers, 0);
    request->mirror = ask_close_chosen(run, &mirror, &ask_close_mirrors, 0);
}

static void ask_close_pos(const ask_close_run *run, books_monthend_set_device *request) {
    args_field field = {.name = "pos_register", .wrong = "pos_register: give a whole number from 1 to 65535.", .low = 1,
                        .high = UINT16_MAX};
    uint64_t given = 0;
    if (args_u64(run->reader, &field, &given) != ARGS_GIVEN) return;
    request->pos_register = (uint16_t)given;
    request->given |= BOOKS_DEVICE_GIVEN_POS_REGISTER;
}

static uint8_t ask_close_code(const ask_close_run *run, const char *name, int64_t least, char *bytes) {
    char wrong[48];
    args_field field = {.name = name, .wrong = wrong, .low = least, .high = BOOKS_SERIAL_MAX};
    core_str_t code = {NULL, 0};
    core_buf_t text;
    (void)core_buf_init(&text, wrong, sizeof wrong);
    core_buf_put_str(&text, core_str_from_cstr(name));
    core_buf_put_str(&text, core_str_from_cstr(": give 1 to 16 letters and digits."));
    (void)core_buf_cstr(&text);
    if (argcode_device_code(run->reader, &field, &code) != ARGS_GIVEN) return 0;
    memcpy(bytes, code.ptr, code.len);
    return (uint8_t)(code.len + 1u);
}

static bool ask_close_day(const ask_close_run *run, const char *name, bool empty_ok, int32_t *day) {
    char wrong[96];
    args_field field = {.name = name, .wrong = wrong};
    core_str_t empty = {NULL, 0};
    core_buf_t text;
    (void)core_buf_init(&text, wrong, sizeof wrong);
    core_buf_put_str(&text, core_str_from_cstr(name));
    core_buf_put_str(&text, core_str_from_cstr(ask_close_day_text));
    (void)core_buf_cstr(&text);
    if (empty_ok && json_get_str(args_value(run->reader, name), &empty) && empty.len == 0u && !args_failing(run->reader)) {
        *day = 0;
        return true;
    }
    return argday_day_2000(run->reader, &field, day) == ARGS_GIVEN;
}

static void ask_close_codes(const ask_close_run *run, ask_close_device_wanted *wanted) {
    books_monthend_set_device *request = &wanted->request;
    uint8_t serial = ask_close_code(run, "serial", 1, request->serial);
    uint8_t memory = ask_close_code(run, "fiscal_memory", 0, request->memory);
    wanted->serial_given = serial != 0u ? 1u : 0u;
    request->serial_len = serial != 0u ? (uint8_t)(serial - 1u) : 0u;
    wanted->memory_given = memory != 0u ? 1u : 0u;
    request->memory_len = memory != 0u ? (uint8_t)(memory - 1u) : 0u;
}

void ask_close_read_device(const ask_close_run *run, ask_close_device_wanted *wanted) {
    books_monthend_set_device *request = &wanted->request;
    (void)ask_close_device(run, NULL, &request->device);
    ask_close_label(run, request);
    ask_close_kinds(run, request);
    ask_close_pos(run, request);
    ask_close_codes(run, wanted);
    if (ask_close_day(run, "from_date", false, &request->from_day)) request->given |= BOOKS_DEVICE_GIVEN_FROM;
    if (ask_close_day(run, "to_date", true, &request->to_day)) request->given |= BOOKS_DEVICE_GIVEN_TO;
}

void ask_close_set_device(const ask_close_run *run) {
    static const char *const names[] = {"device", "label", "vendor", "register", "mirror",
                                        "pos_register", "serial", "fiscal_memory", "from_date", "to_date"};
    ask_close_device_wanted wanted;
    memset(&wanted, 0, sizeof wanted);
    (void)ask_close_keys(run, names, 10);
    ask_close_read_device(run, &wanted);
    if (!ask_close_device_complete(run, &wanted) || ask_close_settled(run)) return;
    if (!ask_close_device_free(run, &wanted)) return;
    wanted.request.call = *run->call;
    (void)ask_close_emit_books_monthend_set_device(run->out, &wanted.request);
}
