#ifndef ALERTTOOL_TESTS_ATFX_H
#define ALERTTOOL_TESTS_ATFX_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/club/notify/alerttool/alerttool.h"

enum { ATFX_ANA = 1, ATFX_BORIS = 2, ATFX_VERA = 3, ATFX_UNKNOWN = 9, ATFX_NO_SLICE = 0xFF };

typedef struct {
    uint16_t kind;
    uint8_t subject[CLUB_ID_BYTES];
    int32_t night;
    int64_t raised_utc;
    int64_t amount_cents;
    const char *title;
} atfx_raise_t;

bool atfx_open(int64_t now_utc);
void atfx_set_now(int64_t now_utc);
void atfx_set_caller(uint32_t person);
alerttool_ctx_t *atfx_ctx(void);
bool atfx_bind_without(uint8_t slice);

int32_t atfx_day(const char *date);
int64_t atfx_local(const char *date, int32_t hour, int32_t minute);

atfx_raise_t atfx_numbered(uint16_t kind, uint32_t number, int64_t raised_utc, const char *title);
uint32_t atfx_raise(const atfx_raise_t *raise);
uint32_t atfx_raise_many(size_t count, int64_t raised_utc);
bool atfx_close(uint32_t notification, uint32_t person, int64_t done_utc, const char *note);
bool atfx_close_reserving(uint32_t notification, uint16_t note_len);

const char *atfx_call(const char *tool, const char *arguments, bool *is_error);
const char *atfx_ok(const char *tool, const char *arguments);
const char *atfx_error(const char *tool, const char *arguments);
size_t atfx_text_len(void);
const char *atfx_line(const char *text, size_t line);
size_t atfx_lines(const char *text);

size_t atfx_log_size(void);
uint16_t atfx_log_type(size_t at);

void atfx_fail_submit(uint32_t nth);
void atfx_forge_rejection(uint16_t command, uint8_t reason);
void atfx_forge_silence(uint16_t command);
void atfx_refuse_part(uint32_t part);
uint32_t atfx_submits(void);
#endif
