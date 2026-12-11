/* Files' icons, as mitsuami's examples/file_icon.rs:
   - a folder's items (the home folder's to start with, or
     SHOWCASE_FOLDER's; Choose Folder…
     picks another), each with the icon the platform's file manager gives
     it;
   - Size makes them larger, as a file manager's zoom does;
   - Thumbnails shows previews of what's in the files, where the platform
     makes them;
   - By Name shows each item's icon from its name alone (a plain folder's
     for folders), as for files that aren't on disk: nothing is read. */

#if !defined(_WIN32)
#define _POSIX_C_SOURCE 200809L
#include <dirent.h>
#include <sys/stat.h>
#else
#include <windows.h>
#endif

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pages.h"
#include "ui.h"

#define MAX_FILES 512

static const char *const size_names[] = {"Small", "Medium", "Large", "Huge"};
static const float sizes[] = {16, 32, 64, 128};

static struct {
    char folder[1024];
    char names[MAX_FILES][256];
    bool dirs[MAX_FILES];
    size_t count;
    size_t size;
    bool thumbnails, by_name;
    uint32_t list, folder_text;
} files;

static int by_lowercase(const void *a, const void *b)
{
    const unsigned char *x = a, *y = b;
    for (; *x && tolower(*x) == tolower(*y); x++, y++)
        ;
    return tolower(*x) - tolower(*y);
}

/* The folder's items, by name, dot files left out. */
static void list_folder(void)
{
    files.count = 0;
#if defined(_WIN32)
    char pattern[1100];
    snprintf(pattern, sizeof pattern, "%s\\*", files.folder);
    WIN32_FIND_DATAA found;
    HANDLE find = FindFirstFileA(pattern, &found);
    if (find != INVALID_HANDLE_VALUE) {
        do {
            if (found.cFileName[0] == '.' || files.count == MAX_FILES)
                continue;
            snprintf(files.names[files.count], sizeof files.names[0], "%s", found.cFileName);
            files.count++;
        } while (FindNextFileA(find, &found));
        FindClose(find);
    }
#else
    DIR *dir = opendir(files.folder);
    if (dir) {
        for (struct dirent *entry = readdir(dir); entry && files.count < MAX_FILES; entry = readdir(dir)) {
            if (entry->d_name[0] == '.')
                continue;
            snprintf(files.names[files.count], sizeof files.names[0], "%s", entry->d_name);
            files.count++;
        }
        closedir(dir);
    }
#endif
    qsort(files.names, files.count, sizeof files.names[0], by_lowercase);
    for (size_t i = 0; i < files.count; i++) {
        char path[1300];
        snprintf(path, sizeof path, "%s/%s", files.folder, files.names[i]);
#if defined(_WIN32)
        DWORD attributes = GetFileAttributesA(path);
        files.dirs[i] = attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY);
#else
        struct stat info;
        files.dirs[i] = stat(path, &info) == 0 && S_ISDIR(info.st_mode);
#endif
    }
}

/* Keys carry the options, so the rows are built again when they change. */
static void show_files(void)
{
    static char keys[MAX_FILES][48];
    const char *key_ptrs[MAX_FILES];
    for (size_t i = 0; i < files.count; i++) {
        snprintf(keys[i], sizeof keys[i], "%zu:%zu%d%d", i, files.size, files.thumbnails, files.by_name);
        key_ptrs[i] = keys[i];
    }
    ui_list_set_keys(files.list, key_ptrs, files.count);
    ui_set_text(files.folder_text, MITSUAMI_TEXT_PROP_TEXT, files.folder);
}

static uint32_t file_row(void *user, uint32_t list, const char *key)
{
    (void)user;
    (void)list;
    size_t index = strtoul(key, NULL, 10);
    if (index >= files.count)
        return 0;
    char path[1300];
    snprintf(path, sizeof path, "%s/%s", files.folder, files.names[index]);
    uint32_t icon = ui_create(MITSUAMI_KIND_FILE_ICON);
    ui_set_text(icon, MITSUAMI_TEXT_PROP_FILE, path);
    ui_set_number(icon, MITSUAMI_NUMBER_PROP_ICON_SIZE, sizes[files.size]);
    ui_set_bool(icon, MITSUAMI_BOOL_PROP_THUMBNAIL, files.thumbnails);
    ui_set_enum(icon, MITSUAMI_ENUM_PROP_FILE_LOOKUP, !files.by_name ? 0 : files.dirs[index] ? 2 : 1);
    uint32_t name = ui_text(files.names[index]);
    ui_set_number(name, MITSUAMI_NUMBER_PROP_MAX_LINES, 1);
    uint32_t row = ui_row(SP_SM);
    MitsuamiLength x = mitsuami_spacing(SP_MD), y = mitsuami_spacing(SP_XS);
    ui_check(mitsuami_set_padding(row, y, x, y, x), "padding");
    ui_add(row, icon, name, 0);
    return row;
}

