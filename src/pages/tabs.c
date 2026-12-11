/* Tabs, as mitsuami's examples/tabs.rs: a preferences window with its
   panes in the platform's tab view.
   - Pick a tab: the page follows. Hidden pages stay built, so what's typed
     in one is still there when it's shown again.
   - "Next tab" picks from the app's side: the tabs follow.
   - On Linux, "Tabs" switches between navigation tabs and a tab bar.
   - "Icons" puts an icon on each tab, where the platform's tabs show one. */

#include <stdio.h>

#include "pages.h"
#include "ui.h"

static const char *const names[] = {"General", "Appearance", "Advanced"};
static const char *const icons[] = {
    UI_ICON("gearshape", "emblem-system-symbolic", "\xEE\x9C\x93"),
    UI_ICON("paintbrush", "applications-graphics-symbolic", "\xEE\x9E\x90"),
    UI_ICON("wrench.and.screwdriver", "applications-engineering-symbolic", "\xEE\xA4\x8F"),
};

static struct {
    size_t pane;
    uint32_t tabs, showing;
} prefs;

static void show_pane(void)
{
    char text[64];
    snprintf(text, sizeof text, "Showing %s", names[prefs.pane]);
    ui_set_text(prefs.showing, MITSUAMI_TEXT_PROP_TEXT, text);
}

static void set_icons(bool on)
{
    static const char *const none[] = {"", "", ""};
    ui_set_strings(prefs.tabs, MITSUAMI_STRINGS_PROP_TAB_ICONS, on ? icons : none, 3);
}

enum { TABS, NEXT, ICONS, WAY };

static void tabs_event(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)node;
    switch ((uintptr_t)user) {
    case TABS:
        if (event->kind != MITSUAMI_EVENT_KIND_CHANGED)
            return;
        prefs.pane = (size_t)event->index;
        break;
    case NEXT:
        if (event->kind != MITSUAMI_EVENT_KIND_CLICK)
            return;
        prefs.pane = (prefs.pane + 1) % 3;
        ui_set_index(prefs.tabs, (ptrdiff_t)prefs.pane);
        break;
    case ICONS:
        if (event->kind == MITSUAMI_EVENT_KIND_CHANGED)
            set_icons(event->flag);
        return;
    case WAY:
        if (event->kind == MITSUAMI_EVENT_KIND_CHANGED)
            ui_set_enum(prefs.tabs, MITSUAMI_ENUM_PROP_TABS_STYLE, event->index == 0 ? 2 : 1);
        return;
    }
    show_pane();
}

static uint32_t tab_page(void)
{
    uint32_t page = ui_column(SP_MD);
    ui_padding(page, SP_LG);
    return page;
}

uint32_t page_tabs(void)
{
    prefs.pane = 0;
    uint32_t page = ui_column(SP_MD);
    ui_padding(page, SP_XL);
    ui_check(mitsuami_set_min_size(page, mitsuami_auto(), mitsuami_px(560)), "min size");

    prefs.tabs = ui_create(MITSUAMI_KIND_TABS);
    ui_set_strings(prefs.tabs, MITSUAMI_STRINGS_PROP_TAB_TITLES, names, 3);
    set_icons(true);
#if !defined(__APPLE__) && !defined(_WIN32)
    ui_set_enum(prefs.tabs, MITSUAMI_ENUM_PROP_TABS_STYLE, 2);
#endif
    ui_check(mitsuami_set_grow(prefs.tabs, 1), "grow");
    ui_on(prefs.tabs, tabs_event, (void *)TABS);

    uint32_t general = tab_page();
    uint32_t name = ui_create(MITSUAMI_KIND_TEXT_INPUT);
    ui_set_text(name, MITSUAMI_TEXT_PROP_PLACEHOLDER, "Untitled");
    ui_add(general, ui_text("Name"), name, ui_labelled(MITSUAMI_KIND_CHECKBOX, "Open at login"), 0);
    uint32_t appearance = tab_page();
    uint32_t dark_row = ui_row(SP_SM);
    ui_add(dark_row, ui_labelled(MITSUAMI_KIND_SWITCH, "Dark mode"), ui_text("Dark mode"), 0);
    ui_add(appearance, dark_row, ui_labelled(MITSUAMI_KIND_CHECKBOX, "Show the status bar"), 0);
    uint32_t advanced = tab_page();
    ui_add(advanced, ui_labelled(MITSUAMI_KIND_CHECKBOX, "Verbose logging"),
           ui_text("Changes here take effect after a restart."), 0);
    ui_add(prefs.tabs, general, appearance, advanced, 0);
    ui_set_index(prefs.tabs, 0);

    uint32_t row = ui_row(SP_MD);
    prefs.showing = ui_text("");
    show_pane();
    uint32_t icons_switch = ui_labelled(MITSUAMI_KIND_SWITCH, "Icons");
    ui_set_bool(icons_switch, MITSUAMI_BOOL_PROP_CHECKED, true);
    ui_on(icons_switch, tabs_event, (void *)ICONS);
    ui_add(row, ui_button("Next tab", tabs_event, (void *)NEXT), prefs.showing, ui_text("Icons"), icons_switch, 0);
#if !defined(__APPLE__) && !defined(_WIN32)
    /* Only GNOME and KDE have two ways; the others show theirs. */
    static const char *const ways[] = {"Navigation tabs", "Tab bar"};
    uint32_t way = ui_select("Tabs", ways, 2, 0);
    ui_on(way, tabs_event, (void *)WAY);
    uint32_t way_row = ui_row(SP_SM);
    ui_add(way_row, ui_text("Tabs"), way, 0);
    ui_add(row, way_row, 0);
#endif
    ui_add(page, prefs.tabs, row, 0);
    return page;
}
