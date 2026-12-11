#include <string.h>

#include "systems/outside/viva/viva_parse/src/viva_parse_glue.h"

void viva_parse_config_from(const viva_config_set *event, viva_parse_config *config) {
    memset(config, 0, sizeof *config);
    memcpy(config->terminals, event->terminals, sizeof config->terminals);
    config->start_day = event->start_day;
    config->terminal_count = event->terminal_count;
    config->start_set = event->start_set;
}

void viva_parse_config_on_config_set(viva_parse_config *state, const ev_head *head, const viva_config_set *event) {
    (void)head;
    viva_parse_config_from(event, state);
}