static const UiList file_spec = {file_row, NULL, NULL, NULL};

static void chosen(void *user, const MitsuamiStr *paths, size_t count)
{
    (void)user;
    if (count == 0)
        return;
    snprintf(files.folder, sizeof files.folder, "%.*s", (int)paths[0].len, (const char *)paths[0].ptr);
    list_folder();
    show_files();
}

enum { PICK_FOLDER, PICK_SIZE, PICK_THUMBNAILS, PICK_BY_NAME };

static void files_event(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)node;
    uintptr_t which = (uintptr_t)user;
    if (which == PICK_FOLDER) {
        if (event->kind == MITSUAMI_EVENT_KIND_CLICK)
            ui_check(mitsuami_open_file(showcase_window(), mitsuami_str("Choose Folder"), true, false,
                                        mitsuami_str(files.folder), chosen, NULL),
                     "open file");
        return;
    }
    if (event->kind != MITSUAMI_EVENT_KIND_CHANGED)
        return;
    if (which == PICK_SIZE)
        files.size = (size_t)event->index;
    else if (which == PICK_THUMBNAILS)
        files.thumbnails = event->flag;
    else
        files.by_name = event->flag;
    show_files();
}

static uint32_t labelled_switch(const char *label, uintptr_t which)
{
    uint32_t row = ui_row(SP_SM);
    uint32_t toggle = ui_labelled(MITSUAMI_KIND_SWITCH, label);
    ui_on(toggle, files_event, (void *)which);
    ui_add(row, toggle, ui_text(label), 0);
    return row;
}

uint32_t page_file_icon(void)
{
    /* SHOWCASE_FOLDER=<folder>: start there, as captures do, rather than
       in the home folder: what's in it isn't for screenshots. */
    const char *home = getenv("SHOWCASE_FOLDER");
    if (!home || !home[0])
        home = getenv("HOME");
#if defined(_WIN32)
    if (!home)
        home = getenv("USERPROFILE");
#endif
    snprintf(files.folder, sizeof files.folder, "%s", home ? home : "/");
    files.size = 1;
    files.thumbnails = files.by_name = false;
    list_folder();

    uint32_t page = ui_column(SP_MD);
    ui_padding(page, SP_XL);
    ui_check(mitsuami_set_grow(page, 1), "grow");
    uint32_t folder_row = ui_row(SP_MD);
    files.folder_text = ui_text("");
    ui_set_number(files.folder_text, MITSUAMI_NUMBER_PROP_MAX_LINES, 1);
    ui_check(mitsuami_set_grow(files.folder_text, 1), "grow");
    ui_check(mitsuami_set_min_size(files.folder_text, mitsuami_px(0), mitsuami_auto()), "min size");
    ui_add(folder_row, files.folder_text, ui_button("Choose Folder\xE2\x80\xA6", files_event, (void *)PICK_FOLDER), 0);

    uint32_t options = ui_row(SP_MD);
    uint32_t size = ui_select("Size", size_names, UI_LEN(size_names), files.size);
    ui_on(size, files_event, (void *)PICK_SIZE);
    ui_add(options, size, labelled_switch("Thumbnails", PICK_THUMBNAILS), labelled_switch("By Name", PICK_BY_NAME), 0);

    files.list = ui_list(&file_spec);
    ui_set_enum(files.list, MITSUAMI_ENUM_PROP_LIST_STYLE, 2);
    ui_check(mitsuami_set_grow(files.list, 1), "grow");
    ui_check(mitsuami_set_min_size(files.list, mitsuami_auto(), mitsuami_px(360)), "min size");
    show_files();
    ui_add(page, folder_row, options, files.list, 0);
    return page;
}
