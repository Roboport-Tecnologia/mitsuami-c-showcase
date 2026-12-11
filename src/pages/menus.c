/* Menus, as mitsuami's examples/menus.rs: 2ksbox's launcher with a menu
   bar: the app's menus (File, Help), and each window's own (the Launcher's
   Machine and View, the Editor's Format). Where they show is the
   platform's.
   - Machine › Start becomes Pause while it runs, and Reset appears.
   - View › Show Sidebar and the zoom choices show check marks.
   - File › Open Recent grows as machines are started.
   - Settings… and About go where the platform puts them; Quit asks first.
   - File › Edit Notes… opens the Editor, with the app's menus and its own
     Format menu.
   - Settings… opens a dialog, which has no menus where dialogs don't.
   The page's menus and windows go when it's left, as the Rust page's. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pages.h"
#include "ui.h"

#define RECENT 16

enum {
    EDIT_NOTES = 1,
    SETTINGS,
    QUIT,
    ABOUT,
    START,
    RESET,
    SIDEBAR,
    SMALL,
    LARGE,
    BOLD,
    RECENT_FIRST = 100,
};

static struct {
    bool running, sidebar, large;
    unsigned recent;
    uint32_t editor, settings, state, view, log;
} launcher;

static void say(const char *what)
{
    char text[64];
    snprintf(text, sizeof text, "Chose %s.", what);
    ui_set_text(launcher.log, MITSUAMI_TEXT_PROP_TEXT, text);
}

static MitsuamiMenuEntry with_key(MitsuamiMenuEntry entry, char ch)
{
    MitsuamiShortcut key = {0, (uint32_t)ch, true, false, false};
    entry.has_shortcut = true;
    entry.shortcut = key;
    return entry;
}

static MitsuamiMenuEntry with_role(MitsuamiMenuEntry entry, uint32_t role)
{
    entry.role = role;
    return entry;
}

static void chosen(void *user, uint32_t id);

/* The app's menus, in every window but dialogs. */
static void set_app_menus(void)
{
    MitsuamiMenuEntry entries[8 + RECENT];
    static char names[RECENT][32];
    size_t n = 0;
    entries[n++] = ui_submenu("File");
    entries[n++] = with_key(ui_item(EDIT_NOTES, "Edit Notes\xE2\x80\xA6"), 'e');
    if (launcher.recent) {
        entries[n++] = ui_submenu("Open Recent");
        for (unsigned i = launcher.recent; i > 0; i--) {
            snprintf(names[i - 1], sizeof names[0], "Machine %u", i);
            entries[n++] = ui_item(RECENT_FIRST + i, names[i - 1]);
        }
        entries[n++] = ui_submenu_end();
    }
    entries[n++] = ui_separator();
    entries[n++] = with_role(ui_item(SETTINGS, "Settings\xE2\x80\xA6"), 2);
    entries[n++] = with_role(ui_item(QUIT, "Exit"), 3);
    entries[n++] = ui_submenu_end();
    entries[n++] = ui_submenu("Help");
    entries[n++] = with_role(ui_item(ABOUT, "About the Launcher"), 1);
    entries[n++] = ui_submenu_end();
    ui_check(mitsuami_set_menu_bar(entries, n, chosen, NULL), "menu bar");
}

/* The Launcher's own menus. */
static void set_window_menus(void)
{
    MitsuamiMenuEntry entries[12];
    size_t n = 0;
    entries[n++] = ui_submenu("Machine");
    entries[n++] = with_key(ui_item(START, launcher.running ? "Pause" : "Start"), 'r');
    if (launcher.running)
        entries[n++] = ui_item(RESET, "Reset");
    entries[n++] = ui_submenu_end();
    entries[n++] = ui_submenu("View");
    entries[n++] = ui_item_with(SIDEBAR, "Show Sidebar", true, launcher.sidebar ? 2 : 1);
    entries[n++] = ui_separator();
    entries[n++] = ui_item_with(SMALL, "Small", true, launcher.large ? 3 : 4);
    entries[n++] = ui_item_with(LARGE, "Large", true, launcher.large ? 4 : 3);
    entries[n++] = ui_submenu_end();
    ui_check(mitsuami_set_window_menu_bar(showcase_window(), entries, n, chosen, NULL), "menu bar");
}

static void show(void)
{
    set_app_menus();
    set_window_menus();
    ui_set_text(launcher.state, MITSUAMI_TEXT_PROP_TEXT, launcher.running ? "Running." : "Stopped.");
    char text[64];
    snprintf(text, sizeof text, "Sidebar %s, zoom %s.", launcher.sidebar ? "shown" : "hidden",
             launcher.large ? "large" : "small");
    ui_set_text(launcher.view, MITSUAMI_TEXT_PROP_TEXT, text);
}

