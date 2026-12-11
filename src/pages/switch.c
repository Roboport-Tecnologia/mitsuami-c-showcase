/* Switch, as mitsuami's examples/switch.rs:
   - off and on, enabled and disabled, each beside a caption, since most
     platforms draw none: the label is its accessible name;
   - a playground: the switch, and its props to change.
   - a raw platform setting: GTK's state-set, delaying the switch's state. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pages.h"
#include "ui.h"

/* A caption and a switch, as settings screens pair them. */
static uint32_t setting(uint32_t caption, uint32_t control)
{
    uint32_t row = ui_row(SP_MD);
    ui_check(mitsuami_set_grow(caption, 1), "grow");
    ui_add(row, caption, control, 0);
    return row;
}

static uint32_t a_switch(const char *label, bool on, bool enabled)
{
    uint32_t id = ui_labelled(MITSUAMI_KIND_SWITCH, label);
    ui_set_bool(id, MITSUAMI_BOOL_PROP_CHECKED, on);
    ui_set_bool(id, MITSUAMI_BOOL_PROP_ENABLED, enabled);
    return id;
}

static uint32_t gallery(void)
{
    uint32_t section = ui_column(SP_SM);
    ui_add(section, ui_heading("States"), setting(ui_text("Off"), a_switch("Off", false, true)),
           setting(ui_text("On"), a_switch("On", true, true)),
           setting(ui_text("Off, disabled"), a_switch("Off, disabled", false, false)),
           setting(ui_text("On, disabled"), a_switch("On, disabled", true, false)), 0);
    return section;
}

static struct {
    uint32_t control, caption, flips_text;
    unsigned flips;
} play;

enum { LABEL, ON, ENABLED, SWITCH };

static void play_event(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)node;
    if (event->kind != MITSUAMI_EVENT_KIND_CHANGED)
        return;
    char text[256];
    switch ((uintptr_t)user) {
    case LABEL:
        ui_event_text(event, text, sizeof text);
        ui_set_text(play.control, MITSUAMI_TEXT_PROP_LABEL, text);
        ui_set_text(play.caption, MITSUAMI_TEXT_PROP_TEXT, text);
        break;
    case ON:
        ui_set_bool(play.control, MITSUAMI_BOOL_PROP_CHECKED, event->flag);
        break;
    case ENABLED:
        ui_set_bool(play.control, MITSUAMI_BOOL_PROP_ENABLED, event->flag);
        break;
    case SWITCH:
        play.flips++;
        if (play.flips == 1)
            snprintf(text, sizeof text, "Flipped once");
        else
            snprintf(text, sizeof text, "Flipped %u times", play.flips);
        ui_set_text(play.flips_text, MITSUAMI_TEXT_PROP_TEXT, text);
        break;
    }
}

static uint32_t checkbox(const char *label, bool on, uintptr_t which)
{
    uint32_t id = ui_labelled(MITSUAMI_KIND_CHECKBOX, label);
    ui_set_bool(id, MITSUAMI_BOOL_PROP_CHECKED, on);
    ui_on(id, play_event, (void *)which);
    return id;
}

static uint32_t playground(void)
{
    play.flips = 0;
    uint32_t section = ui_section("Try it");
    uint32_t form = ui_form();
    uint32_t label = ui_create(MITSUAMI_KIND_TEXT_INPUT);
    ui_set_text(label, MITSUAMI_TEXT_PROP_A11Y_LABEL, "Label");
    ui_set_text(label, MITSUAMI_TEXT_PROP_VALUE, "Wi-Fi");
    ui_on(label, play_event, (void *)LABEL);
    ui_add(form, ui_text("Label"), label, ui_text("On"), checkbox("On", true, ON), ui_text("Enabled"),
           checkbox("Enabled", true, ENABLED), 0);
    play.control = a_switch("Wi-Fi", true, true);
    ui_on(play.control, play_event, (void *)SWITCH);
    play.caption = ui_text("Wi-Fi");
    play.flips_text = ui_caption("Not flipped yet");
    ui_add(section, form, setting(play.caption, play.control), play.flips_text, 0);
    return section;
}

/* GTK and GLib, found in the process. */
#define LOOK_UP(var, name) (*(void **)&(var) = ui_gtk_function(name))

struct delayed {
    void *widget;
    int on;
};

static void settle(void *user)
{
    struct delayed *delayed = user;
    void (*set_state)(void *, int);
    void (*unref)(void *);
    LOOK_UP(set_state, "gtk_switch_set_state");
    LOOK_UP(unref, "g_object_unref");
    set_state(delayed->widget, delayed->on);
    unref(delayed->widget);
    free(delayed);
}

/* state-set: the state follows a second after the switch is flipped. */
static int state_set(void *widget, int on, void *user)
{
    (void)user;
    void *(*ref)(void *);
    unsigned (*timeout_once)(unsigned, void (*)(void *), void *);
    LOOK_UP(ref, "g_object_ref");
    LOOK_UP(timeout_once, "g_timeout_add_once");
    struct delayed *delayed = malloc(sizeof *delayed);
    if (!delayed)
        abort();
    delayed->widget = ref(widget);
    delayed->on = on;
    timeout_once(1000, settle, delayed);
    return 1; /* handled: GTK leaves the state alone */
}

static void delay_state(void *user, void *widget)
{
    (void)user;
    const char *(*get_name)(void *);
    void (*set_name)(void *, const char *);
    unsigned long (*connect)(void *, const char *, void *, void *, void *, int);
    LOOK_UP(get_name, "gtk_widget_get_name");
    LOOK_UP(set_name, "gtk_widget_set_name");
    LOOK_UP(connect, "g_signal_connect_data");
    /* Once: a tweak runs again whenever the props change. */
    if (strcmp(get_name(widget), "delayed") == 0)
        return;
    set_name(widget, "delayed");
    int (*handler)(void *, int, void *) = state_set;
    void *callback;
    memcpy(&callback, &handler, sizeof callback);
    connect(widget, "state-set", callback, NULL, NULL, 0);
}

static uint32_t platform_option(void)
{
    uint32_t section = ui_section("A platform option");
    uint32_t tweaked = a_switch("Tweaked", true, true);
    bool gtk = ui_gtk_function("g_timeout_add_once") && ui_gtk_function("gtk_switch_set_state");
    if (gtk)
        ui_check(mitsuami_set_native_tweak(tweaked, delay_state, NULL), "native tweak");
    ui_add(section, setting(ui_text("Plain"), a_switch("Plain", true, true)), setting(ui_text("Tweaked"), tweaked),
           ui_caption(gtk ? "GTK: state-set delays the switch's state by a second after it's flipped, as GNOME "
                            "shows a setting that takes time to apply."
                          : "This port sets it on GTK only."),
           0);
    return section;
}

uint32_t page_switch(void)
{
    uint32_t page = ui_page();
    ui_add(page, gallery(), playground(), platform_option(), 0);
    return page;
}
