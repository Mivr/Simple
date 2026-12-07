#ifndef TOOLS_CONVERT_VENUE_TESTS_VENUE_FEEDBACK_KIT_H
#define TOOLS_CONVERT_VENUE_TESTS_VENUE_FEEDBACK_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "tools/convert/venue/old/old_feedback.h"
#include "tools/convert/venue/tests/venue_kit.h"

enum { FB_NOW = 1767200000, FB_AUTHOR = 7, FB_PERSON = 2 };

typedef struct fb_open_shape {
    uint32_t request;
    uint16_t title_len;
    uint16_t body_len;
} fb_open_shape;

void fb_use(void);
void fb_open(uint32_t corr, const fb_open_shape *shape);
void fb_edit(uint32_t corr, uint8_t edits, const fb_open_shape *shape);
void fb_comment(uint32_t corr, uint32_t comment, uint32_t request, uint16_t length);
void fb_status(uint32_t corr, uint32_t request, uint8_t status, const char *note);
void fb_rejected(uint32_t corr, uint16_t command, uint8_t reason);
void fb_text(uint16_t type, uint32_t corr, uint32_t owner, const char *text);
void fb_text_cut(uint16_t type, uint32_t corr, uint32_t owner, const char *text);
void fb_owner(uint8_t *owner, uint32_t number);
bool fb_converted(void);
const requests_book *fb_book(void);
void fb_long_text(char *text, uint32_t length, char letter);

#endif
