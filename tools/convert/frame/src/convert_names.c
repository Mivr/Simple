#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/convert/frame/src/convert_internal.h"

static const char PART[] = ".part";

enum { DIGITS_MAX = 4, DECIMAL = 10 };

core_str_t convert_temporary(const convert *frame) {
    core_str_t name = {frame->report.temporary, strlen(frame->report.temporary)};
    return name;
}

convert_rc convert_name_free(const convert *frame, core_str_t name) {
    size_t bytes = 0;
    ports_kfs_t files = frame->config.files;
    ports_kfs_err_t err = files.ops->read_at(files.ctx, name, 0, NULL, 0, &bytes);
    if (err == PORTS_KFS_E_NOT_FOUND) return CONVERT_OK;
    return err == PORTS_KFS_OK ? CONVERT_EXISTS : CONVERT_FILE;
}

static size_t put_number(char *into, uint32_t number) {
    char digits[DIGITS_MAX];
    size_t count = 0;
    do {
        digits[count++] = (char)('0' + number % DECIMAL);
        number /= DECIMAL;
    } while (number > 0 && count < DIGITS_MAX);
    for (size_t index = 0; index < count; index++) into[index] = digits[count - 1u - index];
    return count;
}

static void name_with(convert *frame, uint32_t number) {
    char *into = frame->report.temporary;
    size_t used = frame->config.name.len;
    memset(into, 0, CONVERT_TEMPORARY_BYTES);
    memcpy(into, frame->config.name.ptr, used);
    memcpy(into + used, PART, sizeof PART - 1u);
    used += sizeof PART - 1u;
    put_number(into + used, number);
}

convert_rc convert_name_pick(convert *frame) {
    for (uint32_t number = 1; number <= CONVERT_TEMPORARY_LAST; number++) {
        convert_rc result;
        name_with(frame, number);
        result = convert_name_free(frame, convert_temporary(frame));
        if (result != CONVERT_EXISTS) return result;
    }
    memset(frame->report.temporary, 0, CONVERT_TEMPORARY_BYTES);
    return CONVERT_NAMES;
}
