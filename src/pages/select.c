/* Select, as mitsuami's examples/select.rs:
   - a few selects: the first option chosen, another chosen, disabled, and
     one with a long option (AppKit sizes pop-ups for their widest option,
     the others for the chosen one);
   - a playground: edit the options, choose one, turn it off.
   - a raw platform setting: GTK's search in the pop-up. */

#include <stdio.h>
#include <string.h>

#include "pages.h"
#include "ui.h"

static const char *const sizes[] = {"Small", "Medium", "Large"};

/* A select beside its caption: selects draw none, so the label is only
   the accessible name. */
static void labelled(uint32_t grid, const char *caption, uint32_t select)
{
    uint32_t row = ui_row(SP_NONE);
    ui_add(row, select, 0);
    ui_add(grid, ui_text(caption), row, 0);
}

static uint32_t gallery(void)
{
    static const char *const long_options[] = {"Short", "A much, much longer option"};
    uint32_t section = ui_section("Selects");
    uint32_t form = ui_form();
    uint32_t disabled = ui_select("Disabled", sizes, 3, 1);
    ui_set_bool(disabled, MITSUAMI_BOOL_PROP_ENABLED, false);
    labelled(form, "First option", ui_select("First option", sizes, 3, 0));
    labelled(form, "Chosen", ui_select("Chosen", sizes, 3, 2));
    labelled(form, "Disabled", disabled);
    labelled(form, "A long option", ui_select("A long option", long_options, 2, 0));
    ui_add(section, form, 0);
    return section;
}

static struct {
    uint32_t select, caption;
    char text[256];
    const char *options[32];
    size_t count, chosen;
} play;

static void show_chosen(void)
{
    char text[300];
    if (play.chosen < play.count)
        snprintf(text, sizeof text, "Chosen: %s (option %zu)", play.options[play.chosen], play.chosen + 1);
    else
        snprintf(text, sizeof text, "No options");
    ui_set_text(play.caption, MITSUAMI_TEXT_PROP_TEXT, text);
}

static void set_options(const char *text)
{
    snprintf(play.text, sizeof play.text, "%s", text);
    play.count = ui_split(play.text, play.options, UI_LEN(play.options));
    ui_set_strings(play.select, MITSUAMI_STRINGS_PROP_OPTIONS, play.options, play.count);
    /* The select keeps one chosen while it has options. */
    if (play.chosen >= play.count)
        play.chosen = 0;
    ui_set_index(play.select, (ptrdiff_t)play.chosen);
    show_chosen();
}

enum { OPTIONS, ENABLED, SELECT };

static void play_event(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)node;
    if (event->kind != MITSUAMI_EVENT_KIND_CHANGED)
        return;
    char text[256];
    switch ((uintptr_t)user) {
    case OPTIONS:
        set_options(ui_event_text(event, text, sizeof text));
        break;
    case ENABLED:
        ui_set_bool(play.select, MITSUAMI_BOOL_PROP_ENABLED, event->flag);
        break;
    case SELECT:
        play.chosen = (size_t)event->index;
        show_chosen();
        break;
    }
}

static uint32_t playground(void)
{
    uint32_t section = ui_section("Try it");
    uint32_t form = ui_form();
    uint32_t options = ui_create(MITSUAMI_KIND_TEXT_INPUT);
    ui_set_text(options, MITSUAMI_TEXT_PROP_A11Y_LABEL, "Options");
    ui_set_text(options, MITSUAMI_TEXT_PROP_PLACEHOLDER, "Comma-separated");
    ui_set_text(options, MITSUAMI_TEXT_PROP_VALUE, "Red, Green, Blue");
    ui_on(options, play_event, (void *)OPTIONS);
    uint32_t enabled = ui_labelled(MITSUAMI_KIND_SWITCH, "Enabled");
    ui_set_bool(enabled, MITSUAMI_BOOL_PROP_CHECKED, true);
    ui_on(enabled, play_event, (void *)ENABLED);
    play.select = ui_labelled(MITSUAMI_KIND_SELECT, "Color");
    ui_on(play.select, play_event, (void *)SELECT);
    play.caption = ui_caption("");
    play.chosen = 0;
    set_options("Red, Green, Blue");
    ui_add(form, ui_text("Options"), options, ui_text("Enabled"), enabled, 0);
    labelled(form, "Color", play.select);
    ui_add(section, form, play.caption, 0);
    return section;
}

static uint32_t platform_option(void)
{
    uint32_t section = ui_section("A platform option");
    uint32_t row = ui_row(SP_LG);
    ui_check(mitsuami_set_align_items(row, 2), "align");
    uint32_t tweaked = ui_select("Tweaked", sizes, 3, 1);
    bool gtk = ui_gtk_set_int(tweaked, "gtk_drop_down_set_enable_search", 1);
    ui_add(row, ui_select("Plain", sizes, 3, 1), tweaked, 0);
    ui_add(section, row, 0);
    ui_add(section, ui_caption(gtk ? "GTK: enable-search puts a search entry in the pop-up: open it to see." : "This port sets it on GTK only."), 0);
    return section;
}

uint32_t page_select(void)
{
    uint32_t page = ui_page();
    ui_add(page, gallery(), playground(), platform_option(), 0);
    return page;
}
