#pragma once

#include <stdbool.h>
#include <stdint.h>

enum {
    CRUMBS_CAPACITY = 32,
    CRUMBS_PER_BOOK = 8,
    CRUMB_RECORD_SIZE = 16,
    CRUMBS_FILE_CAPACITY = 12 + CRUMBS_CAPACITY * CRUMB_RECORD_SIZE + 4,
    CRUMB_NEAR_MS = 30000
};

typedef struct Crumb {
    uint32_t book_key;
    uint32_t track_key;
    uint32_t position_ms;
    uint16_t chapter;
} Crumb;

typedef struct Crumbs {
    Crumb entries[CRUMBS_CAPACITY];
    uint16_t count;
} Crumbs;

void crumbs_clear(Crumbs *crumbs);
void crumbs_put(Crumbs *crumbs, Crumb crumb);
uint16_t crumbs_for_book(const Crumbs *crumbs, uint32_t book_key, Crumb *found, uint16_t capacity);
uint32_t crumbs_encode(const Crumbs *crumbs, uint8_t *bytes);
bool crumbs_decode(const uint8_t *bytes, uint32_t length, Crumbs *crumbs);
