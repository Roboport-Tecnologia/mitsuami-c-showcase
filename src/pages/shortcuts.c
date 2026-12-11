/* Shortcuts with keys that type no character, as mitsuami's
   examples/shortcuts.rs: a folder browser's Go and File menus, in the
   window's menu bar, with the keys the platform's file manager uses. Each
   platform shows them its own way (⌘↑ on macOS, Alt+Up elsewhere).
   - Go › Back, Forward and Enclosing Folder, and Home.
   - File › Move to Trash, and Rename (F2 off macOS; Finder has none).
   - File › Open has none of its own: the list opens a row on a
     double-click or Return.
   The menus go when the page is left. */

#include <stdio.h>
#include <string.h>

#include "pages.h"
#include "ui.h"

#define DEPTH 4
#define HISTORY 64

typedef struct {
    char names[DEPTH][16];
    size_t depth;
} Path;

static struct {
    Path path, back[HISTORY], forward[HISTORY], trashed[HISTORY];
    size_t back_count, forward_count, trashed_count;
    char selected[16];
    uint32_t title, list, log;
} browser;

/* The folders in a folder, by depth. */
static size_t folders(const Path *path, const char **out)
{
    static const char *const levels[][3] = {{"Documents", "Music", "Pictures"}, {"2025", "2026", NULL},
                                            {"Spring", "Autumn", NULL}};
    size_t n = 0;
    for (size_t i = 0; path->depth < 3 && i < 3 && levels[path->depth][i]; i++)
        out[n++] = levels[path->depth][i];
    return n;
}

static bool same(const Path *a, const Path *b)
{
    if (a->depth != b->depth)
        return false;
    for (size_t i = 0; i < a->depth; i++)
        if (strcmp(a->names[i], b->names[i]) != 0)
            return false;
    return true;
}

static Path child(const Path *path, const char *name)
{
    Path to = *path;
    if (to.depth < DEPTH)
        snprintf(to.names[to.depth++], sizeof to.names[0], "%s", name);
    return to;
}

enum { OPEN = 1, TRASH, RENAME, BACK, FORWARD, UP, HOME };

static MitsuamiShortcut shortcut(uint32_t key, uint32_t ch, bool primary, bool shift, bool alt)
{
    MitsuamiShortcut s = {key, ch, primary, shift, alt};
    return s;
}

static MitsuamiMenuEntry with_key(MitsuamiMenuEntry entry, MitsuamiShortcut key)
{
    entry.has_shortcut = true;
    entry.shortcut = key;
    return entry;
}

static void chosen(void *user, uint32_t id);

/* The window's menus, as the browser's state has them. */
static void set_menus(void)
{
    bool some = browser.selected[0] != '\0', deep = browser.path.depth > 0;
#if defined(__APPLE__)
    MitsuamiShortcut back = shortcut(0, '[', true, false, false), forward = shortcut(0, ']', true, false, false),
                     up = shortcut(6, 0, true, false, false), home = shortcut(0, 'h', true, true, false),
                     trash = shortcut(4, 0, true, false, false);
    MitsuamiMenuEntry rename = ui_item_with(RENAME, "Rename\xE2\x80\xA6", some, 0);
#else
    MitsuamiShortcut back = shortcut(8, 0, false, false, true), forward = shortcut(9, 0, false, false, true),
                     up = shortcut(6, 0, false, false, true), home = shortcut(10, 0, false, false, true),
                     trash = shortcut(5, 0, false, false, false);
    MitsuamiMenuEntry rename =
        with_key(ui_item_with(RENAME, "Rename\xE2\x80\xA6", some, 0), shortcut(14, 2, false, false, false));
#endif
    MitsuamiMenuEntry menus[] = {
        ui_submenu("File"),
        ui_item_with(OPEN, "Open", some, 0),
        with_key(ui_item_with(TRASH, "Move to Trash", some, 0), trash),
        rename,
        ui_submenu_end(),
        ui_submenu("Go"),
        with_key(ui_item_with(BACK, "Back", browser.back_count > 0, 0), back),
        with_key(ui_item_with(FORWARD, "Forward", browser.forward_count > 0, 0), forward),
        with_key(ui_item_with(UP, "Enclosing Folder", deep, 0), up),
        ui_separator(),
        with_key(ui_item_with(HOME, "Home", deep, 0), home),
        ui_submenu_end(),
    };
    ui_check(mitsuami_set_window_menu_bar(showcase_window(), menus, UI_LEN(menus), chosen, NULL), "menu bar");
}

