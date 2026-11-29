#ifndef HUB_SRC_INTERNAL_H
#define HUB_SRC_INTERNAL_H

#include "systems/club/base/hub/hub.h"

enum { HUB_NO_DENSE = 0xFF, HUB_NO_ROW = 0xFFFF };

typedef struct {
    const club_module_t *const *modules;
    size_t n;
    uint16_t n_types;
    uint8_t n_folds;
    uint8_t n_reactors;
    uint16_t n_reads;
    uint8_t n_outputs;
} hub_plan_t;

hub_rc_t hub_check_shape(const club_module_t *const *modules, size_t n, uint16_t *module);
hub_rc_t hub_check_root(const hub_plan_t *p, uint16_t *module);
hub_rc_t hub_check_slice_ids(const club_module_t *const *modules, size_t n, uint16_t *module);
hub_rc_t hub_check_slice_bytes(const club_module_t *const *modules, size_t n, uint16_t *module);
hub_rc_t hub_check_counts(hub_t *h, hub_plan_t *p, uint16_t *module);
hub_rc_t hub_check_meaning(hub_t *h, const hub_plan_t *p, uint16_t *module);
hub_rc_t hub_check_fanout(const hub_t *h, const hub_plan_t *p, hub_report_t *report);

bool hub_lists(const uint16_t *list, size_t n, uint16_t id);
uint16_t hub_row(const hub_t *h, uint16_t id);
uint16_t hub_row_owner(const hub_plan_t *p, uint16_t row);
bool hub_is_fact(const hub_t *h, uint16_t id);
#endif
