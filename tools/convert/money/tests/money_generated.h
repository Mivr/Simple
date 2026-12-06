#ifndef TOOLS_CONVERT_MONEY_TESTS_MONEY_GENERATED_H
#define TOOLS_CONVERT_MONEY_TESTS_MONEY_GENERATED_H

#include <stdbool.h>
#include <stdint.h>

enum { NIGHT_HOURS = 48, LANE_HOURS = 24, NIGHTS_MAX = 64, FIGURE_LOGS = 300 };

typedef struct night_view {
    int32_t night;
    uint8_t source;
    uint8_t final;
    uint16_t receipts[NIGHT_HOURS];
    int32_t cents[NIGHT_HOURS];
} night_view;

typedef struct figures_pin {
    uint64_t digest;
    uint32_t nights;
    uint32_t logs;
    uint32_t from_receipts;
    uint32_t from_totals;
    uint32_t finals;
    uint32_t busy_hours;
} figures_pin;

extern const figures_pin pinned_figures;

void generated_log(uint64_t seed, bool every_kind);
uint32_t generated_nights(int32_t *nights, uint32_t capacity);
void figures_add(figures_pin *pin, const night_view *view);

#endif
