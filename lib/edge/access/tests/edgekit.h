#ifndef LIB_EDGE_ACCESS_TESTS_EDGEKIT_H
#define LIB_EDGE_ACCESS_TESTS_EDGEKIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/edge/access/access.h"
#include "lib/mod/http/catalog/http_catalog.h"
#include "lib/view/caller/caller.h"

enum {
    EDGEKIT_NBF = 1764964800,
    EDGEKIT_EXP = EDGEKIT_NBF + 600,
    EDGEKIT_NOW = EDGEKIT_NBF + 200,
    EDGEKIT_FETCHED = EDGEKIT_NOW - 1800,
    EDGEKIT_DAY = 86400,
    EDGEKIT_READ_BYTES = 77824,
    EDGEKIT_EVENT_BYTES = 65504,
    EDGEKIT_TEXT_BYTES = 512
};

static const uint64_t edgekit_conn = 0x0000000700000003u;

enum { EDGEKIT_MODE_ENFORCE = 1, EDGEKIT_MODE_LOG = 2 };

typedef enum edgekit_token {
    EDGEKIT_NONE = 0,
    EDGEKIT_PERSON,
    EDGEKIT_READER,
    EDGEKIT_OTHER,
    EDGEKIT_PERSON_BAD,
    EDGEKIT_READER_BAD,
    EDGEKIT_OTHER_BAD,
    EDGEKIT_NO_EMAIL,
    EDGEKIT_UNKNOWN_KID,
    EDGEKIT_ALG_NONE,
    EDGEKIT_GARBAGE,
    EDGEKIT_BOTH,
    EDGEKIT_RESERVED,
    EDGEKIT_TOKENS
} edgekit_token;

typedef enum edgekit_variant {
    EDGEKIT_NORMAL = 0,
    EDGEKIT_EXPIRED,
    EDGEKIT_NOT_YET,
    EDGEKIT_WRONG_ISSUER,
    EDGEKIT_WRONG_AUDIENCE,
    EDGEKIT_EMPTY_STORE,
    EDGEKIT_FOREIGN_KEYS,
    EDGEKIT_DAY_OLD,
    EDGEKIT_NO_READER,
    EDGEKIT_NO_STORE,
    EDGEKIT_UNSYNCED,
    EDGEKIT_VARIANTS
} edgekit_variant;

typedef struct edgekit_form {
    const char *name;
    const char *line;
    const char *headers;
    uint32_t body_bytes;
    uint16_t mcp_bytes[3];
    uint16_t pad_bytes;
    uint16_t path_bytes;
    uint16_t cut;
    uint8_t extra_lines;
    uint8_t chunked;
    uint8_t no_length;
    uint8_t no_host;
    uint8_t peer_done;
    uint32_t capacity;
} edgekit_form;

typedef struct edgekit_case {
    uint8_t form;
    uint8_t token;
    uint8_t variant;
    uint8_t mode;
} edgekit_case;

typedef struct edgekit_outcome {
    edge_rc returned;
    uint32_t len;
    http_received received;
    http_refused refused;
    caller_check check;
    core_str_t path;
    core_str_t kid;
    core_str_t email;
    core_str_t claim;
    core_str_t version;
    core_str_t method;
    core_str_t name;
    core_str_t body;
    caller_admission admission;
    char answer[EDGEKIT_TEXT_BYTES];
    size_t answer_bytes;
} edgekit_outcome;

extern const char edgekit_issuer[];
extern const char edgekit_issuer_host[];
extern const char edgekit_audience[];
extern const char edgekit_email[];
extern const char edgekit_kid[];
extern const char edgekit_reader_client_id[];
extern const char edgekit_reader_email[];
extern const char edgekit_origin[];
extern const char edgekit_doc_reserved[];
extern const char edgekit_token_ok[];
extern const char edgekit_token_unknown_kid[];
extern const char edgekit_token_forged[];
extern const char edgekit_token_alg_none[];
extern const char edgekit_token_no_email[];
extern const char edgekit_token_reader[];
extern const char edgekit_token_other_service[];
extern const char edgekit_token_both[];
extern const char edgekit_token_reserved_email[];

extern const edgekit_form edgekit_forms[];
extern const size_t edgekit_form_count;

enum { EDGEKIT_FORM_POST = 0, EDGEKIT_FORM_GET = 1, EDGEKIT_FORM_OTHER_PATH = 2, EDGEKIT_FORM_BAD_ORIGIN = 3 };

core_str_t edgekit_token_text(edgekit_token token);
bool edgekit_setup(edgekit_variant variant, uint8_t mode);
edge_access_config *edgekit_config(void);
signin_store *edgekit_keys(void);
endpoints_rows *edgekit_rows(void);
edge_frame *edgekit_frame(void);
edge_out *edgekit_out(void);
const unsigned char *edgekit_event(void);
bool edgekit_secret_absent(core_str_t token, const unsigned char *bytes, size_t len);
bool edgekit_run_case(const edgekit_case *item, edgekit_outcome *outcome);
edgekit_case edgekit_named(const char *form, edgekit_token token, edgekit_variant variant, uint8_t mode);
bool edgekit_valid(const edgekit_outcome *outcome);
bool edgekit_build(const edgekit_form *form, edgekit_token token);
bool edgekit_build_case(const edgekit_case *item);
edge_rc edgekit_run(edgekit_outcome *outcome);
bool edgekit_read(const unsigned char *event, uint32_t len, edge_rc returned, edgekit_outcome *outcome);
uint64_t edgekit_pack(const edgekit_outcome *outcome);
bool edgekit_parts_true(const edgekit_case *item, const edgekit_outcome *outcome);
bool edgekit_contains(const unsigned char *bytes, size_t len, core_str_t needle);
bool edgekit_zero(const unsigned char *bytes, size_t len);

size_t edgekit_token_cases(edgekit_case *cases, size_t room);
size_t edgekit_request_cases(edgekit_case *cases, size_t room);
extern const uint64_t edgekit_token_table[];
extern const size_t edgekit_token_table_count;
extern const uint64_t edgekit_request_table[];
extern const size_t edgekit_request_table_count;

#endif
