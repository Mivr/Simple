#ifndef SYSTEMS_FRONT_NOTIFY_ALERTS_TESTS_ALERTS_DIRECT_H
#define SYSTEMS_FRONT_NOTIFY_ALERTS_TESTS_ALERTS_DIRECT_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/front/notify/alerts/alerts.h"

enum { DIRECT_RECORDS = 8, DIRECT_RECORD_BYTES = 512 };

typedef struct alerts_direct_sink {
    uint16_t kinds[DIRECT_RECORDS];
    uint32_t lengths[DIRECT_RECORDS];
    unsigned char bytes[DIRECT_RECORDS][DIRECT_RECORD_BYTES];
    uint32_t reserves;
    uint32_t commits;
} alerts_direct_sink;

typedef struct alerts_direct_call {
    uint16_t kind;
    const void *payload;
    uint32_t payload_bytes;
    const unsigned char *tail;
    uint32_t tail_bytes;
    const alerts_list *list;
} alerts_direct_call;

void alerts_direct_run(const alerts_direct_call *call, alerts_direct_sink *sink);

#endif
