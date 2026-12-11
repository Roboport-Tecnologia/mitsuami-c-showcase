/* NumberInput, as mitsuami's examples/number_input.rs:
   - spin boxes (small and large ranges, a step, disabled);
   - a playground: set the range and step, whether it's enabled and
     whether it wraps round.
   - a raw platform setting: a vertical spin button on GTK. */

#include <stdio.h>

#include "pages.h"
#include "ui.h"

static uint32_t spin(const char *label, double min, double max, double step, double value)
{
    uint32_t id = ui_labelled(MITSUAMI_KIND_NUMBER_INPUT, label);
    ui_check(mitsuami_set_range(id, min, max, step), "range");
    ui_set_number(id, MITSUAMI_NUMBER_PROP_NUMBER, value);
    return id;
}

static uint32_t gallery(void)
{
    uint32_t section = ui_section("Spin boxes");
    uint32_t grid = ui_grid(2, SP_MD, SP_SM);
    uint32_t disabled = spin("Disabled", 0, 100, 0, 7);
    ui_set_bool(disabled, MITSUAMI_BOOL_PROP_ENABLED, false);
    /* GTK sizes a spin box for its range's widest number. */
    ui_add(grid, ui_text("Copies (1 to 99)"), spin("Copies", 1, 99, 0, 2), ui_text("Memory, MB (16 to 4096, by 16)"),
           spin("Memory", 16, 4096, 16, 512), ui_text("Disabled"), disabled, 0);
    ui_add(section, grid, 0);
    return section;
}

static struct {
    uint32_t value, text;
    double max, step, now;
} play;

enum { MAX, STEP, ENABLED, WRAPS, VALUE };

static void show_value(void)
{
    char text[64];
    snprintf(text, sizeof text, "The app has %.0f", play.now);
    ui_set_text(play.text, MITSUAMI_TEXT_PROP_TEXT, text);
}

static void play_event(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)node;
    if (event->kind != MITSUAMI_EVENT_KIND_CHANGED)
        return;
    switch ((uintptr_t)user) {
    case MAX:
    case STEP:
        *((uintptr_t)user == MAX ? &play.max : &play.step) = event->number;
        ui_check(mitsuami_set_range(play.value, 0, play.max, play.step), "range");
        /* The range clamps it: the app follows. */
        if (play.now > play.max) {
            play.now = play.max;
            show_value();
        }
        break;
    case ENABLED:
        ui_set_bool(play.value, MITSUAMI_BOOL_PROP_ENABLED, event->flag);
        break;
    case WRAPS:
        ui_set_bool(play.value, MITSUAMI_BOOL_PROP_WRAP_AROUND, event->flag);
        break;
    case VALUE:
        play.now = event->number;
        show_value();
        break;
    }
}

static uint32_t on(uint32_t id, uintptr_t which)
{
    ui_on(id, play_event, (void *)which);
    return id;
}

static uint32_t a_switch(const char *label, bool checked, uintptr_t which)
{
    uint32_t id = ui_labelled(MITSUAMI_KIND_SWITCH, label);
    ui_set_bool(id, MITSUAMI_BOOL_PROP_CHECKED, checked);
    return on(id, which);
}

static uint32_t playground(void)
{
    play.max = 100;
    play.step = 1;
    play.now = 10;
    uint32_t section = ui_section("Try it");
    uint32_t grid = ui_grid(2, SP_MD, SP_SM);
    play.value = on(spin("Value", 0, play.max, play.step, play.now), VALUE);
    ui_add(grid, ui_text("Maximum"), on(spin("Maximum", 1, 100000, 0, play.max), MAX), ui_text("Step"),
           on(spin("Step", 1, 1000, 0, play.step), STEP), ui_text("Enabled"), a_switch("Enabled", true, ENABLED),
           ui_text("Wraps round"), a_switch("Wraps round", false, WRAPS), ui_text("Value"), play.value, 0);
    play.text = ui_text("");
    show_value();
    ui_add(section, grid, play.text, 0);
    return section;
}

static uint32_t platform_option(void)
{
    uint32_t section = ui_section("A platform option");
    uint32_t tweaked = spin("Tweaked", 1, 10, 1, 5);
    /* GTK_ORIENTATION_VERTICAL */
    bool gtk = ui_gtk_set_int(tweaked, "gtk_orientable_set_orientation", 1);
    uint32_t row = ui_row(SP_MD);
    ui_add(row, tweaked, 0);
    ui_add(section, row, 0);
    ui_add(section, ui_caption(gtk ? "GTK: a vertical spin button puts its buttons above and below the number." : "This port sets it on GTK only."), 0);
    return section;
}

uint32_t page_number_input(void)
{
    uint32_t page = ui_page();
    ui_add(page, gallery(), playground(), platform_option(), 0);
    return page;
}
