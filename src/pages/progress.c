/* Progress, as mitsuami's examples/progress.rs:
   - bars at a few values, and one for work of unknown length;
   - a playground: set the value, or make it indeterminate, or run a
     pretend download that connects first.
   - a raw platform setting: GTK's show-text. */

#include <math.h>
#include <stdio.h>

#include "pages.h"
#include "ui.h"

static uint32_t bar(const char *label, double value)
{
    uint32_t id = ui_labelled(MITSUAMI_KIND_PROGRESS, label);
    ui_set_number(id, MITSUAMI_NUMBER_PROP_PROGRESS, value);
    return id;
}

static uint32_t gallery(void)
{
    uint32_t section = ui_section("Values");
    uint32_t form = ui_form();
    ui_check(mitsuami_set_gaps(form, mitsuami_spacing(SP_MD), mitsuami_spacing(SP_MD)), "gaps");
    /* Animated as the platform animates it. */
    ui_add(form, ui_text("Not started"), bar("Not started", 0), ui_text("A third"), bar("A third", 1.0 / 3.0),
           ui_text("Done"), bar("Done", 1), ui_text("Unknown"), bar("Unknown", NAN), 0);
    ui_add(section, form, 0);
    return section;
}

static struct {
    double value;
    bool indeterminate, running;
    unsigned step;
    uint64_t timer;
    uint32_t bar, label, slider, toggle, download;
} play;

static void show(void)
{
    ui_set_number(play.bar, MITSUAMI_NUMBER_PROP_PROGRESS, play.indeterminate ? NAN : play.value / 100);
    char text[32];
    snprintf(text, sizeof text, "Value (%.0f%%)", play.value);
    ui_set_text(play.label, MITSUAMI_TEXT_PROP_TEXT, text);
    ui_set_number(play.slider, MITSUAMI_NUMBER_PROP_NUMBER, play.value);
    ui_set_bool(play.toggle, MITSUAMI_BOOL_PROP_CHECKED, play.indeterminate);
    ui_set_bool(play.slider, MITSUAMI_BOOL_PROP_ENABLED, !play.running);
    ui_set_bool(play.toggle, MITSUAMI_BOOL_PROP_ENABLED, !play.running);
    ui_set_bool(play.download, MITSUAMI_BOOL_PROP_ENABLED, !play.running);
}

static void stop(void)
{
    if (play.timer)
        mitsuami_cancel_timer(play.timer);
    play.timer = 0;
}

/* A second connecting, then twenty steps of a tenth of a second. */
static void tick(void *user)
{
    (void)user;
    if (play.step == 0) {
        play.indeterminate = false;
        stop();
        play.timer = mitsuami_set_timer(100, true, tick, NULL);
    } else {
        play.value = play.step * 5.0;
    }
    if (++play.step > 20) {
        stop();
        play.running = false;
    }
    show();
}

enum { VALUE, INDETERMINATE, DOWNLOAD };

static void play_event(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)node;
    switch ((uintptr_t)user) {
    case VALUE:
        if (event->kind != MITSUAMI_EVENT_KIND_CHANGED)
            return;
        play.value = event->number;
        break;
    case INDETERMINATE:
        if (event->kind != MITSUAMI_EVENT_KIND_CHANGED)
            return;
        play.indeterminate = event->flag;
        break;
    case DOWNLOAD:
        if (event->kind != MITSUAMI_EVENT_KIND_CLICK)
            return;
        play.running = play.indeterminate = true;
        play.value = 0;
        play.step = 0;
        play.timer = mitsuami_set_timer(1000, false, tick, NULL);
        break;
    }
    show();
}

static uint32_t playground(void)
{
    stop();
    play.value = 40;
    play.indeterminate = play.running = false;
    showcase_on_leave(stop);
    uint32_t section = ui_section("Try it");
    uint32_t form = ui_form();
    play.label = ui_text("");
    play.slider = ui_labelled(MITSUAMI_KIND_SLIDER, "Value");
    ui_check(mitsuami_set_range(play.slider, 0, 100, 0), "range");
    ui_on(play.slider, play_event, (void *)VALUE);
    play.toggle = ui_labelled(MITSUAMI_KIND_SWITCH, "Indeterminate");
    ui_on(play.toggle, play_event, (void *)INDETERMINATE);
    ui_add(form, play.label, play.slider, ui_text("Indeterminate"), play.toggle, 0);
    play.bar = ui_labelled(MITSUAMI_KIND_PROGRESS, "Download");
    ui_check(mitsuami_set_grow(play.bar, 1), "grow");
    play.download = ui_button("Download", play_event, (void *)DOWNLOAD);
    uint32_t row = ui_row(SP_MD);
    ui_add(row, play.bar, play.download, 0);
    show();
    ui_add(section, form, row, 0);
    return section;
}

static uint32_t platform_option(void)
{
    uint32_t section = ui_section("A platform option");
    uint32_t tweaked = bar("Tweaked", 0.6);
    bool gtk = ui_gtk_set_int(tweaked, "gtk_progress_bar_set_show_text", 1);
    ui_add(section, bar("Plain", 0.6), tweaked, 0);
    ui_add(section, ui_caption(gtk ? "GTK: show-text draws the percentage with the bar." : "This port sets it on GTK only."), 0);
    return section;
}

uint32_t page_progress(void)
{
    uint32_t page = ui_page();
    ui_add(page, gallery(), playground(), platform_option(), 0);
    return page;
}
