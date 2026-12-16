#include "playback/crumbs.h"

#include "core/hash.h"

enum {
    VERSION = 1,
    MAGIC_SIZE = 4,
    VERSION_FIELD = 4,
    COUNT_FIELD = 6,
    RECORDS_FIELD = 12,
    BOOK_OFFSET = 0,
    TRACK_OFFSET = 4,
    POSITION_OFFSET = 8,
    CHAPTER_OFFSET = 12,
    CHECKSUM_SIZE = 4,
    BITS_PER_BYTE = 8
};

static const uint8_t MAGIC[MAGIC_SIZE] = {'E', 'M', 'C', 'R'};

static void put_u16(uint8_t *bytes, uint32_t offset, uint32_t value)
{
    bytes[offset] = (uint8_t)value;
    bytes[offset + 1] = (uint8_t)(value >> BITS_PER_BYTE);
}

static void put_u32(uint8_t *bytes, uint32_t offset, uint32_t value)
{
    put_u16(bytes, offset, value & 0xFFFFu);
    put_u16(bytes, offset + 2, value >> 16);
}

static uint16_t get_u16(const uint8_t *bytes, uint32_t offset)
{
    return (uint16_t)(bytes[offset] | bytes[offset + 1] << BITS_PER_BYTE);
}

static uint32_t get_u32(const uint8_t *bytes, uint32_t offset)
{
    return (uint32_t)get_u16(bytes, offset) | (uint32_t)get_u16(bytes, offset + 2) << 16;
}

void crumbs_clear(Crumbs *crumbs)
{
    crumbs->count = 0;
}

static void remove_at(Crumbs *crumbs, uint16_t index)
{
    for (uint16_t next = index; next + 1u < crumbs->count; next++) {
        crumbs->entries[next] = crumbs->entries[next + 1u];
    }
    crumbs->count--;
}

static bool near(Crumb old, Crumb crumb)
{
    uint32_t gap = old.position_ms > crumb.position_ms ? old.position_ms - crumb.position_ms
                                                       : crumb.position_ms - old.position_ms;
    return old.book_key == crumb.book_key && old.track_key == crumb.track_key &&
           gap < CRUMB_NEAR_MS;
}

static void forget_near(Crumbs *crumbs, Crumb crumb)
{
    for (uint16_t index = 0; index < crumbs->count;) {
        if (near(crumbs->entries[index], crumb)) {
            remove_at(crumbs, index);
        } else {
            index++;
        }
    }
}

static void trim_book(Crumbs *crumbs, uint32_t book_key)
{
    uint16_t kept = 0;
    for (uint16_t index = 0; index < crumbs->count;) {
        if (crumbs->entries[index].book_key == book_key && ++kept > CRUMBS_PER_BOOK) {
            remove_at(crumbs, index);
        } else {
            index++;
        }
    }
}

void crumbs_put(Crumbs *crumbs, Crumb crumb)
{
    forget_near(crumbs, crumb);
    if (crumbs->count == CRUMBS_CAPACITY) {
        crumbs->count--;
    }
    for (uint16_t index = crumbs->count; index > 0; index--) {
        crumbs->entries[index] = crumbs->entries[index - 1u];
    }
    crumbs->entries[0] = crumb;
    crumbs->count++;
    trim_book(crumbs, crumb.book_key);
}

uint16_t crumbs_for_book(const Crumbs *crumbs, uint32_t book_key, Crumb *found, uint16_t capacity)
{
    uint16_t count = 0;
    for (uint16_t index = 0; index < crumbs->count && count < capacity; index++) {
        if (crumbs->entries[index].book_key == book_key) {
            found[count++] = crumbs->entries[index];
        }
    }
    return count;
}

static void encode_record(Crumb crumb, uint8_t *record)
{
    put_u32(record, BOOK_OFFSET, crumb.book_key);
    put_u32(record, TRACK_OFFSET, crumb.track_key);
    put_u32(record, POSITION_OFFSET, crumb.position_ms);
    put_u16(record, CHAPTER_OFFSET, crumb.chapter);
    put_u16(record, CHAPTER_OFFSET + 2, 0);
}

uint32_t crumbs_encode(const Crumbs *crumbs, uint8_t *bytes)
{
    for (int index = 0; index < MAGIC_SIZE; index++) {
        bytes[index] = MAGIC[index];
    }
    put_u16(bytes, VERSION_FIELD, VERSION);
    put_u16(bytes, COUNT_FIELD, crumbs->count);
    put_u32(bytes, COUNT_FIELD + 2, 0);
    for (uint16_t index = 0; index < crumbs->count; index++) {
        encode_record(crumbs->entries[index],
                      bytes + RECORDS_FIELD + (uint32_t)index * CRUMB_RECORD_SIZE);
    }
    uint32_t checksum_field = RECORDS_FIELD + (uint32_t)crumbs->count * CRUMB_RECORD_SIZE;
    put_u32(bytes, checksum_field, hash_update(HASH_START, bytes, checksum_field));
    return checksum_field + CHECKSUM_SIZE;
}

static Crumb decode_record(const uint8_t *record)
{
    return (Crumb){.book_key = get_u32(record, BOOK_OFFSET),
                   .track_key = get_u32(record, TRACK_OFFSET),
                   .position_ms = get_u32(record, POSITION_OFFSET),
                   .chapter = get_u16(record, CHAPTER_OFFSET)};
}

static bool header_valid(const uint8_t *bytes, uint32_t length)
{
    if (length < RECORDS_FIELD + CHECKSUM_SIZE) {
        return false;
    }
    for (int index = 0; index < MAGIC_SIZE; index++) {
        if (bytes[index] != MAGIC[index]) {
            return false;
        }
    }
    uint32_t count = get_u16(bytes, COUNT_FIELD);
    return get_u16(bytes, VERSION_FIELD) == VERSION && count <= CRUMBS_CAPACITY &&
           length >= RECORDS_FIELD + count * CRUMB_RECORD_SIZE + CHECKSUM_SIZE;
}

bool crumbs_decode(const uint8_t *bytes, uint32_t length, Crumbs *crumbs)
{
    crumbs->count = 0;
    if (!header_valid(bytes, length)) {
        return false;
    }
    uint16_t count = get_u16(bytes, COUNT_FIELD);
    uint32_t checksum_field = RECORDS_FIELD + (uint32_t)count * CRUMB_RECORD_SIZE;
    if (get_u32(bytes, checksum_field) != hash_update(HASH_START, bytes, checksum_field)) {
        return false;
    }
    for (uint16_t index = 0; index < count; index++) {
        crumbs->entries[index] =
            decode_record(bytes + RECORDS_FIELD + (uint32_t)index * CRUMB_RECORD_SIZE);
    }
    crumbs->count = count;
    return true;
}
