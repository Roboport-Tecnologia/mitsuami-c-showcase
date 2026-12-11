/* Table, as mitsuami's examples/table.rs:
   - files under column headers: a lane, Name (with an icon, taking the
     room left), Size, Kind and Modified;
   - press a header to sort by it; again, the other way round. Kind has no
     sort key, so its header doesn't sort. The app sorts the data: the
     header shows how;
   - select one or several rows, activate one, add and remove rows, and
     scroll to the last;
   - the lane is drawn by the app, as a Git client draws its commit graph:
     a line through every row and a dot in the kind's colour. Its cells
     fill their rows, so the line joins from row to row.
   - a raw platform setting: GTK's column separators, on this page's one
     table rather than a second one, as the Rust page has. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pages.h"
#include "ui.h"

static const char *const extensions[] = {"txt", "png", "pdf", "zip"};
static const char *const kinds[] = {"Plain Text", "PNG Image", "PDF Document", "ZIP Archive"};
/* Each kind's dot in the lane. */
static const uint32_t kind_colors[] = {0x3278e6, 0x32aa50, 0xe63c3c, 0xf0961e};

#define MAX_FILES 400

typedef struct {
    unsigned id;
    unsigned long long size;
    unsigned modified;
} File;

static File file(unsigned id)
{
    File f = {id, ((unsigned long long)id * 7919 % 5000) * 1024 + 300, id * 13 % 40};
    return f;
}

static void human_size(unsigned long long bytes, char *out, size_t size)
{
    if (bytes < 1000)
        snprintf(out, size, "%llu bytes", bytes);
    else if (bytes < 1000000)
        snprintf(out, size, "%.0f KB", bytes / 1e3);
    else
        snprintf(out, size, "%.1f MB", bytes / 1e6);
}

enum { LANE, NAME, SIZE, KIND, MODIFIED };
static const char *const by_names[] = {"", "Name", "Size", "", "Modified"};

static struct {
    File files[MAX_FILES];
    size_t count;
    unsigned next;
    size_t sort_column;
    bool descending;
    char activated[64];
    char keys[MAX_FILES][12];
    uint32_t table, remove, caption;
} play;

static int compare(const void *a, const void *b)
{
    const File *x = a, *y = b;
    long long d = 0;
    if (play.sort_column == SIZE)
        d = (long long)x->size - (long long)y->size;
    else if (play.sort_column == MODIFIED)
        d = (long long)x->modified - (long long)y->modified;
    if (d == 0)
        d = (long long)x->id - (long long)y->id;
    if (play.descending)
        d = -d;
    return d < 0 ? -1 : d > 0;
}

static File *find(unsigned id)
{
    for (size_t i = 0; i < play.count; i++)
        if (play.files[i].id == id)
            return &play.files[i];
    return NULL;
}

/* Sorted as the header shows. */
static void show(void)
{
    qsort(play.files, play.count, sizeof(File), compare);
    const char *keys[MAX_FILES];
    for (size_t i = 0; i < play.count; i++) {
        snprintf(play.keys[i], sizeof play.keys[i], "%u", play.files[i].id);
        keys[i] = play.keys[i];
    }
    ui_list_set_keys(play.table, keys, play.count);
    size_t selected = mitsuami_list_selected_count(play.table);
    ui_set_bool(play.remove, MITSUAMI_BOOL_PROP_ENABLED, selected > 0);
    char text[256];
    snprintf(text, sizeof text, "Sorted by %s, %s; %zu of %zu selected; last activated: %s", by_names[play.sort_column],
             play.descending ? "Descending" : "Ascending", selected, play.count, play.activated);
    ui_set_text(play.caption, MITSUAMI_TEXT_PROP_TEXT, text);
}

static MitsuamiColor color(uint32_t semantic, uint32_t rgb)
{
    MitsuamiColor c = {semantic, (uint8_t)(rgb >> 16), (uint8_t)(rgb >> 8), (uint8_t)rgb, 255};
    return c;
}

/* A lane through the rows, drawn to the cell's size: the row is as high as
   the platform makes it. */
