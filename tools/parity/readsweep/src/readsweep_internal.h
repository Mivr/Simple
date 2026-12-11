#ifndef TOOLS_PARITY_READSWEEP_SRC_READSWEEP_INTERNAL_H
#define TOOLS_PARITY_READSWEEP_SRC_READSWEEP_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "tools/parity/readsweep/readsweep.h"

typedef struct readsweep_call {
    const char *form;
    const char *head;
    const char *tail;
} readsweep_call;

typedef struct readsweep_args {
    core_buf_t text;
    char room[READSWEEP_ARGUMENT_BYTES];
} readsweep_args;

void readsweep_args_start(readsweep_args *args, const char *head);
void readsweep_args_day(readsweep_args *args, int32_t day);
void readsweep_args_month(readsweep_args *args, int32_t month_first);
void readsweep_args_text(readsweep_args *args, const char *text);
bool readsweep_send(readsweep_sink *sink, const char *form, readsweep_args *args, const char *tail);
bool readsweep_fixed(readsweep_sink *sink);
bool readsweep_days(readsweep_range range, readsweep_sink *sink);
bool readsweep_found(const readsweep_ids *ids, readsweep_range range, readsweep_sink *sink);

#endif
