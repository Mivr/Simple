#ifndef CLOSETOOL_SRC_DEVICE_ARGS_H
#define CLOSETOOL_SRC_DEVICE_ARGS_H

#include "systems/club/books/closetool/src/closetool_internal.h"

typedef struct {
    bool given;
    uint8_t len;
    char bytes[FISCAL_SERIAL_MAX];
} closetool_code_t;

typedef struct {
    uint8_t device;
    uint8_t vendor;
    uint8_t register_kind;
    uint8_t mirror;
    bool has_label;
    bool has_pos;
    bool has_from;
    bool has_to;
    uint16_t pos_register;
    int32_t from_day;
    int32_t to_day;
    core_str_t label;
    closetool_code_t serial;
    closetool_code_t memory;
} closetool_device_args_t;

bool closetool_read_device_args(const closetool_run_t *run, const json_value_t *args, closetool_device_args_t *out,
                                core_buf_t *text);
#endif
