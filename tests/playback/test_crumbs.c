#include "check.h"
#include "playback/crumbs.h"

enum {
    BOOK = 7,
    OTHER_BOOK = 8,
    TRACK = 70,
    OTHER_TRACK = 71
};

static Crumbs crumbs;
static uint8_t bytes[CRUMBS_FILE_CAPACITY];

static Crumb crumb(uint32_t book, uint32_t track, uint32_t position_ms)
{
    return (Crumb){.book_key = book, .track_key = track, .position_ms = position_ms, .chapter = 3};
}

static Crumbs *empty(void)
{
    crumbs_clear(&crumbs);
    return &crumbs;
}

static uint16_t book_crumbs(uint32_t book, Crumb *found)
{
    return crumbs_for_book(&crumbs, book, found, CRUMBS_PER_BOOK);
}

static void a_new_list_has_no_crumbs(void)
{
    Crumb found[CRUMBS_PER_BOOK];
    empty();
    CHECK_EQUAL(0, book_crumbs(BOOK, found));
}

static void a_book_lists_its_own_crumbs_newest_first(void)
{
    Crumbs *list = empty();
    crumbs_put(list, crumb(BOOK, TRACK, 100000));
    crumbs_put(list, crumb(OTHER_BOOK, TRACK, 200000));
    crumbs_put(list, crumb(BOOK, TRACK, 300000));
    Crumb found[CRUMBS_PER_BOOK];
    CHECK_EQUAL(2, book_crumbs(BOOK, found));
    CHECK_EQUAL(300000, found[0].position_ms);
    CHECK_EQUAL(100000, found[1].position_ms);
    CHECK_EQUAL(3, found[0].chapter);
    CHECK_EQUAL(TRACK, found[0].track_key);
}

static void a_crumb_close_to_an_older_one_replaces_it(void)
{
    Crumbs *list = empty();
    crumbs_put(list, crumb(BOOK, TRACK, 100000));
    crumbs_put(list, crumb(BOOK, TRACK, 500000));
    crumbs_put(list, crumb(BOOK, TRACK, 100000 + CRUMB_NEAR_MS - 1));
    Crumb found[CRUMBS_PER_BOOK];
    CHECK_EQUAL(2, book_crumbs(BOOK, found));
    CHECK_EQUAL(100000 + CRUMB_NEAR_MS - 1, found[0].position_ms);
    CHECK_EQUAL(500000, found[1].position_ms);
}

static void the_same_time_in_another_chapter_is_a_new_crumb(void)
{
    Crumbs *list = empty();
    crumbs_put(list, crumb(BOOK, TRACK, 100000));
    crumbs_put(list, crumb(BOOK, OTHER_TRACK, 100000));
    Crumb found[CRUMBS_PER_BOOK];
    CHECK_EQUAL(2, book_crumbs(BOOK, found));
}

static void a_book_keeps_only_its_newest_crumbs(void)
{
    Crumbs *list = empty();
    crumbs_put(list, crumb(OTHER_BOOK, TRACK, 0));
    for (uint32_t index = 0; index < CRUMBS_PER_BOOK + 2; index++) {
        crumbs_put(list, crumb(BOOK, TRACK, index * 2 * CRUMB_NEAR_MS));
    }
    Crumb found[CRUMBS_PER_BOOK];
    CHECK_EQUAL(CRUMBS_PER_BOOK, book_crumbs(BOOK, found));
    CHECK_EQUAL((CRUMBS_PER_BOOK + 1) * 2 * CRUMB_NEAR_MS, found[0].position_ms);
    CHECK_EQUAL(2 * 2 * CRUMB_NEAR_MS, found[CRUMBS_PER_BOOK - 1].position_ms);
    CHECK_EQUAL(1, book_crumbs(OTHER_BOOK, found));
}

static void a_full_list_forgets_the_oldest_crumb(void)
{
    Crumbs *list = empty();
    for (uint32_t book = 0; book < CRUMBS_CAPACITY + 1; book++) {
        crumbs_put(list, crumb(1000 + book, TRACK, 0));
    }
    Crumb found[CRUMBS_PER_BOOK];
    CHECK_EQUAL(CRUMBS_CAPACITY, list->count);
    CHECK_EQUAL(0, book_crumbs(1000, found));
    CHECK_EQUAL(1, book_crumbs(1000 + CRUMBS_CAPACITY, found));
}

static void crumbs_survive_a_round_trip(void)
{
    Crumbs *list = empty();
    crumbs_put(list, crumb(BOOK, TRACK, 100000));
    crumbs_put(list, crumb(OTHER_BOOK, OTHER_TRACK, 200000));
    uint32_t length = crumbs_encode(list, bytes);
    Crumbs decoded;
    CHECK(crumbs_decode(bytes, length, &decoded));
    CHECK_EQUAL(2, decoded.count);
    CHECK_EQUAL(OTHER_BOOK, decoded.entries[0].book_key);
    CHECK_EQUAL(OTHER_TRACK, decoded.entries[0].track_key);
    CHECK_EQUAL(200000, decoded.entries[0].position_ms);
    CHECK_EQUAL(3, decoded.entries[0].chapter);
    CHECK_EQUAL(BOOK, decoded.entries[1].book_key);
}

static void a_damaged_file_reads_as_empty(void)
{
    Crumbs *list = empty();
    crumbs_put(list, crumb(BOOK, TRACK, 100000));
    uint32_t length = crumbs_encode(list, bytes);
    bytes[length - 6] ^= 0xFF;
    Crumbs decoded;
    CHECK(!crumbs_decode(bytes, length, &decoded));
    CHECK_EQUAL(0, decoded.count);
    CHECK(!crumbs_decode(bytes, 3, &decoded));
}

int main(void)
{
    static const TestCase cases[] = {
        TEST_CASE(a_new_list_has_no_crumbs),
        TEST_CASE(a_book_lists_its_own_crumbs_newest_first),
        TEST_CASE(a_crumb_close_to_an_older_one_replaces_it),
        TEST_CASE(the_same_time_in_another_chapter_is_a_new_crumb),
        TEST_CASE(a_book_keeps_only_its_newest_crumbs),
        TEST_CASE(a_full_list_forgets_the_oldest_crumb),
        TEST_CASE(crumbs_survive_a_round_trip),
        TEST_CASE(a_damaged_file_reads_as_empty),
    };
    return test_run_all(cases, TEST_CASE_COUNT(cases));
}
