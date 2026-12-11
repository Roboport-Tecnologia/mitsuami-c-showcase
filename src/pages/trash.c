/* Moving files to the trash, as mitsuami's examples/trash.rs:
   - the page makes a few files and a folder in a folder of its own and
     lists them. Select some and press Move to Trash: they go to the
     platform's trash, as its file manager's would. Refresh lists what's
     there again; Make Files puts back any that are missing;
   - where the disk has no trash, the app asks whether to delete them right
     away, as Finder and Files do. */

#if !defined(_WIN32)
#define _XOPEN_SOURCE 700
#include <dirent.h>
#include <ftw.h>
#include <sys/stat.h>
#include <unistd.h>
#else
#include <direct.h>
#include <windows.h>
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pages.h"
#include "ui.h"

#define MAX_FILES 64

static struct {
    char folder[1024];
    char names[MAX_FILES][256];
    size_t count;
    /* What's being moved, for the question if there's no trash. */
    char moving[MAX_FILES][1300];
    size_t moving_count;
    uint32_t list, trash, status;
} bin;

static void folder(void)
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
    snprintf(bin.folder, sizeof bin.folder, "%s/mitsuami trash example", base ? base : ".");
}

static void make_folder(const char *path)
{
#if defined(_WIN32)
    _mkdir(path);
#else
    mkdir(path, 0700);
#endif
}

static bool exists(const char *path)
{
#if defined(_WIN32)
    return GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES;
#else
    struct stat info;
    return stat(path, &info) == 0;
#endif
}

/* Puts back the files and the folder the page starts with. */
static void make_files(void)
{
    static const char *const names[] = {"Notes.txt", "Shopping list.txt", "Draft.md"};
    make_folder(bin.folder);
    char path[1300];
    for (size_t i = 0; i < UI_LEN(names); i++) {
        snprintf(path, sizeof path, "%s/%s", bin.folder, names[i]);
        if (exists(path))
            continue;
        FILE *file = fopen(path, "w");
        if (file) {
            fprintf(file, "This is %s.\n", names[i]);
            fclose(file);
        }
    }
    snprintf(path, sizeof path, "%s/Old photos", bin.folder);
    make_folder(path);
}

static int by_name(const void *a, const void *b)
{
    return strcmp(a, b);
}

/* What's in the folder, by name. */
static void refresh(void)
{
    bin.count = 0;
#if defined(_WIN32)
    char pattern[1100];
    snprintf(pattern, sizeof pattern, "%s\\*", bin.folder);
    WIN32_FIND_DATAA found;
    HANDLE find = FindFirstFileA(pattern, &found);
    if (find != INVALID_HANDLE_VALUE) {
        do {
            if (strcmp(found.cFileName, ".") && strcmp(found.cFileName, "..") && bin.count < MAX_FILES)
                snprintf(bin.names[bin.count++], sizeof bin.names[0], "%s", found.cFileName);
        } while (FindNextFileA(find, &found));
        FindClose(find);
    }
#else
    DIR *dir = opendir(bin.folder);
    if (dir) {
        for (struct dirent *e = readdir(dir); e && bin.count < MAX_FILES; e = readdir(dir))
            if (strcmp(e->d_name, ".") && strcmp(e->d_name, ".."))
                snprintf(bin.names[bin.count++], sizeof bin.names[0], "%s", e->d_name);
        closedir(dir);
    }
#endif
    qsort(bin.names, bin.count, sizeof bin.names[0], by_name);
    const char *keys[MAX_FILES];
    for (size_t i = 0; i < bin.count; i++)
        keys[i] = bin.names[i];
    ui_list_set_keys(bin.list, keys, bin.count);
    ui_set_bool(bin.trash, MITSUAMI_BOOL_PROP_ENABLED, mitsuami_list_selected_count(bin.list) > 0);
}

static void items(size_t count, char *out, size_t size)
{
    if (count == 1)
        snprintf(out, size, "1 item");
    else
        snprintf(out, size, "%zu items", count);
}

#if !defined(_WIN32)
static int remove_entry(const char *path, const struct stat *info, int flag, struct FTW *ftw)
{
    (void)info;
    (void)flag;
    (void)ftw;
    return remove(path);
}
#endif

static bool delete_path(const char *path)
{
#if defined(_WIN32)
    char from[1302];
    snprintf(from, sizeof from - 1, "%s", path);
    from[strlen(from) + 1] = '\0';
    SHFILEOPSTRUCTA op = {0};
    op.wFunc = FO_DELETE;
    op.pFrom = from;
    op.fFlags = FOF_NOCONFIRMATION | FOF_SILENT | FOF_NOERRORUI;
    return SHFileOperationA(&op) == 0;
#else
    return nftw(path, remove_entry, 16, FTW_DEPTH | FTW_PHYS) == 0;
#endif
}

