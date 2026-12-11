#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/venue/club_venue.h"
#include "lib/fmt/eutime/eutime.h"

club_venue_refusal club_venue_viva(core_str_t terminals, core_str_t from, viva_config_set *config) {
    club_venue_refusal refusal = {.rule = VENUE_OK, .key = VENUE_KEY_TERMINALS};
    int32_t day = 0;
    memset(config, 0, sizeof *config);
    if (club_venue_present(terminals)) {
        refusal.rule = club_venue_ids(terminals, config->terminals, VIVA_CONFIG_TERMINALS, &config->terminal_count);
    }
    if (refusal.rule == VENUE_OK && club_venue_present(from)) {
        refusal = (club_venue_refusal){.rule = VENUE_NOT_A_DAY, .key = VENUE_KEY_SALES_FROM};
        if (eutime_day_from_text(from, &day)) refusal.rule = VENUE_OK;
        config->start_day = day;
        config->start_set = refusal.rule == VENUE_OK ? 1u : 0u;
    }
    if (refusal.rule != VENUE_OK) memset(config, 0, sizeof *config);
    return refusal;
}
