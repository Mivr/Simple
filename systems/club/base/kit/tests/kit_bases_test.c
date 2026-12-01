#include "ctest/ctest.h"
#include "systems/club/base/kit/kit.h"

enum { BASE_SPAN = 0x0100, ROOT_SPAN = 0x0100 };

static const uint16_t k_bases[] = {
    CLUB_BASE_CALENDAR, CLUB_BASE_PEOPLE, CLUB_BASE_FEEDBACK, CLUB_BASE_RESERVATIONS, CLUB_BASE_MONEY,
    CLUB_BASE_STAFF,    CLUB_BASE_POS,    CLUB_BASE_ICASH,    CLUB_BASE_D1,           CLUB_BASE_ACCESS,
    CLUB_BASE_NOTIFY,   CLUB_BASE_BANK,   CLUB_BASE_VIVA,     CLUB_BASE_INVOICES,     CLUB_BASE_ROOT,
    CLUB_BASE_BOOKS,
};

static const uint8_t k_slices[] = {
    CLUB_SLICE_CALENDAR, CLUB_SLICE_PEOPLE, CLUB_SLICE_FEEDBACK, CLUB_SLICE_RESERVATIONS, CLUB_SLICE_MONEY,
    CLUB_SLICE_STAFF,    CLUB_SLICE_POS,    CLUB_SLICE_ICASH,    CLUB_SLICE_D1,           CLUB_SLICE_ACCESS,
    CLUB_SLICE_NOTIFY,   CLUB_SLICE_BANK,   CLUB_SLICE_VIVA,     CLUB_SLICE_INVOICES,     CLUB_SLICE_BOOKS,
    CLUB_SLICE_ROOT,
};

enum { N_BASES = sizeof k_bases / sizeof k_bases[0], N_SLICES = sizeof k_slices / sizeof k_slices[0] };

static bool ranges_overlap(unsigned first, unsigned second, unsigned span) {
    return first < second + span && second < first + span;
}

static void t_books_types_start_at_0x1000_right_after_the_root_range(ctest_t *t) {
    CHECK_EQ_U64(t, CLUB_BASE_BOOKS, 0x1000);
    CHECK_EQ_U64(t, CLUB_BASE_BOOKS, CLUB_BASE_ROOT + ROOT_SPAN);
}

static void t_books_slices_are_56_to_59_just_below_the_root_slices(ctest_t *t) {
    CHECK_EQ_U64(t, CLUB_SLICE_BOOKS, 56);
    CHECK_EQ_U64(t, CLUB_SLICE_BOOKS + CLUB_SLICES_PER_SUBSYSTEM, CLUB_SLICE_ROOT);
}

static void t_no_two_subsystems_share_a_type_range(ctest_t *t) {
    size_t later, earlier;
    for (later = 0; later < N_BASES; later++) {
        CHECK_EQ_U64(t, k_bases[later] % BASE_SPAN, 0);
        for (earlier = 0; earlier < later; earlier++) {
            CHECK(t, !ranges_overlap(k_bases[later], k_bases[earlier], BASE_SPAN));
        }
    }
}

static void t_no_two_subsystems_share_a_slice_and_all_fit_the_slice_ids(ctest_t *t) {
    size_t later, earlier;
    for (later = 0; later < N_SLICES; later++) {
        CHECK_EQ_U64(t, k_slices[later] % CLUB_SLICES_PER_SUBSYSTEM, 0);
        CHECK(t, k_slices[later] + CLUB_SLICES_PER_SUBSYSTEM <= CLUB_SLICE_IDS);
        for (earlier = 0; earlier < later; earlier++) {
            CHECK(t, !ranges_overlap(k_slices[later], k_slices[earlier], CLUB_SLICES_PER_SUBSYSTEM));
        }
    }
}

static void t_every_slice_id_belongs_to_one_subsystem(ctest_t *t) {
    CHECK_EQ_U64(t, N_SLICES * CLUB_SLICES_PER_SUBSYSTEM, CLUB_SLICE_IDS);
}

CTEST_SUITE("kit_bases",
    {"books_types_start_at_0x1000_right_after_the_root_range",
     t_books_types_start_at_0x1000_right_after_the_root_range},
    {"books_slices_are_56_to_59_just_below_the_root_slices", t_books_slices_are_56_to_59_just_below_the_root_slices},
    {"no_two_subsystems_share_a_type_range", t_no_two_subsystems_share_a_type_range},
    {"no_two_subsystems_share_a_slice_and_all_fit_the_slice_ids",
     t_no_two_subsystems_share_a_slice_and_all_fit_the_slice_ids},
    {"every_slice_id_belongs_to_one_subsystem", t_every_slice_id_belongs_to_one_subsystem})
