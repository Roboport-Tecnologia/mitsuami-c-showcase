/* Spinner, as mitsuami's examples/spinner.rs:
   - a spinner running and one stopped: stopped, it shows nothing but keeps
     its place;
   - a playground: start and stop it, or run a pretend load.
   - a raw platform setting: a 32 px size request on GTK. */

#include "pages.h"
#include "ui.h"

static uint32_t spinner(const char *label, bool running)
{
    uint32_t id = ui_labelled(MITSUAMI_KIND_SPINNER, label);
    ui_set_bool(id, MITSUAMI_BOOL_PROP_RUNNING, running);
    return id;
}

/* A spinner beside what it's for, as apps show them. */
static uint32_t beside(uint32_t spin, uint32_t text)
{
    uint32_t row = ui_row(SP_SM);
    ui_add(row, spin, text, 0);
    return row;
}

static uint32_t gallery(void)
{
    uint32_t section = ui_section("States");
    ui_add(section, beside(spinner("Running", true), ui_text("Running")),
           beside(spinner("Stopped", false), ui_text("Stopped: nothing shows, and the text stays put")), 0);
    return section;
}

static struct {
    bool running, loading;
    uint64_t timer;
    uint32_t toggle, load, spinner, text;
} play;

static void show(void)
{
    ui_set_bool(play.spinner, MITSUAMI_BOOL_PROP_RUNNING, play.running);
    ui_set_bool(play.toggle, MITSUAMI_BOOL_PROP_CHECKED, play.running);
    ui_set_bool(play.toggle, MITSUAMI_BOOL_PROP_ENABLED, !play.loading);
    ui_set_bool(play.load, MITSUAMI_BOOL_PROP_ENABLED, !play.loading);
    ui_set_text(play.text, MITSUAMI_TEXT_PROP_TEXT, play.running ? "Loading photos\xE2\x80\xA6" : "Photos loaded");
}

static void stop(void)
{
    if (play.timer)
        mitsuami_cancel_timer(play.timer);
    play.timer = 0;
}

static void loaded(void *user)
{
    (void)user;
    play.timer = 0;
    play.running = play.loading = false;
    show();
}

static void play_event(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)node;
    if ((uintptr_t)user == 0 && event->kind == MITSUAMI_EVENT_KIND_CHANGED) {
        play.running = event->flag;
    } else if ((uintptr_t)user == 1 && event->kind == MITSUAMI_EVENT_KIND_CLICK) {
        play.running = play.loading = true;
        play.timer = mitsuami_set_timer(2000, false, loaded, NULL);
    } else {
        return;
    }
    show();
}

static uint32_t playground(void)
{
    stop();
    play.running = true;
    play.loading = false;
    showcase_on_leave(stop);
    uint32_t section = ui_section("Try it");
    uint32_t row = ui_row(SP_MD);
    play.toggle = ui_labelled(MITSUAMI_KIND_SWITCH, "Running");
    ui_on(play.toggle, play_event, (void *)0);
    play.load = ui_button("Load for two seconds", play_event, (void *)1);
    ui_add(row, ui_text("Running"), play.toggle, play.load, 0);
    play.spinner = spinner("Photos", true);
    play.text = ui_text("");
    show();
    ui_add(section, row, beside(play.spinner, play.text), 0);
    return section;
}

static void size_request(void *user, void *widget)
{
    (void)user;
    void (*request)(void *, int, int);
    *(void **)&request = ui_gtk_function("gtk_widget_set_size_request");
    request(widget, 32, 32);
}

static uint32_t platform_option(void)
{
    uint32_t section = ui_section("A platform option");
    uint32_t tweaked = spinner("Tweaked", true);
    bool gtk = ui_gtk_function("gtk_widget_set_size_request") != NULL;
    if (gtk)
        ui_check(mitsuami_set_native_tweak(tweaked, size_request, NULL), "native tweak");
    ui_add(section, beside(spinner("Plain", true), ui_text("Plain")), beside(tweaked, ui_text("Tweaked")),
           ui_caption(gtk ? "GTK: a 32 px size request, as GNOME shows a page that's loading." : "This port sets it on GTK only."), 0);
    return section;
}

uint32_t page_spinner(void)
{
    uint32_t page = ui_page();
    ui_add(page, gallery(), playground(), platform_option(), 0);
    return page;
}