static void delete_answer(void *user, size_t button)
{
    (void)user;
    if (button != 0) {
        ui_set_text(bin.status, MITSUAMI_TEXT_PROP_TEXT, "Nothing was deleted.");
        return;
    }
    bool ok = true;
    for (size_t i = 0; i < bin.moving_count; i++)
        ok &= delete_path(bin.moving[i]);
    ui_set_text(bin.status, MITSUAMI_TEXT_PROP_TEXT, ok ? "Deleted them." : "Couldn't delete them.");
    refresh();
}

static void trashed(void *user, uint32_t outcome, const uint8_t *message, size_t len)
{
    (void)user;
    char text[600], count[32];
    items(bin.moving_count, count, sizeof count);
    if (outcome == 0) {
        snprintf(text, sizeof text, "Moved %s to the trash.", count);
    } else if (outcome == 1) {
        snprintf(text, sizeof text, "Nothing was moved.");
    } else if (outcome == 2) {
        /* Those before the one that failed are in the trash already. */
        size_t left = 0;
        for (size_t i = 0; i < bin.moving_count; i++)
            if (exists(bin.moving[i]))
                memmove(bin.moving[left++], bin.moving[i], sizeof bin.moving[0]);
        bin.moving_count = left;
        items(left, count, sizeof count);
        char title[64];
        snprintf(title, sizeof title, "Delete %s immediately?", count);
        MitsuamiStr buttons[] = {mitsuami_str("Delete"), mitsuami_str("Cancel")};
        ui_check(mitsuami_alert(showcase_window(), mitsuami_str(title),
                                mitsuami_str("This disk has no trash. You can't undo this action."), buttons, 2, 1, 0,
                                delete_answer, NULL),
                 "alert");
        return;
    } else {
        snprintf(text, sizeof text, "Couldn't move them to the trash: %.*s", (int)len, (const char *)message);
    }
    ui_set_text(bin.status, MITSUAMI_TEXT_PROP_TEXT, text);
    refresh();
}

enum { TRASH, REFRESH, MAKE };

static void bin_event(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)node;
    if (event->kind != MITSUAMI_EVENT_KIND_CLICK)
        return;
    uintptr_t which = (uintptr_t)user;
    if (which == TRASH) {
        char buf[4096];
        const char *names[MAX_FILES];
        size_t n = ui_list_selected(bin.list, buf, sizeof buf, names, MAX_FILES);
        MitsuamiStr paths[MAX_FILES];
        for (size_t i = 0; i < n; i++) {
            snprintf(bin.moving[i], sizeof bin.moving[0], "%s/%s", bin.folder, names[i]);
            paths[i] = mitsuami_str(bin.moving[i]);
        }
        bin.moving_count = n;
        ui_check(mitsuami_trash(showcase_window(), paths, n, trashed, NULL), "trash");
        return;
    }
    if (which == MAKE)
        make_files();
    refresh();
}

static uint32_t file_row(void *user, uint32_t list, const char *key)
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
    ui_set_bool(bin.trash, MITSUAMI_BOOL_PROP_ENABLED, mitsuami_list_selected_count(list) > 0);
}

static const UiList list_spec = {file_row, selection_changed, NULL, NULL};

uint32_t page_trash(void)
{
    folder();
    make_files();
    uint32_t page = ui_column(SP_MD);
    ui_padding(page, SP_XL);
    ui_check(mitsuami_set_grow(page, 1), "grow");
    char in[1100];
    snprintf(in, sizeof in, "In %s", bin.folder);
    uint32_t where = ui_text(in);
    ui_check(mitsuami_set_color(where, MITSUAMI_COLOR_PROP_TEXT_COLOR, 1, 0, 0, 0, 0), "colour");
    bin.list = ui_list(&list_spec);
    ui_set_enum(bin.list, MITSUAMI_ENUM_PROP_SELECTION_MODE, 2);
    ui_set_enum(bin.list, MITSUAMI_ENUM_PROP_LIST_STYLE, 2);
    ui_check(mitsuami_set_grow(bin.list, 1), "grow");
    ui_check(mitsuami_set_min_size(bin.list, mitsuami_auto(), mitsuami_px(240)), "min size");
    uint32_t buttons = ui_row(SP_SM);
    bin.trash = ui_button("Move to Trash", bin_event, (void *)TRASH);
    ui_add(buttons, bin.trash, ui_button("Refresh", bin_event, (void *)REFRESH),
           ui_button("Make Files", bin_event, (void *)MAKE), 0);
    bin.status = ui_text("");
    ui_set_text(bin.status, MITSUAMI_TEXT_PROP_TEST_ID, "status");
    refresh();
    ui_add(page, where, bin.list, buttons, bin.status, 0);
    return page;
}
