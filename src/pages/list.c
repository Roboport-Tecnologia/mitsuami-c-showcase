/* List, as mitsuami's examples/list.rs:
   - the two styles: edge to edge, and framed, as inside a form;
   - a playground: add and remove rows, select one or several (a switch
     changes the selection mode), activate one (double-click or Return),
     and scroll to the last.
   - a raw platform setting: GTK's separators between rows. */

#include <stdio.h>
#include <stdlib.h>

#include "pages.h"
#include "ui.h"

static const char *const fruit[] = {"Apple", "Banana", "Cherry", "Date",  "Elderberry", "Fig",
                                    "Grape", "Honeydew", "Kiwi", "Lemon", "Mango",      "Nectarine"};

static uint32_t row(const char *text)
{
    uint32_t id = ui_row(SP_NONE);
    MitsuamiLength x = mitsuami_spacing(SP_MD), y = mitsuami_spacing(SP_XS);
    ui_check(mitsuami_set_padding(id, y, x, y, x), "padding");
    ui_add(id, ui_text(text), 0);
    return id;
}

static uint32_t fruit_row(void *user, uint32_t list, const char *key)
{
    (void)user;
    (void)list;
    return row(key);
}

static const UiList fruit_spec = {fruit_row, NULL, NULL, NULL};

static uint32_t fruit_list(uint32_t style)
{
    uint32_t list = ui_list(&fruit_spec);
    ui_set_enum(list, MITSUAMI_ENUM_PROP_LIST_STYLE, style);
    ui_check(mitsuami_set_size(list, mitsuami_auto(), mitsuami_px(140)), "size");
    ui_check(mitsuami_set_grow(list, 1), "grow");
    ui_list_set_keys(list, fruit, UI_LEN(fruit));
    return list;
}

static uint32_t styled(const char *caption, uint32_t style)
{
    uint32_t column = ui_column(SP_SM);
    ui_check(mitsuami_set_grow(column, 1), "grow");
    ui_add(column, ui_caption(caption), fruit_list(style), 0);
    return column;
}

static uint32_t gallery(void)
{
    uint32_t section = ui_section("Styles");
    uint32_t columns = ui_row(SP_LG);
    ui_check(mitsuami_set_align_items(columns, 0), "align");
    ui_add(columns, styled("Plain", 1), styled("Framed", 2), 0);
    ui_add(section, columns, 0);
    return section;
}

#define MAX_ROWS 200

static struct {
    unsigned rows[MAX_ROWS];
    size_t count;
    unsigned next;
    char activated[32];
    uint32_t list, remove, caption;
    char keys[MAX_ROWS][12];
} play;

static void show(void)
{
    const char *keys[MAX_ROWS];
    for (size_t i = 0; i < play.count; i++) {
        snprintf(play.keys[i], sizeof play.keys[i], "%u", play.rows[i]);
        keys[i] = play.keys[i];
    }
    ui_list_set_keys(play.list, keys, play.count);
    size_t selected = mitsuami_list_selected_count(play.list);
    ui_set_bool(play.remove, MITSUAMI_BOOL_PROP_ENABLED, selected > 0);
    char text[128];
    snprintf(text, sizeof text, "%zu of %zu selected; last activated: %s", selected, play.count, play.activated);
    ui_set_text(play.caption, MITSUAMI_TEXT_PROP_TEXT, text);
}

static uint32_t numbered_row(void *user, uint32_t list, const char *key)
{
    (void)user;
    (void)list;
    char text[32];
    snprintf(text, sizeof text, "Row %s", key);
    return row(text);
}

static void selection_changed(void *user, uint32_t list)
{
    (void)user;
    (void)list;
    show();
}

static void activated(void *user, uint32_t list, const char *key)
{
    (void)user;
    (void)list;
    snprintf(play.activated, sizeof play.activated, "Row %s", key);
    show();
}

static const UiList play_spec = {numbered_row, selection_changed, activated, NULL};

enum { ADD, REMOVE, SCROLL, SEVERAL };

static void play_event(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)node;
    uintptr_t which = (uintptr_t)user;
    if (which == SEVERAL) {
        if (event->kind == MITSUAMI_EVENT_KIND_CHANGED)
            ui_set_enum(play.list, MITSUAMI_ENUM_PROP_SELECTION_MODE, event->flag ? 2 : 1);
        return;
    }
    if (event->kind != MITSUAMI_EVENT_KIND_CLICK)
        return;
    if (which == ADD && play.count < MAX_ROWS) {
        play.rows[play.count++] = play.next++;
    } else if (which == REMOVE) {
        char buf[2048];
        const char *gone[MAX_ROWS];
        size_t n = ui_list_selected(play.list, buf, sizeof buf, gone, MAX_ROWS), kept = 0;
        for (size_t i = 0; i < play.count; i++) {
            bool selected = false;
            for (size_t j = 0; j < n; j++)
                selected |= (unsigned)strtoul(gone[j], NULL, 10) == play.rows[i];
            if (!selected)
                play.rows[kept++] = play.rows[i];
        }
        play.count = kept;
        ui_check(mitsuami_list_set_selected(play.list, NULL, 0), "selection");
    } else if (which == SCROLL && play.count) {
        ui_check(mitsuami_list_scroll_to(play.list, mitsuami_str(play.keys[play.count - 1])), "scroll");
        return;
    }
    show();
}

static uint32_t playground(void)
{
    play.count = 0;
    for (unsigned n = 1; n <= 20; n++)
        play.rows[play.count++] = n;
    play.next = 21;
    snprintf(play.activated, sizeof play.activated, "none");
    uint32_t section = ui_section("Try it");
    uint32_t buttons = ui_row(SP_SM);
    play.remove = ui_button("Remove selected", play_event, (void *)REMOVE);
    ui_add(buttons, ui_button("Add", play_event, (void *)ADD), play.remove,
           ui_button("Scroll to last", play_event, (void *)SCROLL), 0);
    uint32_t several = ui_labelled(MITSUAMI_KIND_SWITCH, "Select several");
    ui_set_bool(several, MITSUAMI_BOOL_PROP_CHECKED, true);
    ui_on(several, play_event, (void *)SEVERAL);
    uint32_t several_row = ui_row(SP_MD);
    ui_add(several_row, ui_text("Select several"), several, 0);
    play.list = ui_list(&play_spec);
    ui_set_enum(play.list, MITSUAMI_ENUM_PROP_SELECTION_MODE, 2);
    ui_set_enum(play.list, MITSUAMI_ENUM_PROP_LIST_STYLE, 2);
    ui_check(mitsuami_set_size(play.list, mitsuami_auto(), mitsuami_px(160)), "size");
    play.caption = ui_caption("");
    show();
    ui_add(section, buttons, several_row, play.list, play.caption, 0);
    return section;
}

static uint32_t platform_option(void)
{
    uint32_t section = ui_section("A platform option");
    uint32_t list = fruit_list(2);
    bool gtk = ui_gtk_set_int(list, "gtk_list_view_set_show_separators", 1);
    ui_add(section, list, ui_caption(gtk ? "GTK: show-separators draws a line between rows." : "This port sets it on GTK only."), 0);
    return section;
}

uint32_t page_list(void)
{
    uint32_t page = ui_page();
    ui_add(page, gallery(), playground(), platform_option(), 0);
    return page;
}
