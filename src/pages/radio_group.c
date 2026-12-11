/* Radio group, as mitsuami's examples/radio_group.rs:
   - a few groups: none chosen, one chosen, and disabled;
   - a playground: edit the options, choose one, clear the choice, turn it
     off.
   - a raw platform setting: a horizontal box on GTK. */

#include <stdio.h>

#include "pages.h"
#include "ui.h"

static const char *const sizes[] = {"Small", "Medium", "Large"};

static uint32_t group(const char *label, const char *const *options, size_t count, ptrdiff_t chosen)
{
    uint32_t id = ui_labelled(MITSUAMI_KIND_RADIO_GROUP, label);
    ui_set_strings(id, MITSUAMI_STRINGS_PROP_OPTIONS, options, count);
    ui_set_index(id, chosen);
    return id;
}

/* A group under its caption: groups draw none, so the label is only the
   accessible name. */
static uint32_t labelled(const char *caption, uint32_t radios)
{
    uint32_t column = ui_column(SP_XS);
    ui_add(column, ui_text(caption), radios, 0);
    return column;
}

static uint32_t gallery(void)
{
    uint32_t section = ui_section("Radio groups");
    uint32_t row = ui_row(SP_XL);
    ui_check(mitsuami_set_align_items(row, 1), "align");
    uint32_t disabled = group("Disabled", sizes, 3, 2);
    ui_set_bool(disabled, MITSUAMI_BOOL_PROP_ENABLED, false);
    ui_add(row, labelled("None chosen", group("None chosen", sizes, 3, -1)),
           labelled("Chosen", group("Chosen", sizes, 3, 1)), labelled("Disabled", disabled), 0);
    ui_add(section, row, 0);
    return section;
}

static struct {
    uint32_t group, caption;
    char text[256];
    const char *options[32];
    size_t count;
    ptrdiff_t chosen;
} play;

static void show_chosen(void)
{
    char text[300];
    if (play.chosen >= 0 && (size_t)play.chosen < play.count)
        snprintf(text, sizeof text, "Chosen: %s", play.options[play.chosen]);
    else
        snprintf(text, sizeof text, "None chosen");
    ui_set_text(play.caption, MITSUAMI_TEXT_PROP_TEXT, text);
}

static void choose(ptrdiff_t index)
{
    play.chosen = index;
    ui_set_index(play.group, index);
    show_chosen();
}

static void set_options(const char *text)
{
    snprintf(play.text, sizeof play.text, "%s", text);
    play.count = ui_split(play.text, play.options, UI_LEN(play.options));
    ui_set_strings(play.group, MITSUAMI_STRINGS_PROP_OPTIONS, play.options, play.count);
    choose((size_t)play.chosen < play.count ? play.chosen : -1);
}

enum { OPTIONS, ENABLED, GROUP, CLEAR };

static void play_event(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)node;
    char text[256];
    if ((uintptr_t)user == CLEAR) {
        if (event->kind == MITSUAMI_EVENT_KIND_CLICK)
            choose(-1);
        return;
    }
    if (event->kind != MITSUAMI_EVENT_KIND_CHANGED)
        return;
    switch ((uintptr_t)user) {
    case OPTIONS:
        set_options(ui_event_text(event, text, sizeof text));
        break;
    case ENABLED:
        ui_set_bool(play.group, MITSUAMI_BOOL_PROP_ENABLED, event->flag);
        break;
    case GROUP:
        play.chosen = (ptrdiff_t)event->index;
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
    ui_add(form, ui_text("Options"), options, ui_text("Enabled"), enabled, 0);

    play.group = ui_labelled(MITSUAMI_KIND_RADIO_GROUP, "Color");
    ui_on(play.group, play_event, (void *)GROUP);
    play.caption = ui_caption("");
    play.chosen = -1;
    set_options("Red, Green, Blue");
    uint32_t row = ui_row(SP_MD);
    ui_add(row, ui_button("Clear", play_event, (void *)CLEAR), play.caption, 0);
    ui_add(section, form, play.group, row, 0);
    return section;
}

static uint32_t platform_option(void)
{
    uint32_t section = ui_section("A platform option");
    uint32_t row = ui_row(SP_XL);
    ui_check(mitsuami_set_align_items(row, 1), "align");
    uint32_t tweaked = group("Tweaked", sizes, 3, 1);
    /* GTK_ORIENTATION_HORIZONTAL: the group's GtkBox is a GtkOrientable. */
    bool gtk = ui_gtk_set_enum(tweaked, "gtk_orientable_set_orientation", 0);
    ui_add(row, labelled("Plain", group("Plain", sizes, 3, 1)), labelled("Tweaked", tweaked), 0);
    ui_add(section, row,
           ui_caption(gtk ? "GTK: a horizontal box puts the buttons side by side." : "This port sets it on GTK only."), 0);
    return section;
}

uint32_t page_radio_group(void)
{
    uint32_t page = ui_page();
    ui_add(page, gallery(), playground(), platform_option(), 0);
    return page;
}