static void draw_lane(void *user, uint32_t node, MitsuamiCanvas *canvas, float width, float height)
{
    (void)node;
    uint32_t rgb = kind_colors[(uintptr_t)user];
    float x = width / 2, d = 8;
    mitsuami_canvas_rect(canvas, x - 1, 0, 2, height, 0, 0, color(1, 0));
    mitsuami_canvas_ellipse(canvas, x - d / 2, height / 2 - d / 2, d, d, 0, color(9, rgb));
}

static uint32_t cell(const char *text, bool end)
{
    uint32_t id = ui_text(text);
    ui_set_number(id, MITSUAMI_NUMBER_PROP_MAX_LINES, 1);
    if (end)
        ui_set_enum(id, MITSUAMI_ENUM_PROP_TEXT_ALIGN, 2);
    return id;
}

static uint32_t build_cell(void *user, uint32_t table, const uint8_t *key, size_t len, size_t column)
{
    (void)user;
    (void)table;
    char id_text[16];
    snprintf(id_text, sizeof id_text, "%.*s", (int)len, (const char *)key);
    File *f = find((unsigned)strtoul(id_text, NULL, 10));
    if (!f)
        return 0;
    size_t kind = f->id % 4;
    char text[64];
    switch (column) {
    case LANE: {
        MitsuamiDrawnCallbacks callbacks = {draw_lane, (void *)(uintptr_t)kind};
        uint32_t lane = ui_node(mitsuami_create_drawn(mitsuami_str("Lane"), callbacks, 16, 16), "drawn");
        ui_check(mitsuami_drawn_set_semantics(lane, 1, mitsuami_str(""), 0), "semantics");
        return lane;
    }
    case NAME: {
        uint32_t row = ui_row(SP_SM);
        uint32_t icon = ui_create(MITSUAMI_KIND_ICON);
        bool image = kind == 1;
        ui_set_text(icon, MITSUAMI_TEXT_PROP_ICON,
                    image ? UI_ICON("photo", "image-x-generic", "\xEE\xAE\x9F")
                          : UI_ICON("doc", "text-x-generic", "\xEE\xA2\xA5"));
        snprintf(text, sizeof text, "File %u.%s", f->id, extensions[kind]);
        uint32_t name = cell(text, false);
        ui_check(mitsuami_set_grow(name, 1), "grow");
        ui_check(mitsuami_set_shrink(name, 1), "shrink");
        ui_check(mitsuami_set_basis(name, mitsuami_px(0)), "basis");
        ui_add(row, icon, name, 0);
        return row;
    }
    case SIZE:
        human_size(f->size, text, sizeof text);
        return cell(text, true);
    case KIND:
        return cell(kinds[kind], false);
    default:
        if (f->modified == 0)
            snprintf(text, sizeof text, "Today");
        else if (f->modified == 1)
            snprintf(text, sizeof text, "Yesterday");
        else
            snprintf(text, sizeof text, "%u days ago", f->modified);
        return cell(text, false);
    }
}

static void release_cell(void *user, uint32_t table, uint32_t node)
{
    (void)user;
    (void)table;
    (void)node;
}

static void selection_changed(void *user, uint32_t table)
{
    (void)user;
    (void)table;
    show();
}

static void activated(void *user, uint32_t table, const uint8_t *key, size_t len)
{
    (void)user;
    (void)table;
    char id_text[16];
    snprintf(id_text, sizeof id_text, "%.*s", (int)len, (const char *)key);
    unsigned id = (unsigned)strtoul(id_text, NULL, 10);
    snprintf(play.activated, sizeof play.activated, "File %u.%s", id, extensions[id % 4]);
    show();
}

static void sorted(void *user, uint32_t table, size_t column, bool descending)
{
    (void)user;
    (void)table;
    play.sort_column = column;
    play.descending = descending;
    show();
}

enum { ADD, REMOVE, SCROLL, SEVERAL };

