#ifndef SYSTEMS_VENUE_FEEDBACK_FEEDBACK_ASK_SRC_FEEDBACK_ASK_GLUE_H
#define SYSTEMS_VENUE_FEEDBACK_FEEDBACK_ASK_SRC_FEEDBACK_ASK_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/args/args.h"
#include "systems/venue/feedback/catalog/feedback_catalog.h"
#include "systems/venue/feedback/feedback_ask/feedback_ask.h"
#include "systems/venue/feedback/requests/requests.h"

enum { FEEDBACK_ASK_BUILT_BYTES = 128, FEEDBACK_ASK_ANY_STATUS = 0 };

typedef struct feedback_ask_run {
    const call_request *call;
    args_reader *reader;
    const requests_book *book;
    ev_out *out;
} feedback_ask_run;

typedef struct feedback_ask_texts {
    core_str_t first;
    core_str_t second;
} feedback_ask_texts;

typedef struct feedback_ask_word {
    const char *word;
    uint8_t status;
    uint8_t number;
} feedback_ask_word;

extern const args_field feedback_ask_id_field;

unsigned char *feedback_ask_emit_feedback_open(ev_out *out, const feedback_open *event, uint32_t tail_bytes);
unsigned char *feedback_ask_emit_feedback_edit(ev_out *out, const feedback_edit *event, uint32_t tail_bytes);
unsigned char *feedback_ask_emit_feedback_set_status(ev_out *out, const feedback_set_status *event,
                                                     uint32_t tail_bytes);
unsigned char *feedback_ask_emit_feedback_comment(ev_out *out, const feedback_comment *event, uint32_t tail_bytes);
unsigned char *feedback_ask_emit_feedback_answered(ev_out *out, const feedback_answered *event, uint32_t tail_bytes);
const requests_book *feedback_ask_read_book(const ev_view *view);

void feedback_ask_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out);

void feedback_ask_feature(const feedback_ask_run *run);
void feedback_ask_bug(const feedback_ask_run *run);
void feedback_ask_list(const feedback_ask_run *run);
void feedback_ask_get(const feedback_ask_run *run);
void feedback_ask_comment(const feedback_ask_run *run);
void feedback_ask_edit(const feedback_ask_run *run);
void feedback_ask_withdraw(const feedback_ask_run *run);
void feedback_ask_status(const feedback_ask_run *run);

void feedback_ask_refuse(const feedback_ask_run *run);
void feedback_ask_answer_read(const feedback_ask_run *run, feedback_answered *answered);
void feedback_ask_put_texts(unsigned char *tail, const feedback_ask_texts *texts);
uint32_t feedback_ask_texts_bytes(const feedback_ask_texts *texts);
args_rc feedback_ask_request(const feedback_ask_run *run, const args_field *field, uint32_t *request);
void feedback_ask_range(const feedback_ask_run *run, const args_field *bounds, int64_t *value);
bool feedback_ask_settled(const feedback_ask_run *run, uint32_t request, uint32_t duplicate_of);
const feedback_ask_word *feedback_ask_word_of(core_str_t given, bool open_allowed);
bool feedback_ask_kind_of(core_str_t given, uint8_t *kind);

#endif
