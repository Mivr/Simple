#ifndef TOOLS_LOGGEN_TESTS_LOGGENKIT_H
#define TOOLS_LOGGEN_TESTS_LOGGENKIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "tools/loggen/loggen.h"

enum { LOGGENKIT_WATCHES = 6 };

typedef struct loggenkit_summary {
    uint32_t files;
    uint32_t steps;
    uint32_t refused;
    uint32_t failed_files;
} loggenkit_summary;

bool loggenkit_fresh(void);
bool loggenkit_fresh_empty(void);
const char *loggenkit_transcript(void);
bool loggenkit_run_text(const char *text, size_t length);
bool loggenkit_run_chain(const loggen_config *config, loggenkit_summary *summary);
void loggenkit_watch(const char *fragment, uint32_t slot);
uint32_t loggenkit_hits(uint32_t slot);
bool loggenkit_dump(void);
uint64_t loggenkit_events(void);
uint64_t loggenkit_value(const char *line_name, const char *key);
size_t loggenkit_log_image(unsigned char *into, size_t capacity);
uint64_t loggenkit_stage_mask(const char *const *names, size_t count);

#endif
