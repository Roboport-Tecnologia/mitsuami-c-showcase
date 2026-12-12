/* Slider, as mitsuami's examples/slider.rs:
   - horizontal sliders (without a step, with one, disabled) and vertical
     ones, as each platform draws them;
   - a playground: pick the orientation and whether it's enabled, and move
     it.
   - GTK's wheel step: a notch moves the slider by its page increment,
     set through a native tweak;
   - a raw platform setting: GTK's draw-value. */

#include <stdio.h>

#include "pages.h"
#include "ui.h"

/* How far a wheel notch moves the slider on GTK: its page increment,
   which the backend makes ten steps, the whole range without a step. Qt,
   WinUI and AppKit's wheels are their own. */
static void set_page(void *user, void *scale, bool draw_value)
{
    void *(*adjustment)(void *);
    void (*set_increment)(void *, double);
    *(void **)&adjustment = ui_gtk_function("gtk_range_get_adjustment");
    *(void **)&set_increment = ui_gtk_function("gtk_adjustment_set_page_increment");
    set_increment(adjustment(scale), *(const double *)user);
    if (draw_value) {
        void (*draw)(void *, int);
        *(void **)&draw = ui_gtk_function("gtk_scale_set_draw_value");
        draw(scale, 1);
    }
}

static void wheel_tweak(void *user, void *scale)
{
    set_page(user, scale, false);
}

static void shown_tweak(void *user, void *scale)
{
    set_page(user, scale, true);
}

static const double one = 1, twenty = 20;

static uint32_t wheel(uint32_t id, const double *page)
{
    if (ui_gtk_function("gtk_adjustment_set_page_increment"))
        ui_check(mitsuami_set_native_tweak(id, wheel_tweak, (void *)page), "native tweak");
    return id;
}

static uint32_t slider(const char *label, double value, double step)
{
    uint32_t id = ui_create(MITSUAMI_KIND_SLIDER);
    ui_set_text(id, MITSUAMI_TEXT_PROP_LABEL, label);
    ui_check(mitsuami_set_range(id, 0, 100, step), "range");
    ui_set_number(id, MITSUAMI_NUMBER_PROP_NUMBER, value);
    return id;
}

static uint32_t vertical(const char *label, double value)
{
    uint32_t id = slider(label, value, 0);
    ui_set_enum(id, MITSUAMI_ENUM_PROP_ORIENTATION, 1);
    return wheel(id, &one);
}

static uint32_t gallery(void)
{
    uint32_t section = ui_section("Horizontal");
    uint32_t form = ui_form();
    uint32_t disabled = slider("Disabled", 70, 0);
    ui_set_bool(disabled, MITSUAMI_BOOL_PROP_ENABLED, false);
    /* What a step does is the platform's: tick marks the knob stops at on
       AppKit, snapping on WinUI, keyboard moves on GTK and Qt. */
    ui_add(form, ui_text("No step"), wheel(slider("No step", 30, 0), &one), ui_text("A step of 20"),
           wheel(slider("A step of 20", 40, 20), &twenty), ui_text("Disabled"), disabled, 0);
    uint32_t row = ui_row(SP_XL);
    ui_check(mitsuami_set_size(row, mitsuami_auto(), mitsuami_px(140)), "size");
    ui_check(mitsuami_set_align_items(row, 4), "align");
    ui_add(row, vertical("Bass", 20), vertical("Mid", 50), vertical("Treble", 80), 0);
    ui_add(section, form, ui_heading("Vertical"), row, 0);
    return section;
}

static struct {
    uint32_t slider, value;
} play;

enum { ORIENTATION, ENABLED, SLIDER };

static void play_event(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)node;
    if (event->kind != MITSUAMI_EVENT_KIND_CHANGED)
        return;
    switch ((uintptr_t)user) {
    case ORIENTATION: {
        /* Tall when vertical, as wide as the row when horizontal: sliders
           take their length from the layout. */
        bool is_vertical = event->index == 1;
        ui_set_enum(play.slider, MITSUAMI_ENUM_PROP_ORIENTATION, is_vertical);
        ui_check(mitsuami_set_size(play.slider, mitsuami_auto(), is_vertical ? mitsuami_px(140) : mitsuami_auto()),
                 "size");
        ui_check(mitsuami_set_grow(play.slider, is_vertical ? 0 : 1), "grow");
        break;
    }
    case ENABLED:
        ui_set_bool(play.slider, MITSUAMI_BOOL_PROP_ENABLED, event->flag);
        break;
    case SLIDER: {
        char text[32];
        snprintf(text, sizeof text, "%.0f", event->number);
        ui_set_text(play.value, MITSUAMI_TEXT_PROP_TEXT, text);
        break;
    }
    }
}

static uint32_t playground(void)
{
    static const char *const orientations[] = {"Horizontal", "Vertical"};
    uint32_t section = ui_section("Try it");
    uint32_t form = ui_form();
    uint32_t orientation = ui_select("Orientation", orientations, 2, 0);
    ui_on(orientation, play_event, (void *)ORIENTATION);
    uint32_t in_row = ui_row(SP_NONE);
    ui_add(in_row, orientation, 0);
    uint32_t enabled = ui_labelled(MITSUAMI_KIND_SWITCH, "Enabled");
    ui_set_bool(enabled, MITSUAMI_BOOL_PROP_CHECKED, true);
    ui_on(enabled, play_event, (void *)ENABLED);
    ui_add(form, ui_text("Orientation"), in_row, ui_text("Enabled"), enabled, 0);

    play.slider = wheel(slider("Value", 50, 0), &one);
    ui_check(mitsuami_set_grow(play.slider, 1), "grow");
    ui_on(play.slider, play_event, (void *)SLIDER);
    play.value = ui_text("50");
    uint32_t row = ui_row(SP_MD);
    ui_add(row, play.slider, play.value, 0);
    ui_add(section, form, row, 0);
    return section;
}

static uint32_t tweaked_value;

static void tweaked_moved(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)user;
    (void)node;
    if (event->kind != MITSUAMI_EVENT_KIND_CHANGED)
        return;
    char text[16];
    snprintf(text, sizeof text, "%.0f", event->number);
    ui_set_text(tweaked_value, MITSUAMI_TEXT_PROP_TEXT, text);
}

static uint32_t platform_option(void)
{
    uint32_t section = ui_section("A platform option");
    uint32_t tweaked = ui_create(MITSUAMI_KIND_SLIDER);
    ui_set_text(tweaked, MITSUAMI_TEXT_PROP_LABEL, "Tweaked");
    ui_check(mitsuami_set_range(tweaked, 0, 10, 1), "range");
    ui_set_number(tweaked, MITSUAMI_NUMBER_PROP_NUMBER, 4);
    ui_check(mitsuami_set_grow(tweaked, 1), "grow");
    bool gtk = ui_gtk_function("gtk_scale_set_draw_value") != NULL;
    if (gtk)
        /* A step per wheel notch too, as the others have. */
        ui_check(mitsuami_set_native_tweak(tweaked, shown_tweak, (void *)&one), "native tweak");
    ui_on(tweaked, tweaked_moved, NULL);
    tweaked_value = ui_text("4");
    uint32_t row = ui_row(SP_MD);
    ui_check(mitsuami_set_align_items(row, 2), "align");
    ui_add(row, tweaked, tweaked_value, 0);
    ui_add(section, row,
           ui_caption(gtk ? "GTK: draw-value shows the value beside the scale." : "This port sets it on GTK only."), 0);
    return section;
}

uint32_t page_slider(void)
{
    uint32_t page = ui_page();
    ui_add(page, gallery(), playground(), platform_option(), 0);
    return page;
}