static void show(void)
{
    const char *shown[3], *all[3];
    size_t n = 0, count = folders(&browser.path, all);
    for (size_t i = 0; i < count; i++) {
        Path item = child(&browser.path, all[i]);
        bool gone = false;
        for (size_t t = 0; t < browser.trashed_count; t++)
            gone |= same(&item, &browser.trashed[t]);
        if (!gone)
            shown[n++] = all[i];
    }
    ui_list_set_keys(browser.list, shown, n);
    char title[128] = "Home";
    for (size_t i = 0; i < browser.path.depth; i++) {
        strncat(title, " \xE2\x80\xBA ", sizeof title - strlen(title) - 1);
        strncat(title, browser.path.names[i], sizeof title - strlen(title) - 1);
    }
    ui_set_text(browser.title, MITSUAMI_TEXT_PROP_TEXT, title);
    set_menus();
}

static void go(Path to)
{
    if (browser.back_count < HISTORY)
        browser.back[browser.back_count++] = browser.path;
    browser.forward_count = 0;
    browser.path = to;
    browser.selected[0] = '\0';
    ui_check(mitsuami_list_set_selected(browser.list, NULL, 0), "selection");
}

static void chosen(void *user, uint32_t id)
{
    (void)user;
    char text[64];
    switch (id) {
    case OPEN:
        if (browser.selected[0])
            go(child(&browser.path, browser.selected));
        break;
    case TRASH:
        if (browser.selected[0] && browser.trashed_count < HISTORY)
            browser.trashed[browser.trashed_count++] = child(&browser.path, browser.selected);
        browser.selected[0] = '\0';
        ui_check(mitsuami_list_set_selected(browser.list, NULL, 0), "selection");
        ui_set_text(browser.log, MITSUAMI_TEXT_PROP_TEXT, "Moved to the Trash.");
        break;
    case RENAME:
        snprintf(text, sizeof text, "Rename %s.", browser.selected);
        ui_set_text(browser.log, MITSUAMI_TEXT_PROP_TEXT, text);
        break;
    case BACK:
        if (!browser.back_count)
            break;
        browser.forward[browser.forward_count++] = browser.path;
        browser.path = browser.back[--browser.back_count];
        break;
    case FORWARD:
        if (!browser.forward_count)
            break;
        browser.back[browser.back_count++] = browser.path;
        browser.path = browser.forward[--browser.forward_count];
        break;
    case UP:
        if (browser.path.depth) {
            Path to = browser.path;
            to.depth--;
            go(to);
        }
        break;
    case HOME:
        if (browser.path.depth) {
            Path home;
            memset(&home, 0, sizeof home);
            go(home);
        }
        break;
    }
    show();
}

static uint32_t folder_row(void *user, uint32_t list, const char *key)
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
    const uint8_t *key;
    size_t len = mitsuami_list_selected_count(list) ? mitsuami_list_selected_key(list, 0, &key) : 0;
    snprintf(browser.selected, sizeof browser.selected, "%.*s", (int)len, len ? (const char *)key : "");
    set_menus();
}

static void activated(void *user, uint32_t list, const char *key)
{
    (void)user;
    (void)list;
    go(child(&browser.path, key));
    show();
}

static const UiList list_spec = {folder_row, selection_changed, activated, NULL};

static void leave(void)
{
    ui_check(mitsuami_set_window_menu_bar(showcase_window(), NULL, 0, chosen, NULL), "menu bar");
}

uint32_t page_shortcuts(void)
{
    memset(&browser, 0, sizeof browser);
    showcase_on_leave(leave);
    uint32_t page = ui_column(SP_MD);
    ui_padding(page, SP_XL);
    browser.title = ui_heading("");
    browser.list = ui_list(&list_spec);
    ui_set_text(browser.list, MITSUAMI_TEXT_PROP_A11Y_LABEL, "Folders");
    ui_check(mitsuami_set_size(browser.list, mitsuami_auto(), mitsuami_px(160)), "size");
    browser.log = ui_text("Nothing chosen yet.");
    ui_set_text(browser.log, MITSUAMI_TEXT_PROP_TEST_ID, "log");
    show();
    ui_add(page, browser.title, browser.list, browser.log, 0);
    return page;
}
