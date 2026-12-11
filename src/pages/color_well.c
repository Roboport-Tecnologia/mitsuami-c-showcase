/* ColorWell, as mitsuami's examples/color_well.rs:
   - colour wells (a few colours, disabled);
   - a playground: pick a colour, or set one from the app (which reports
     nothing), and turn the well off.
   - a raw platform setting: the colour dialog's title on GTK. */

#include <stdio.h>

#include "pages.h"
#include "ui.h"

static void set_color(uint32_t id, uint32_t prop, uint32_t rgb)
{
    ui_check(mitsuami_set_color(id, prop, 9, (uint8_t)(rgb >> 16), (uint8_t)(rgb >> 8), (uint8_t)rgb, 255), "colour");
}

static uint32_t well(const char *label, uint32_t rgb)
{
    uint32_t id = ui_labelled(MITSUAMI_KIND_COLOR_WELL, label);
    set_color(id, MITSUAMI_COLOR_PROP_COLOR_VALUE, rgb);
    return id;
}

static uint32_t gallery(void)
{
    uint32_t section = ui_section("Colour wells");
    uint32_t grid = ui_grid(2, SP_MD, SP_SM);
    uint32_t disabled = well("Disabled", 0x107c10);
    ui_set_bool(disabled, MITSUAMI_BOOL_PROP_ENABLED, false);
    ui_add(grid, ui_text("Blue"), well("Blue", 0x0078d7), ui_text("Orange"), well("Orange", 0xff8c00),
           ui_text("Disabled"), disabled, 0);
    ui_add(section, grid, 0);
    return section;
}

static struct {
    uint32_t well, hex, picks_text;
    unsigned picks;
} play;

/* The colour as the app has it: its hex, in that colour. */
static void show(uint32_t rgb)
{
    char text[16];
    snprintf(text, sizeof text, "#%06x", (unsigned)rgb);
    ui_set_text(play.hex, MITSUAMI_TEXT_PROP_TEXT, text);
    set_color(play.hex, MITSUAMI_COLOR_PROP_TEXT_COLOR, rgb);
}

static void picked(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)user;
    (void)node;
    if (event->kind != MITSUAMI_EVENT_KIND_CHANGED || event->value_kind != MITSUAMI_VALUE_KIND_COLOR)
        return;
    show((uint32_t)event->index);
    char text[64];
    snprintf(text, sizeof text, "Picked %u time(s)", ++play.picks);
    ui_set_text(play.picks_text, MITSUAMI_TEXT_PROP_TEXT, text);
}

/* The app's sets aren't picks: only the user's count. */
static void set_from_app(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)node;
    if (event->kind != MITSUAMI_EVENT_KIND_CLICK)
        return;
    uint32_t rgb = (uint32_t)(uintptr_t)user;
    set_color(play.well, MITSUAMI_COLOR_PROP_COLOR_VALUE, rgb);
    show(rgb);
}

static void enabled(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)user;
    (void)node;
    if (event->kind == MITSUAMI_EVENT_KIND_CHANGED)
        ui_set_bool(play.well, MITSUAMI_BOOL_PROP_ENABLED, event->flag);
}

static uint32_t playground(void)
{
    play.picks = 0;
    uint32_t section = ui_section("Try it");
    uint32_t row = ui_row(SP_MD);
    play.well = well("Colour", 0x0078d7);
    ui_on(play.well, picked, NULL);
    play.hex = ui_text("");
    ui_set_enum(play.hex, MITSUAMI_ENUM_PROP_FONT_WEIGHT, 3);
    show(0x0078d7);
    ui_add(row, play.well, play.hex, 0);

    uint32_t buttons = ui_row(SP_SM);
    ui_add(buttons, ui_text("Set from the app:"), ui_button("Red", set_from_app, (void *)(uintptr_t)0xe81123),
           ui_button("Green", set_from_app, (void *)(uintptr_t)0x00cc6a),
           ui_button("Purple", set_from_app, (void *)(uintptr_t)0x6b69d6), 0);
    uint32_t on = ui_labelled(MITSUAMI_KIND_SWITCH, "Enabled");
    ui_set_bool(on, MITSUAMI_BOOL_PROP_CHECKED, true);
    ui_on(on, enabled, NULL);
    uint32_t on_row = ui_row(SP_NONE);
    ui_add(on_row, on, 0);
    play.picks_text = ui_caption("Picked 0 time(s)");
    ui_add(section, row, buttons, on_row, play.picks_text, 0);
    return section;
}

static void dialog_title(void *user, void *button)
{
    (void)user;
    void *(*get_dialog)(void *);
    void (*set_title)(void *, const char *);
    *(void **)&get_dialog = ui_gtk_function("gtk_color_dialog_button_get_dialog");
    *(void **)&set_title = ui_gtk_function("gtk_color_dialog_set_title");
    void *dialog = get_dialog(button);
    if (dialog)
        set_title(dialog, "Pick a Highlight");
}

static uint32_t platform_option(void)
{
    uint32_t section = ui_section("A platform option");
    uint32_t tweaked = well("Highlight", 0xffb900);
    bool gtk = ui_gtk_function("gtk_color_dialog_button_get_dialog") != NULL;
    if (gtk)
        ui_check(mitsuami_set_native_tweak(tweaked, dialog_title, NULL), "native tweak");
    uint32_t row = ui_row(SP_MD);
    ui_add(row, tweaked, 0);
    ui_add(section, row,
           ui_caption(gtk ? "GTK: the colour dialog takes the app's title: open it to see." : "This port sets it on GTK only."), 0);
    return section;
}

uint32_t page_color_well(void)
{
    uint32_t page = ui_page();
    ui_add(page, gallery(), playground(), platform_option(), 0);
    return page;
}
