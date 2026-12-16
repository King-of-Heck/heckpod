#pragma once

#include <stdint.h>

#include "library/library.h"
#include "player.h"
#include "spoken_store.h"
#include "ui/list_view.h"
#include "ui/screen.h"
#include "ui/theme.h"

enum {
    RECENT_SPOTS_LABEL_CAPACITY = 16,
    RECENT_SPOTS_DETAIL_CAPACITY = 64
};

typedef struct RecentSpotsConfig {
    const Library *library;
    const Theme *theme;
    Player *player;
    SpokenStore *spoken;
} RecentSpotsConfig;

typedef struct RecentSpotsText {
    char label[RECENT_SPOTS_LABEL_CAPACITY];
    char detail[RECENT_SPOTS_DETAIL_CAPACITY];
} RecentSpotsText;

typedef struct RecentSpotsScreen {
    Screen screen;
    RecentSpotsConfig config;
    ListModel model;
    ListView list;
    uint16_t count;
    uint16_t chapters;
    Crumb crumbs[CRUMBS_PER_BOOK];
    RecentSpotsText text;
    RecentSpotsText *scratch;
    uint32_t now_ms;
} RecentSpotsScreen;

Screen *recent_spots_screen_init(RecentSpotsScreen *spots, RecentSpotsConfig config);
bool recent_spots_in_book(const Library *library, PlayerStatus status);
