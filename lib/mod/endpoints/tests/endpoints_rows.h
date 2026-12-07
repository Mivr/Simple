#ifndef LIB_MOD_ENDPOINTS_TESTS_ENDPOINTS_ROWS_H
#define LIB_MOD_ENDPOINTS_TESTS_ENDPOINTS_ROWS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/endpoints/tests/endpoints_bench.h"
#include "lib/view/declare/declare.h"

enum { ROWS_HEADER_BYTES = 16, ROWS_VERBS_AT = 14, ROWS_SERVE_AT = 15, ROWS_ANNOTATIONS_AT = 12 };

bool rows_make(bench_record *record, call_address address, uint16_t row, const declare_table *table);
bool rows_tool(bench_record *record, call_address address, uint16_t row, const declare_tool *tool);
bool rows_family(bench_record *record, uint16_t row, const declare_family *family);
bool rows_action(bench_record *record, uint16_t row, const declare_action *action);
bool rows_server(bench_record *record, uint16_t row, const declare_server *server);
bool rows_endpoint(bench_record *record, uint16_t row, const declare_endpoint *endpoint);
void rows_filled(bench_record *record, uint8_t row_kind, const uint16_t *lengths, char fill);
void rows_rehash(bench_record *record);
call_address rows_address(uint16_t system, uint16_t slot);
const char *endpoints_rows_text(uint8_t slot, char fill, uint32_t count);
void rows_generated(bench_record *record, const uint8_t *bytes);

#endif