static void play_event(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)node;
    uintptr_t which = (uintptr_t)user;
    if (which == SEVERAL) {
        if (event->kind == MITSUAMI_EVENT_KIND_CHANGED)
            ui_set_enum(play.table, MITSUAMI_ENUM_PROP_SELECTION_MODE, event->flag ? 2 : 1);
        return;
    }
    if (event->kind != MITSUAMI_EVENT_KIND_CLICK)
        return;
    if (which == ADD && play.count < MAX_FILES) {
        unsigned id = play.next++;
        play.files[play.count++] = file(id);
        show();
        char key[12];
        snprintf(key, sizeof key, "%u", id);
        MitsuamiStr selected = mitsuami_str(key);
        ui_check(mitsuami_list_set_selected(play.table, &selected, 1), "selection");
    } else if (which == REMOVE) {
        char buf[4096];
        const char *gone[MAX_FILES];
        size_t n = ui_list_selected(play.table, buf, sizeof buf, gone, MAX_FILES), kept = 0;
        for (size_t i = 0; i < play.count; i++) {
            bool doomed = false;
            for (size_t j = 0; j < n; j++)
                doomed |= strtoul(gone[j], NULL, 10) == play.files[i].id;
            if (!doomed)
                play.files[kept++] = play.files[i];
        }
        play.count = kept;
        ui_check(mitsuami_list_set_selected(play.table, NULL, 0), "selection");
    } else if (which == SCROLL && play.count) {
        ui_check(mitsuami_list_scroll_to(play.table, mitsuami_str(play.keys[play.count - 1])), "scroll");
        return;
    }
    show();
}

uint32_t page_table(void)
{
    play.count = 0;
    for (unsigned id = 0; id < 200; id++)
        play.files[play.count++] = file(id);
    play.next = 200;
    play.sort_column = NAME;
    play.descending = false;
    snprintf(play.activated, sizeof play.activated, "none");

    /* WinUI's header pads its title more, and keeps room for the sort
       glyph. */
#ifdef _WIN32
    float lane = 72;
#else
    float lane = 44;
#endif
    MitsuamiTableColumn columns[] = {
        {mitsuami_str("Lane"), lane, false, false, true},
        {mitsuami_str("Name"), 0, true, true, false},
        {mitsuami_str("Size"), 80, false, true, false},
        {mitsuami_str("Kind"), 110, false, false, false},
        {mitsuami_str("Modified"), 100, false, true, false},
    };
    MitsuamiTableCallbacks callbacks;
    memset(&callbacks, 0, sizeof callbacks);
    callbacks.build_cell = build_cell;
    callbacks.release_cell = release_cell;
    callbacks.selection_changed = selection_changed;
    callbacks.activated = activated;
    callbacks.sorted = sorted;
    play.table = ui_node(mitsuami_create_table(callbacks, columns, UI_LEN(columns)), "table");
    ui_check(mitsuami_table_set_sort(play.table, NAME, false), "sort");
    ui_set_enum(play.table, MITSUAMI_ENUM_PROP_SELECTION_MODE, 2);
    ui_set_enum(play.table, MITSUAMI_ENUM_PROP_LIST_STYLE, 2);
    ui_check(mitsuami_set_size(play.table, mitsuami_auto(), mitsuami_px(300)), "size");
    ui_check(mitsuami_set_grow(play.table, 1), "grow");

    uint32_t page = ui_page();
    uint32_t section = ui_section("Files");
    ui_check(mitsuami_set_grow(section, 1), "grow");
    uint32_t buttons = ui_row(SP_SM);
    play.remove = ui_button("Remove selected", play_event, (void *)REMOVE);
    uint32_t several = ui_labelled(MITSUAMI_KIND_SWITCH, "Select several");
    ui_set_bool(several, MITSUAMI_BOOL_PROP_CHECKED, true);
    ui_on(several, play_event, (void *)SEVERAL);
    ui_add(buttons, ui_button("Add", play_event, (void *)ADD), play.remove,
           ui_button("Scroll to last", play_event, (void *)SCROLL), ui_text("Select several"), several, 0);
    play.caption = ui_caption("");
    show();
    bool gtk = ui_gtk_set_int(play.table, "gtk_column_view_set_show_column_separators", 1);
    ui_add(section, buttons, play.table, play.caption,
           ui_caption(gtk ? "A platform option, GTK: show-column-separators draws a line between columns."
                          : "A platform option: this port sets one on GTK only."),
           0);
    ui_add(page, section, 0);
    return page;
}
