/* Dragging files out, as mitsuami's examples/file_drag.rs:
   - the page makes a few files and a folder in a folder of its own and
     lists them, in a list and in a table. Drag a row to the file manager,
     the desktop or another app: it gets a copy of the file. Select several
     and drag one of them to drag them all;
   - "Notes (no file)" has no file, so it doesn't drag;
   - dragging isn't reachable from the keyboard or a screen reader, so
     Copy Paths puts the selection's paths on the clipboard. */

#if !defined(_WIN32)
#define _POSIX_C_SOURCE 200809L
#include <sys/stat.h>
#else
#include <direct.h>
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pages.h"
#include "ui.h"

static const struct {
    const char *name, *kind;
    bool file, folder;
} items[] = {
    {"Report.txt", "Plain text", true, false},   {"Budget.csv", "CSV document", true, false},
    {"Draft.md", "Markdown", true, false},       {"Holiday photos", "Folder", true, true},
    {"Notes (no file)", "Nothing to drag", false, false},
};
#define ITEMS UI_LEN(items)

static struct {
    char folder[1024];
    char paths[ITEMS][1300];
    uint32_t list, table, copy, status;
} drag;

static void make_folder(const char *path)
{
#if defined(_WIN32)
    _mkdir(path);
#else
    mkdir(path, 0700);
#endif
}

/* The items, their files made if missing. */
static void make_items(void)
{
#if defined(_WIN32)
    const char *base = getenv("TEMP");
#elif defined(__APPLE__)
    const char *base = getenv("TMPDIR");
#else
    const char *cache = getenv("XDG_CACHE_HOME"), *home = getenv("HOME");
    char base_buf[900];
    if (cache && cache[0] == '/')
        snprintf(base_buf, sizeof base_buf, "%s", cache);
    else
        snprintf(base_buf, sizeof base_buf, "%s/.cache", home ? home : "");
    const char *base = base_buf;
#endif
    snprintf(drag.folder, sizeof drag.folder, "%s/mitsuami drag example", base ? base : ".");
    make_folder(drag.folder);
    for (size_t i = 0; i < ITEMS; i++) {
        snprintf(drag.paths[i], sizeof drag.paths[i], "%s/%s", drag.folder, items[i].name);
        if (!items[i].file)
            continue;
        if (items[i].folder) {
            make_folder(drag.paths[i]);
            continue;
        }
        FILE *file = fopen(drag.paths[i], "r");
        if (file) {
            fclose(file);
            continue;
        }
        file = fopen(drag.paths[i], "w");
        if (file) {
            fprintf(file, "This is %s, dragged out of mitsuami.\n", items[i].name);
            fclose(file);
        }
    }
}

/* Every row's key, and the files of those that have one. */
static void set_rows(uint32_t list)
{
    const char *keys[ITEMS];
    MitsuamiStr file_keys[ITEMS], paths[ITEMS];
    size_t files = 0;
    for (size_t i = 0; i < ITEMS; i++) {
        keys[i] = items[i].name;
        if (items[i].file) {
            file_keys[files] = mitsuami_str(items[i].name);
            paths[files++] = mitsuami_str(drag.paths[i]);
        }
    }
    ui_list_set_keys(list, keys, ITEMS);
    ui_check(mitsuami_list_set_row_files(list, file_keys, paths, files), "row files");
}

static uint32_t item_row(void *user, uint32_t list, const char *key)
{
    (void)user;
    (void)list;
    uint32_t row = ui_row(SP_NONE);
    MitsuamiLength x = mitsuami_spacing(SP_MD), y = mitsuami_spacing(SP_XS);
    ui_check(mitsuami_set_padding(row, y, x, y, x), "padding");
    ui_add(row, ui_text(key), 0);
    return row;
}

static void selection_changed(void *user, uint32_t list)
{
    (void)user;
    ui_set_bool(drag.copy, MITSUAMI_BOOL_PROP_ENABLED, mitsuami_list_selected_count(list) > 0);
}

static const UiList list_spec = {item_row, selection_changed, NULL, NULL};

