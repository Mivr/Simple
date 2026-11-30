#ifndef CLUB_APP_ACCESSFX_H
#define CLUB_APP_ACCESSFX_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/str.h"
#include "systems/club/root/app/app.h"

enum { FXA_NBF = 1764964800, FXA_EXP = FXA_NBF + 600, FXA_NOW = FXA_NBF + 200 };

extern const char fxa_issuer[];
extern const char fxa_issuer_host[];
extern const char fxa_audience[];
extern const char fxa_email[];
extern const char fxa_kid[];
extern const char fxa_kid_unknown[];
extern const char fxa_doc_one[];
extern const char fxa_doc_two[];
extern const char fxa_token_ok[];
extern const char fxa_token_unknown_kid[];
extern const char fxa_token_forged[];
extern const char fxa_token_alg_none[];
extern const char fxa_token_no_email[];
extern const char fxa_token_reader[];
extern const char fxa_token_other_service[];
extern const char fxa_token_both[];
extern const char fxa_reader_client_id[];
extern const char fxa_doc_reserved[];
extern const char fxa_token_reserved_email[];

void fxa_forget_lines(void);
size_t fxa_lines(void);
const char *fxa_line(size_t i);
bool fxa_logged(const char *needle);
void fxa_prepare(app_t *a);
bool fxa_open(app_t *a, const char *mode, app_replay_t *replayed);
bool fxa_open_with(app_t *a, const char *mode, const char *extra, app_replay_t *replayed);
const char *fxa_header(const char *token);
core_str_t fxa_method(app_t *a, const char *token, const char *method, const char *params);
core_str_t fxa_call(app_t *a, const char *token, const char *tool);
bool fxa_turns(app_t *a);
bool fxa_bare(core_str_t reply, unsigned status);

#endif
