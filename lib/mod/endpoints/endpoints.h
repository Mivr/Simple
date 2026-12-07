#ifndef LIB_MOD_ENDPOINTS_ENDPOINTS_H
#define LIB_MOD_ENDPOINTS_ENDPOINTS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/view/declare/declare.h"

typedef struct endpoints_input {
    const declare_row *row;
    const unsigned char *tail;
    uint32_t tail_bytes;
    uint32_t reserved;
} endpoints_input;

typedef struct endpoints_decision {
    declare_row row;
    declare_view view;
    uint32_t generation;
    uint32_t old_bytes;
    uint32_t new_bytes;
    uint32_t old_list;
    uint32_t new_list;
    uint16_t slot;
    uint8_t verdict;
    uint8_t answered;
    uint8_t changes;
    uint8_t ignored;
    uint8_t retired;
    uint8_t fresh;
    uint8_t reserved[4];
} endpoints_decision;

bool endpoints_decide(const endpoints_state *state, const endpoints_input *input, endpoints_decision *decision);
void endpoints_apply(endpoints_state *state, const endpoints_decision *decision);

extern const ev_module endpoints_module;

#endif