static void copy_paths(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)user;
    (void)node;
    if (event->kind != MITSUAMI_EVENT_KIND_CLICK)
        return;
    char buf[1024], text[ITEMS * 1300] = "";
    const char *chosen[ITEMS];
    size_t n = ui_list_selected(drag.list, buf, sizeof buf, chosen, ITEMS), count = 0;
    for (size_t i = 0; i < ITEMS; i++) {
        bool picked = false;
        for (size_t j = 0; j < n; j++)
            picked |= strcmp(chosen[j], items[i].name) == 0;
        if (!picked || !items[i].file)
            continue;
        if (count++)
            strncat(text, "\n", sizeof text - strlen(text) - 1);
        strncat(text, drag.paths[i], sizeof text - strlen(text) - 1);
    }
    bool written = mitsuami_set_clipboard_text(mitsuami_str(text));
    char status[64];
    snprintf(status, sizeof status, written ? "Copied %zu path(s)." : "Couldn't copy.", count);
    ui_set_text(drag.status, MITSUAMI_TEXT_PROP_TEXT, status);
}

static uint32_t build_cell(void *user, uint32_t table, const uint8_t *key, size_t len, size_t column)
{
    (void)user;
    (void)table;
    for (size_t i = 0; i < ITEMS; i++)
        if (strlen(items[i].name) == len && memcmp(items[i].name, key, len) == 0)
            return ui_text(column == 0 ? items[i].name : items[i].kind);
    return 0;
}

static void release_cell(void *user, uint32_t table, uint32_t node)
{
    (void)user;
    (void)table;
    (void)node;
}

static void no_selection(void *user, uint32_t table)
{
    (void)user;
    (void)table;
}

static void no_activation(void *user, uint32_t table, const uint8_t *key, size_t len)
{
    (void)user;
    (void)table;
    (void)key;
    (void)len;
}

static void no_sort(void *user, uint32_t table, size_t column, bool descending)
{
    (void)user;
    (void)table;
    (void)column;
    (void)descending;
}

uint32_t page_file_drag(void)
{
    make_items();
    uint32_t page = ui_column(SP_MD);
    ui_padding(page, SP_XL);
    char in[1100];
    snprintf(in, sizeof in, "In %s", drag.folder);
    uint32_t where = ui_text(in);
    ui_check(mitsuami_set_color(where, MITSUAMI_COLOR_PROP_TEXT_COLOR, 1, 0, 0, 0, 0), "colour");

    drag.list = ui_list(&list_spec);
    ui_set_enum(drag.list, MITSUAMI_ENUM_PROP_SELECTION_MODE, 2);
    ui_set_enum(drag.list, MITSUAMI_ENUM_PROP_LIST_STYLE, 2);
    ui_check(mitsuami_set_size(drag.list, mitsuami_auto(), mitsuami_px(150)), "size");
    set_rows(drag.list);

    uint32_t copy_row = ui_row(SP_SM);
    drag.copy = ui_button("Copy Paths", copy_paths, NULL);
    ui_set_bool(drag.copy, MITSUAMI_BOOL_PROP_ENABLED, false);
    drag.status = ui_text("");
    ui_set_text(drag.status, MITSUAMI_TEXT_PROP_TEST_ID, "status");
    ui_add(copy_row, drag.copy, drag.status, 0);

    MitsuamiTableColumn columns[] = {{mitsuami_str("Name"), 0, true, false, false},
                                     {mitsuami_str("Kind"), 140, false, false, false}};
    MitsuamiTableCallbacks callbacks;
    memset(&callbacks, 0, sizeof callbacks);
    callbacks.build_cell = build_cell;
    callbacks.release_cell = release_cell;
    callbacks.selection_changed = no_selection;
    callbacks.activated = no_activation;
    callbacks.sorted = no_sort;
    drag.table = ui_node(mitsuami_create_table(callbacks, columns, 2), "table");
    ui_set_enum(drag.table, MITSUAMI_ENUM_PROP_SELECTION_MODE, 2);
    ui_set_enum(drag.table, MITSUAMI_ENUM_PROP_LIST_STYLE, 2);
    ui_check(mitsuami_set_size(drag.table, mitsuami_auto(), mitsuami_px(170)), "size");
    set_rows(drag.table);

    ui_add(page, where, ui_heading("List"), drag.list, copy_row, ui_heading("Table"), drag.table, 0);
    return page;
}