static void quit_answer(void *user, size_t button)
{
    (void)user;
    if (button == 0)
        exit(0);
}

static void window_closed(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)node;
    if (event->kind == MITSUAMI_EVENT_KIND_CLOSE_REQUESTED)
        *(uint32_t *)user = 0;
}

static void open_editor(void)
{
    if (launcher.editor)
        return;
    const char *title = "Editor";
    launcher.editor = ui_node(mitsuami_create_window((const uint8_t *)title, strlen(title), 360, -1), "window");
    ui_on(launcher.editor, window_closed, &launcher.editor);
    uint32_t content = ui_column(SP_MD);
    ui_padding(content, SP_XL);
    uint32_t notes = ui_create(MITSUAMI_KIND_TEXT_INPUT);
    ui_set_text(notes, MITSUAMI_TEXT_PROP_A11Y_LABEL, "Notes");
    ui_set_text(notes, MITSUAMI_TEXT_PROP_PLACEHOLDER, "Notes");
    ui_add(content, notes, 0);
    ui_add(launcher.editor, content, 0);
    MitsuamiMenuEntry format[] = {ui_submenu("Format"), with_key(ui_item(BOLD, "Bold"), 'b'), ui_submenu_end()};
    ui_check(mitsuami_set_window_menu_bar(launcher.editor, format, UI_LEN(format), chosen, NULL), "menu bar");
}

static void close_settings(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)user;
    (void)node;
    if (event->kind == MITSUAMI_EVENT_KIND_CLICK && launcher.settings) {
        ui_check(mitsuami_destroy(launcher.settings), "close");
        launcher.settings = 0;
    }
}

static void open_settings(void)
{
    if (launcher.settings)
        return;
    const char *title = "Settings";
    launcher.settings = ui_node(mitsuami_create_window((const uint8_t *)title, strlen(title), 360, -1), "window");
    ui_check(mitsuami_set_modal(launcher.settings, showcase_window(), 1), "modal");
    ui_on(launcher.settings, window_closed, &launcher.settings);
    uint32_t content = ui_column(SP_MD);
    ui_padding(content, SP_XL);
    uint32_t close = ui_button("Close", close_settings, NULL);
    ui_set_enum(close, MITSUAMI_ENUM_PROP_BUTTON_ROLE, 2);
    ui_add(content, ui_text("No menus here on Windows, GNOME and KDE."), close, 0);
    ui_add(launcher.settings, content, 0);
}

static void chosen(void *user, uint32_t id)
{
    (void)user;
    switch (id) {
    case EDIT_NOTES:
        open_editor();
        break;
    case SETTINGS:
        open_settings();
        break;
    case QUIT: {
        MitsuamiStr buttons[] = {mitsuami_str("Quit"), mitsuami_str("Cancel")};
        ui_check(mitsuami_alert(showcase_window(), mitsuami_str("Quit the launcher?"), mitsuami_str(""), buttons, 2,
                                0, -1, quit_answer, NULL),
                 "alert");
        break;
    }
    case ABOUT:
        say("About");
        break;
    case START:
        launcher.running = !launcher.running;
        if (launcher.running && launcher.recent < RECENT)
            launcher.recent++;
        break;
    case RESET:
        say("Reset");
        break;
    case SIDEBAR:
        launcher.sidebar = !launcher.sidebar;
        break;
    case SMALL:
    case LARGE:
        launcher.large = id == LARGE;
        break;
    case BOLD:
        say("Bold");
        break;
    }
    show();
}

static void leave(void)
{
    ui_check(mitsuami_set_menu_bar(NULL, 0, chosen, NULL), "menu bar");
    ui_check(mitsuami_set_window_menu_bar(showcase_window(), NULL, 0, chosen, NULL), "menu bar");
    if (launcher.editor)
        mitsuami_destroy(launcher.editor);
    if (launcher.settings)
        mitsuami_destroy(launcher.settings);
    launcher.editor = launcher.settings = 0;
}

uint32_t page_menus(void)
{
    memset(&launcher, 0, sizeof launcher);
    launcher.sidebar = true;
    showcase_on_leave(leave);
    uint32_t page = ui_column(SP_MD);
    ui_padding(page, SP_XL);
    launcher.state = ui_text("");
    launcher.view = ui_text("");
    launcher.log = ui_text("Nothing chosen yet.");
    show();
    ui_add(page, launcher.state, launcher.view, launcher.log, 0);
    return page;
}
