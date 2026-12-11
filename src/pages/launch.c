/* Opening files and links in other apps, as mitsuami's examples/launch.rs:
   - the page makes a text file, a web page, a file of a type no app opens,
     and a folder, in a folder of its own. Each Open button opens one in
     the app the platform picks for it, as a double-click in its file
     manager would;
   - the platform decides what happens when no app is set for a type;
     dismissing that is reported as cancelled;
   - Open Link opens the address in the app set for its scheme. */

#if !defined(_WIN32)
#define _POSIX_C_SOURCE 200809L
#include <sys/stat.h>
#else
#include <direct.h>
#endif

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pages.h"
#include "ui.h"

static void make_folder(const char *path)
{
#if defined(_WIN32)
    _mkdir(path);
#else
    mkdir(path, 0700);
#endif
}

/* `mitsuami launch example`, in the user's cache folder on Linux, the
   temporary folder elsewhere. */
static const char *folder(void)
{
    static char path[1024];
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
    snprintf(path, sizeof path, "%s/mitsuami launch example", base ? base : ".");
    return path;
}

static const struct {
    const char *title, *name, *text;
} things[] = {
    {"Text file", "Notes.txt", "Opened from mitsuami.\n"},
    {"Web page", "Page.html", "<!doctype html><title>mitsuami</title><h1>Opened from mitsuami</h1>\n"},
    {"Unknown type", "Mystery.mitsuami-unknown", "No app opens this.\n"},
    {"Folder", "A folder", NULL},
};

static struct {
    char paths[UI_LEN(things)][1200];
    char link[512];
    /* What's being opened, for the outcome: one at a time is enough. */
    char what[512];
    uint32_t status, open_link;
} launch;

/* The things to open, made if they're missing. */
static void make_things(void)
{
    make_folder(folder());
    for (size_t i = 0; i < UI_LEN(things); i++) {
        snprintf(launch.paths[i], sizeof launch.paths[i], "%s/%s", folder(), things[i].name);
        if (!things[i].text) {
            make_folder(launch.paths[i]);
            continue;
        }
        FILE *file = fopen(launch.paths[i], "r");
        if (file) {
            fclose(file);
            continue;
        }
        file = fopen(launch.paths[i], "w");
        if (file) {
            fputs(things[i].text, file);
            fclose(file);
        }
    }
}

static void outcome(void *user, uint32_t result, const uint8_t *message, size_t len)
{
    (void)user;
    char text[1200];
    switch (result) {
    case 0:
        snprintf(text, sizeof text, "Opened %s.", launch.what);
        break;
    case 1:
        snprintf(text, sizeof text, "%s: cancelled.", launch.what);
        break;
    case 2:
        snprintf(text, sizeof text, "No app opens %s.", launch.what);
        break;
    default:
        snprintf(text, sizeof text, "%s couldn't be opened: %.*s", launch.what, (int)len, (const char *)message);
    }
    ui_set_text(launch.status, MITSUAMI_TEXT_PROP_TEXT, text);
}

static void open_thing(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)node;
    if (event->kind != MITSUAMI_EVENT_KIND_CLICK)
        return;
    size_t index = (uintptr_t)user;
    bool url = index == UI_LEN(things);
    const char *target = url ? launch.link : launch.paths[index];
    snprintf(launch.what, sizeof launch.what, "%s", url ? launch.link : things[index].name);
    ui_check(mitsuami_launch_then(showcase_window(), mitsuami_str(target), url, outcome, NULL), "launch");
}

static void link_changed(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)user;
    (void)node;
    if (event->kind != MITSUAMI_EVENT_KIND_CHANGED)
        return;
    ui_event_text(event, launch.link, sizeof launch.link);
    bool blank = true;
    for (const char *p = launch.link; *p; p++)
        blank &= isspace((unsigned char)*p) != 0;
    ui_set_bool(launch.open_link, MITSUAMI_BOOL_PROP_ENABLED, !blank);
}

uint32_t page_launch(void)
{
    make_things();
    snprintf(launch.link, sizeof launch.link, "https://www.rust-lang.org");
    uint32_t page = ui_column(SP_MD);
    ui_padding(page, SP_XL);
    char in[1100];
    snprintf(in, sizeof in, "In %s", folder());
    uint32_t where = ui_text(in);
    ui_check(mitsuami_set_color(where, MITSUAMI_COLOR_PROP_TEXT_COLOR, 1, 0, 0, 0, 0), "colour");

    uint32_t files = ui_create(MITSUAMI_KIND_GROUP);
    ui_set_text(files, MITSUAMI_TEXT_PROP_TITLE, "Files");
    uint32_t rows = ui_column(SP_SM);
    for (size_t i = 0; i < UI_LEN(things); i++) {
        uint32_t row = ui_row(SP_MD);
        uint32_t title = ui_text(things[i].title);
        ui_check(mitsuami_set_grow(title, 1), "grow");
        uint32_t open = ui_button("Open", open_thing, (void *)(uintptr_t)i);
        char label[64];
        snprintf(label, sizeof label, "Open %s", things[i].title);
        ui_set_text(open, MITSUAMI_TEXT_PROP_A11Y_LABEL, label);
        ui_add(row, title, open, 0);
        ui_add(rows, row, 0);
    }
    ui_add(files, rows, 0);

    uint32_t links = ui_create(MITSUAMI_KIND_GROUP);
    ui_set_text(links, MITSUAMI_TEXT_PROP_TITLE, "Links");
    uint32_t link_row = ui_row(SP_SM);
    uint32_t address = ui_create(MITSUAMI_KIND_TEXT_INPUT);
    ui_set_text(address, MITSUAMI_TEXT_PROP_A11Y_LABEL, "Address");
    ui_set_text(address, MITSUAMI_TEXT_PROP_VALUE, launch.link);
    ui_check(mitsuami_set_grow(address, 1), "grow");
    ui_on(address, link_changed, NULL);
    launch.open_link = ui_button("Open Link", open_thing, (void *)(uintptr_t)UI_LEN(things));
    ui_add(link_row, address, launch.open_link, 0);
    ui_add(links, link_row, 0);

    launch.status = ui_text("");
    ui_set_text(launch.status, MITSUAMI_TEXT_PROP_TEST_ID, "status");
    ui_add(page, where, files, links, launch.status, 0);
    return page;
}
