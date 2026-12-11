/* Dropping files, as mitsuami's examples/file_drop.rs. Drag files and
   folders from the file manager onto the page's groups.
   - "Disc images" takes .iso and .cue files and folders: while they're
     over it, its heading says so; other files are refused.
   - "Anything" takes any file, but no folders.
   - What was dropped is listed under them, newest first. Dragging isn't
     reachable from the keyboard or a screen reader, so "Add…" opens the
     platform's file dialog as the other way in. */

#include <stdio.h>
#include <string.h>

#include "pages.h"
#include "ui.h"

#define MAX_LINES 128

static struct {
    char lines[MAX_LINES][600];
    size_t count;
    uint32_t list, nothing, shown[MAX_LINES];
    uint32_t zones[2];
} dropped;

static const char *const titles[] = {"Disc images", "Anything"};

/* Newest first. */
static void add_line(const char *from, const char *path, size_t len)
{
    if (dropped.count == MAX_LINES)
        dropped.count--;
    memmove(dropped.lines[1], dropped.lines[0], dropped.count * sizeof dropped.lines[0]);
    snprintf(dropped.lines[0], sizeof dropped.lines[0], "%s: %.*s", from, (int)len, path);
    dropped.count++;
}

static void show_lines(void)
{
    for (size_t i = 0; i < MAX_LINES; i++)
        if (dropped.shown[i]) {
            ui_check(mitsuami_destroy(dropped.shown[i]), "destroy");
            dropped.shown[i] = 0;
        }
    ui_check(mitsuami_set_hidden(dropped.nothing, dropped.count > 0), "hidden");
    for (size_t i = 0; i < dropped.count; i++) {
        dropped.shown[i] = ui_text(dropped.lines[i]);
        ui_set_number(dropped.shown[i], MITSUAMI_NUMBER_PROP_MAX_LINES, 1);
        ui_add(dropped.list, dropped.shown[i], 0);
    }
}

static void zone_event(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)node;
    size_t zone = (uintptr_t)user;
    if (event->kind == MITSUAMI_EVENT_KIND_DROP_HOVER) {
        char heading[64];
        snprintf(heading, sizeof heading, "%s: release to add", titles[zone]);
        ui_set_text(dropped.zones[zone], MITSUAMI_TEXT_PROP_TITLE, event->flag ? heading : titles[zone]);
        return;
    }
    if (event->kind != MITSUAMI_EVENT_KIND_FILES_DROPPED)
        return;
    /* Each path ends with a NUL; the last added is listed first, so the
       paths go in reverse to keep their order. */
    const char *starts[MAX_LINES];
    size_t lens[MAX_LINES], n = 0;
    for (size_t at = 0; at < event->text_len && n < MAX_LINES;) {
        const char *start = (const char *)event->text + at;
        const char *end = memchr(start, '\0', event->text_len - at);
        lens[n] = end ? (size_t)(end - start) : event->text_len - at;
        starts[n++] = start;
        at += lens[n - 1] + 1;
    }
    while (n--)
        add_line(titles[zone], starts[n], lens[n]);
    show_lines();
}

static void added(void *user, const MitsuamiStr *paths, size_t count)
{
    (void)user;
    while (count--)
        add_line("Added", (const char *)paths[count].ptr, paths[count].len);
    show_lines();
}

static void add(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)user;
    (void)node;
    if (event->kind != MITSUAMI_EVENT_KIND_CLICK)
        return;
    MitsuamiStr extensions[] = {mitsuami_str("iso"), mitsuami_str("cue")};
    MitsuamiFileFilter filter = {mitsuami_str("Disc images"), extensions, 2};
    ui_check(mitsuami_open_file_filtered(showcase_window(), mitsuami_str("Add disc images"), false, true,
                                         mitsuami_str(""), &filter, 1, added, NULL),
             "open file");
}

static uint32_t zone(size_t index, const char *hint, bool folders, bool any_file, const MitsuamiStr *extensions,
                     size_t count)
{
    uint32_t group = ui_create(MITSUAMI_KIND_GROUP);
    dropped.zones[index] = group;
    ui_set_text(group, MITSUAMI_TEXT_PROP_TITLE, titles[index]);
    ui_check(mitsuami_set_file_drop(group, folders, any_file, extensions, count), "file drop");
    ui_on(group, zone_event, (void *)(uintptr_t)index);
    ui_check(mitsuami_set_grow(group, 1), "grow");
    uint32_t text = ui_text(hint);
    ui_check(mitsuami_set_color(text, MITSUAMI_COLOR_PROP_TEXT_COLOR, 1, 0, 0, 0, 0), "colour");
    ui_add(group, text, 0);
    return group;
}

uint32_t page_file_drop(void)
{
    memset(&dropped, 0, sizeof dropped);
    uint32_t page = ui_column(SP_LG);
    ui_padding(page, SP_XL);
    MitsuamiStr extensions[] = {mitsuami_str("iso"), mitsuami_str("cue")};
    uint32_t zones = ui_row(SP_LG);
    ui_check(mitsuami_set_align_items(zones, 0), "align");
    ui_add(zones, zone(0, "Drop .iso, .cue files or folders here", true, false, extensions, 2),
           zone(1, "Drop any file here", false, true, NULL, 0), 0);

    uint32_t header = ui_row(SP_MD);
    uint32_t heading = ui_heading("Dropped");
    ui_check(mitsuami_set_grow(heading, 1), "grow");
    ui_add(header, heading, ui_button("Add\xE2\x80\xA6", add, NULL), 0);

    uint32_t body;
    uint32_t scroll = ui_node(mitsuami_create_scroll_view(0, &body), "scroll view");
    ui_check(mitsuami_set_size(scroll, mitsuami_auto(), mitsuami_px(240)), "size");
    dropped.list = ui_column(SP_XS);
    dropped.nothing = ui_text("Nothing yet");
    ui_check(mitsuami_set_color(dropped.nothing, MITSUAMI_COLOR_PROP_TEXT_COLOR, 1, 0, 0, 0, 0), "colour");
    ui_add(dropped.list, dropped.nothing, 0);
    ui_add(body, dropped.list, 0);
    ui_add(page, zones, header, scroll, 0);
    return page;
}
