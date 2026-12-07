#ifndef SYSTEMS_MONEY_BOOKS_RECON_TESTS_RECON_WORLD_H
#define SYSTEMS_MONEY_BOOKS_RECON_TESTS_RECON_WORLD_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/books/recon/recon.h"

enum {
    WORLD_PERSON = 61,
    WORLD_EUR = 978,
    WORLD_BGN = 975,
    WORLD_USD = 840,
    WORLD_MAIN = 1,
    WORLD_LEVA = 2,
    WORLD_DOLLAR = 3,
    WORLD_WALLET = 4,
    WORLD_LINES = 1024,
    WORLD_NOTHING = 100,
    WORLD_ACCEPTED = 101
};

static const int64_t WORLD_SECONDS = 1793966400;

recon_matches *world_book(void);
const recon_reads *world_reads(void);
money_invoices_slice *recon_world_invoices(void);
recon_closed *world_closed(void);
int32_t recon_world_day(const char *text);
void world_setup(void);
bool world_transit_agrees(void);

uint32_t world_line(uint8_t account, const char *day, int64_t amount);
bool world_void_line(uint32_t line);
recon_line world_line_facts(uint32_t line);
uint32_t world_lines(void);
uint32_t world_cash(const char *night, uint8_t direction, int32_t amount);
uint32_t world_correction(const char *night, uint8_t direction, int32_t amount);
void world_void_cash(uint32_t entry);
uint32_t world_invoice(uint8_t kind, int32_t gross, uint16_t currency);
uint32_t recon_world_request(int32_t amount, uint8_t status);
void world_link(uint32_t invoice, uint32_t request);
bool recon_world_close_month(const char *month_first);
bool world_reopen_month(const char *month_first);

books_recon_member_added world_member(uint32_t match, uint8_t kind, uint32_t ref, int64_t amount);
books_recon_member_added world_reason(uint32_t match, uint8_t reason, int64_t amount);
recon_candidate world_candidate(const books_recon_member_added *member, const char *note);
uint8_t world_add(const books_recon_member_added *member);
uint8_t world_add_note(const books_recon_member_added *member, const char *note);
uint8_t world_dissolve(uint32_t match, const char *why);
uint8_t world_dissolve_as(const recon_dissolving *dissolving);
recon_dissolving world_dissolving(uint32_t match, const char *why);

void world_fold_member(const books_recon_member_added *member, const char *note);
void world_fold_dissolved(const books_recon_dissolved *dissolved, const char *why);
void world_fold_text(uint32_t match, uint8_t field, const char *text);
void world_fold_rejected(const books_recon_rejected *rejected);

void world_log_start(void);
void world_log_stop(void);
void world_log_put(uint16_t kind, const void *fixed, uint32_t fixed_len, ev_bytes tail);
uint32_t world_log_count(void);
bool world_log_entry(uint32_t index, ev_head *head, const unsigned char **payload);

#endif
