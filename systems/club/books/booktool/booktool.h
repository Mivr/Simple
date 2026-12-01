#ifndef BOOKTOOL_H
#define BOOKTOOL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/mcp/mcp.h"
#include "lib/rt/ev/ev.h"
#include "systems/club/base/kit/kit.h"
#include "systems/club/books/bankbook/bankbook.h"
#include "systems/club/books/recon/recon.h"
#include "systems/club/invoices/invoices/invoices.h"

enum {
    BOOKTOOL_TEXT_BUDGET = 24000,
    BOOKTOOL_NOT_SHOWN_RESERVE = 128,
    BOOKTOOL_PAGE_LINES = 256,
    BOOKTOOL_SUBMIT_LINES_MAX = 50,
    BOOKTOOL_OFFSET_MAX = 16384,
    BOOKTOOL_NEARLY_FULL_PERCENT = 90,
    BOOKTOOL_FACTS_CAP = 8,
    BOOKTOOL_TOOLCTX_LIMIT = 1048576
};

typedef struct {
    club_env_t env;
    invoices_requests_t invoice_requests;
    uint32_t lines[BOOKTOOL_PAGE_LINES];
    uint32_t matches[RECON_SUBJECT_MATCHES_MAX];
    const recon_member_rec_t *members[RECON_MATCH_MEMBERS_MAX];
    bankbook_line_t submitted[BOOKTOOL_SUBMIT_LINES_MAX];
    ev_t facts[BOOKTOOL_FACTS_CAP];
    char note[RECON_NOTE_MAX];
} booktool_ctx_t;

_Static_assert(sizeof(booktool_ctx_t) <= BOOKTOOL_TOOLCTX_LIMIT, "the context fits the root's tool memory");
_Static_assert(BOOKTOOL_FACTS_CAP >= BANKBOOK_MAX_EMIT, "every fact of one command is read back");
_Static_assert(BOOKTOOL_FACTS_CAP >= RECON_MAX_EMIT, "every fact of one command is read back");
_Static_assert(BOOKTOOL_OFFSET_MAX == BANKBOOK_LINES_CAP, "an offset never passes the line table");

extern const club_toolset_t booktool_toolset;
#endif
