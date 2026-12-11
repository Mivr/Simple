#ifndef TOOLS_PARITY_OUTSIDE_PARITY_OUTSIDE_H
#define TOOLS_PARITY_OUTSIDE_PARITY_OUTSIDE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "tools/parity/case/case.h"

enum {
    PARITY_OUTSIDE_ICASH = 1,
    PARITY_OUTSIDE_D1 = 2,
    PARITY_OUTSIDE_VIVA = 4,
    PARITY_OUTSIDE_ALL = 7,
    PARITY_OUTSIDE_OPERATION_BYTES = 64,
    PARITY_OUTSIDE_QUEUE = 4096,
    PARITY_OUTSIDE_VENUE_BYTES = 2048,
    PARITY_OUTSIDE_UNANSWERED = 0,
    PARITY_OUTSIDE_CANARY_BYTES = 64
};

typedef enum { PARITY_OUTSIDE_OLD_FORM = 0, PARITY_OUTSIDE_NEW_FORM = 1 } parity_outside_form;

typedef enum { PARITY_OUTSIDE_BYTES = 0, PARITY_OUTSIDE_HEX = 1 } parity_outside_spelling;

typedef struct parity_outside_request {
    core_str_t method;
    core_str_t host;
    core_str_t path;
    core_str_t body;
} parity_outside_request;

typedef struct parity_outside_route {
    const char *service;
    size_t length;
    char operation[PARITY_OUTSIDE_OPERATION_BYTES];
} parity_outside_route;

typedef struct parity_outside_call {
    parity_outside_request request;
    parity_outside_route route;
} parity_outside_call;

typedef struct parity_outside_setup {
    uint32_t services;
    size_t venue_length;
    char venue[PARITY_OUTSIDE_VENUE_BYTES];
} parity_outside_setup;

typedef struct parity_outside_queue {
    uint32_t count;
    uint32_t step[PARITY_OUTSIDE_QUEUE];
} parity_outside_queue;

bool parity_outside_setup_venue(parity_outside_setup *setup, uint32_t services, core_str_t venue);
bool parity_outside_services_of(const char *text, uint32_t *services);
bool parity_outside_credentials(core_buf_t *out, const parity_outside_setup *setup, parity_outside_form form);
bool parity_outside_route_of(const parity_outside_request *request, uint32_t services, parity_outside_route *route);
core_str_t parity_outside_operation(const parity_outside_route *route);

void parity_outside_queue_clear(parity_outside_queue *queue);
bool parity_outside_queue_add(parity_outside_queue *queue, uint32_t step_index);
bool parity_outside_queue_take(parity_outside_queue *queue, const case_file *file, const parity_outside_route *route,
                               uint32_t *step_index);

void parity_outside_log(core_buf_t *log, uint32_t step_number, const parity_outside_call *call, uint32_t status);

void parity_outside_mask(core_str_t text, core_buf_t *out);
bool parity_outside_canary_in(core_str_t bytes, uint32_t services, parity_outside_spelling spelling, uint32_t *which);
core_str_t parity_outside_canary_name(uint32_t index);

#endif
