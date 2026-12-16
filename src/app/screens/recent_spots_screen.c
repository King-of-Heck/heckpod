#include "recent_spots_screen.h"

#include <stdbool.h>

#include "core/format.h"
#include "core/i18n.h"
#include "core/string_builder.h"
#include "playback/spoken.h"
#include "ui/backdrop.h"
#include "ui/header.h"
#include "ui/label.h"
#include "ui/list_navigation.h"

enum {
    DETAIL_MAX_WIDTH = 140,
    NUMBER_CAPACITY = 8
};

bool recent_spots_in_book(const Library *library, PlayerStatus status)
{
    LibraryTrack record;
    char path[PLAYER_PATH_CAPACITY];
    return status.has_track && status.state != PLAYER_IDLE && status.spoken &&
           library_read_track(library, status.track, &record) &&
           library_read_string(library, record.path, path, sizeof path) &&
           spoken_kind_of(path) == SPOKEN_AUDIOBOOK;
}

static uint16_t chapter_total(const RecentSpotsScreen *spots)
{
    const Player *player = spots->config.player;
    LibraryTrack record;
    LibraryFolder folder;
    if (library_read_track(spots->config.library, player->track, &record) &&
        library_read_folder(spots->config.library, record.folder, &folder) &&
        folder.track_count > 1 && folder.subfolder_count == 0) {
        return folder.track_count;
    }
    return player->chapters.count;
}

static void describe_chapter(char *detail, uint16_t chapter, uint16_t total)
{
    char number[NUMBER_CAPACITY];
    char count[NUMBER_CAPACITY];
    StringBuilder number_digits = string_builder_make(number, sizeof number);
    StringBuilder count_digits = string_builder_make(count, sizeof count);
    string_builder_append_unsigned(&number_digits, (uint32_t)chapter + 1u);
    string_builder_append_unsigned(&count_digits, total);
    const char *arguments[] = {number, count};
    StringBuilder builder = string_builder_make(detail, RECENT_SPOTS_DETAIL_CAPACITY);
    i18n_format(&builder, STR_MENU_CHAPTER_PROGRESS, arguments, 2);
}

static void load_rows(RecentSpotsScreen *spots)
{
    PlayerStatus status = player_status(spots->config.player);
    spots->count = 0;
    spots->chapters = 0;
    if (!recent_spots_in_book(spots->config.library, status)) {
        return;
    }
    spots->count =
        spoken_store_crumbs(spots->config.spoken, status.track, spots->crumbs, CRUMBS_PER_BOOK);
    spots->chapters = chapter_total(spots);
}

static int row_count(const void *context)
{
    const RecentSpotsScreen *spots = context;
    return spots->count;
}

static const char *row_label(const void *context, int index)
{
    const RecentSpotsScreen *spots = context;
    if (index < 0 || index >= spots->count) {
        return "";
    }
    format_duration(spots->crumbs[index].position_ms, spots->scratch->label,
                    RECENT_SPOTS_LABEL_CAPACITY);
    return spots->scratch->label;
}

static const char *row_detail(const void *context, int index)
{
    const RecentSpotsScreen *spots = context;
    if (index < 0 || index >= spots->count || spots->chapters < 2 ||
        spots->crumbs[index].chapter >= spots->chapters) {
        return NULL;
    }
    describe_chapter(spots->scratch->detail, spots->crumbs[index].chapter, spots->chapters);
    return spots->scratch->detail;
}

static ScreenAction select_row(void *context, int index)
{
    RecentSpotsScreen *spots = context;
    if (index >= 0 && index < spots->count) {
        (void)spoken_store_go_to(spots->config.spoken, spots->config.player, spots->crumbs[index]);
    }
    return screen_action_pop();
}

static ScreenAction handle_key(void *context, KeyEvent event, uint32_t now_ms)
{
    RecentSpotsScreen *spots = context;
    spots->now_ms = now_ms;
    ListSelection selection = {.select = select_row, .hold = NULL, .context = spots};
    return list_navigation_handle(&spots->list, event, now_ms, selection);
}

static void enter(void *context, uint32_t now_ms)
{
    RecentSpotsScreen *spots = context;
    spots->now_ms = now_ms;
    load_rows(spots);
    list_view_init(&spots->list, &spots->model, spots->config.theme, now_ms);
}

static void update(void *context, uint32_t now_ms)
{
    RecentSpotsScreen *spots = context;
    spots->now_ms = now_ms;
}

static void draw(void *context, Canvas *canvas)
{
    const RecentSpotsScreen *spots = context;
    const Theme *theme = spots->config.theme;
    Rect content = theme_content_area(theme);
    header_draw(canvas, theme, i18n_text(STR_MENU_RECENT_SPOTS));
    if (spots->count == 0) {
        TextStyle style = {.font = theme->fonts.body, .color = theme->colors->text_secondary};
        backdrop_paint(canvas, theme, content);
        const char *message = i18n_text(STR_MENU_NO_RECENT_SPOTS);
        Rect area = label_centered_area(style.font, content, message);
        label_draw(canvas, style, (Label){.area = area, .text = message});
        return;
    }
    list_view_draw(&spots->list, canvas, content, spots->now_ms);
}

Screen *recent_spots_screen_init(RecentSpotsScreen *spots, RecentSpotsConfig config)
{
    spots->config = config;
    spots->count = 0;
    spots->chapters = 0;
    spots->scratch = &spots->text;
    spots->now_ms = 0;
    spots->model = (ListModel){.context = spots,
                               .count = row_count,
                               .label = row_label,
                               .detail = row_detail,
                               .detail_max_width = DETAIL_MAX_WIDTH};
    list_view_init(&spots->list, &spots->model, config.theme, 0);
    spots->screen = (Screen){
        .title = i18n_text(STR_MENU_RECENT_SPOTS),
        .context = spots,
        .enter = enter,
        .handle_key = handle_key,
        .update = update,
        .draw = draw,
    };
    return &spots->screen;
}
