/* Text area, as mitsuami's examples/text_area.rs:
   - a feedback form: Return starts a new line in the message, and the
     button sends it; past 280 characters the message has an error, and
     can't be sent;
   - a build log, in the monospace text style: Start adds a line every
     quarter second (a timer), and the log keeps its end in view;
   - a playground: how many lines tall it is, whether its lines wrap,
     read-only, enabled, and what the text holds.
   - a raw platform setting: GTK's monospace. */

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include "pages.h"
#include "ui.h"

#define LIMIT 280

static size_t chars(const char *text)
{
    size_t n = 0;
    for (const unsigned char *p = (const unsigned char *)text; *p; p++)
        n += (*p & 0xc0) != 0x80;
    return n;
}

static bool blank(const char *text)
{
    for (; *text; text++)
        if (!isspace((unsigned char)*text))
            return false;
    return true;
}

static struct {
    char subject[256], message[4096], sent[256];
    bool has_sent;
    uint32_t area, caption, send;
} form;

static void show_form(void)
{
    size_t length = chars(form.message);
    char text[512];
    if (length > LIMIT)
        snprintf(text, sizeof text, "%zu characters over the %d a message can have", length - LIMIT, LIMIT);
    ui_set_text(form.area, MITSUAMI_TEXT_PROP_ERROR, length > LIMIT ? text : "");
    /* Past the limit, the caption is the error. */
    if (length <= LIMIT) {
        if (form.has_sent && form.sent[0])
            snprintf(text, sizeof text, "Sent \xE2\x80\x9C%s\xE2\x80\x9D", form.sent);
        else if (form.has_sent)
            snprintf(text, sizeof text, "Sent");
        else
            snprintf(text, sizeof text, "Return starts a new line; the button sends it");
    }
    ui_set_text(form.caption, MITSUAMI_TEXT_PROP_TEXT, text);
    ui_set_bool(form.send, MITSUAMI_BOOL_PROP_ENABLED, !blank(form.message) && length <= LIMIT);
}

enum { SUBJECT, MESSAGE, SEND };

static void form_event(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)node;
    switch ((uintptr_t)user) {
    case SUBJECT:
        if (event->kind == MITSUAMI_EVENT_KIND_CHANGED)
            ui_event_text(event, form.subject, sizeof form.subject);
        return;
    case MESSAGE:
        if (event->kind != MITSUAMI_EVENT_KIND_CHANGED)
            return;
        ui_event_text(event, form.message, sizeof form.message);
        break;
    case SEND:
        if (event->kind != MITSUAMI_EVENT_KIND_CLICK)
            return;
        snprintf(form.sent, sizeof form.sent, "%s", form.subject);
        form.has_sent = true;
        form.message[0] = '\0';
        ui_set_text(form.area, MITSUAMI_TEXT_PROP_VALUE, "");
        break;
    }
    show_form();
}

static uint32_t feedback(void)
{
    form.subject[0] = form.message[0] = '\0';
    form.has_sent = false;
    uint32_t section = ui_section("Feedback");
    uint32_t subject = ui_create(MITSUAMI_KIND_TEXT_INPUT);
    ui_set_text(subject, MITSUAMI_TEXT_PROP_A11Y_LABEL, "Subject");
    ui_set_text(subject, MITSUAMI_TEXT_PROP_PLACEHOLDER, "Subject");
    ui_on(subject, form_event, (void *)SUBJECT);
    form.area = ui_create(MITSUAMI_KIND_TEXT_AREA);
    ui_set_text(form.area, MITSUAMI_TEXT_PROP_A11Y_LABEL, "Message");
    ui_set_text(form.area, MITSUAMI_TEXT_PROP_PLACEHOLDER, "What happened?");
    ui_set_number(form.area, MITSUAMI_NUMBER_PROP_LINES, 5);
    ui_on(form.area, form_event, (void *)MESSAGE);
    form.caption = ui_caption("");
    ui_check(mitsuami_set_grow(form.caption, 1), "grow");
    form.send = ui_button("Send", form_event, (void *)SEND);
    ui_set_enum(form.send, MITSUAMI_ENUM_PROP_BUTTON_ROLE, 1);
    show_form();
    uint32_t row = ui_row(SP_MD);
    ui_add(row, form.caption, form.send, 0);
    ui_add(section, subject, form.area, row, 0);
    return section;
}

static const char *const steps[] = {"Resolving", "Downloading", "Compiling", "Linking", "Testing"};

static struct {
    char text[8192];
    unsigned line;
    uint64_t timer;
    uint32_t area, count, clear, start;
} build;

static void show_build(void)
{
    ui_set_text(build.area, MITSUAMI_TEXT_PROP_VALUE, build.text);
    unsigned lines = 0;
    for (const char *p = build.text; *p; p++)
        lines += *p == '\n';
    char text[32];
    snprintf(text, sizeof text, "%u lines", lines);
    ui_set_text(build.count, MITSUAMI_TEXT_PROP_TEXT, text);
    ui_set_bool(build.clear, MITSUAMI_BOOL_PROP_ENABLED, !build.timer);
    ui_set_text(build.start, MITSUAMI_TEXT_PROP_LABEL, build.timer ? "Stop" : "Start");
}

static void stop(void)
{
    if (build.timer)
        mitsuami_cancel_timer(build.timer);
    build.timer = 0;
}

static void next_line(void *user)
{
    (void)user;
    size_t used = strlen(build.text);
    if (++build.line > 60) {
        snprintf(build.text + used, sizeof build.text - used, "     Finished\n");
        stop();
    } else {
        const char *step = steps[(build.line - 1) * UI_LEN(steps) / 60];
        snprintf(build.text + used, sizeof build.text - used, "%3u  %s unit %u\n", build.line, step, build.line);
    }
    show_build();
}

static void build_event(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)node;
    if (event->kind != MITSUAMI_EVENT_KIND_CLICK)
        return;
    if ((uintptr_t)user == 0) {
        build.text[0] = '\0';
    } else if (build.timer) {
        stop();
    } else {
        build.line = 0;
        build.timer = mitsuami_set_timer(250, true, next_line, NULL);
    }
    show_build();
}

static uint32_t build_log(void)
{
    stop();
    build.text[0] = '\0';
    uint32_t section = ui_section("Build log");
    build.area = ui_create(MITSUAMI_KIND_TEXT_AREA);
    ui_set_text(build.area, MITSUAMI_TEXT_PROP_A11Y_LABEL, "Build log");
    ui_set_number(build.area, MITSUAMI_NUMBER_PROP_LINES, 6);
    ui_set_bool(build.area, MITSUAMI_BOOL_PROP_READ_ONLY, true);
    ui_set_bool(build.area, MITSUAMI_BOOL_PROP_LINE_WRAP, false);
    ui_set_bool(build.area, MITSUAMI_BOOL_PROP_FOLLOWS_END, true);
    ui_set_enum(build.area, MITSUAMI_ENUM_PROP_TEXT_STYLE, 6);
    /* The log's timer goes with the page, as the Rust page's task does. */
    showcase_on_leave(stop);
    build.count = ui_caption("");
    ui_check(mitsuami_set_grow(build.count, 1), "grow");
    build.clear = ui_button("Clear", build_event, (void *)0);
    build.start = ui_button("Start", build_event, (void *)1);
    show_build();
    uint32_t row = ui_row(SP_MD);
    ui_add(row, build.count, build.clear, build.start, 0);
    ui_add(section, build.area, row, 0);
    return section;
}

static struct {
    char text[4096];
    uint32_t area, caption;
} play;

static void show_counts(void)
{
    unsigned lines = 0, words = 0;
    bool in_word = false;
    for (const char *p = play.text; *p; p++) {
        bool space = isspace((unsigned char)*p);
        words += !space && !in_word;
        in_word = !space;
    }
    /* As Rust's str::lines: a last line without its newline counts. */
    for (const char *p = play.text; *p;) {
        const char *end = strchr(p, '\n');
        lines++;
        p = end ? end + 1 : p + strlen(p);
    }
    char text[128];
    snprintf(text, sizeof text, "%u lines, %u words, %zu characters", lines, words, chars(play.text));
    ui_set_text(play.caption, MITSUAMI_TEXT_PROP_TEXT, text);
}

enum { TEXT, LINES, WRAPS, READ_ONLY, ENABLED };

static void play_event(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)node;
    if (event->kind != MITSUAMI_EVENT_KIND_CHANGED)
        return;
    switch ((uintptr_t)user) {
    case TEXT:
        ui_event_text(event, play.text, sizeof play.text);
        show_counts();
        break;
    case LINES:
        ui_set_number(play.area, MITSUAMI_NUMBER_PROP_LINES, event->number);
        break;
    case WRAPS:
        ui_set_bool(play.area, MITSUAMI_BOOL_PROP_LINE_WRAP, event->flag);
        break;
    case READ_ONLY:
        ui_set_bool(play.area, MITSUAMI_BOOL_PROP_READ_ONLY, event->flag);
        break;
    case ENABLED:
        ui_set_bool(play.area, MITSUAMI_BOOL_PROP_ENABLED, event->flag);
        break;
    }
}

static uint32_t toggle(const char *label, bool on, uintptr_t which)
{
    uint32_t id = ui_labelled(MITSUAMI_KIND_SWITCH, label);
    ui_set_bool(id, MITSUAMI_BOOL_PROP_CHECKED, on);
    ui_on(id, play_event, (void *)which);
    return id;
}

static uint32_t playground(void)
{
    snprintf(play.text, sizeof play.text, "%s",
             "Edit me.\nEach line ends in a newline, and a line longer than the area is wide wraps, unless it's "
             "told not to.");
    uint32_t section = ui_section("Try it");
    play.area = ui_create(MITSUAMI_KIND_TEXT_AREA);
    ui_set_text(play.area, MITSUAMI_TEXT_PROP_A11Y_LABEL, "Playground");
    ui_set_text(play.area, MITSUAMI_TEXT_PROP_VALUE, play.text);
    ui_set_number(play.area, MITSUAMI_NUMBER_PROP_LINES, 3);
    ui_on(play.area, play_event, (void *)TEXT);
    uint32_t lines = ui_labelled(MITSUAMI_KIND_NUMBER_INPUT, "Lines");
    ui_check(mitsuami_set_range(lines, 1, 12, 0), "range");
    ui_set_number(lines, MITSUAMI_NUMBER_PROP_NUMBER, 3);
    ui_on(lines, play_event, (void *)LINES);
    uint32_t lines_row = ui_row(SP_NONE);
    ui_add(lines_row, lines, 0);
    uint32_t form = ui_form();
    ui_add(form, ui_text("Lines"), lines_row, ui_text("Wraps"), toggle("Wraps", true, WRAPS), ui_text("Read-only"),
           toggle("Read-only", false, READ_ONLY), ui_text("Enabled"), toggle("Enabled", true, ENABLED), 0);
    play.caption = ui_caption("");
    show_counts();
    ui_add(section, play.area, form, play.caption, 0);
    return section;
}

static uint32_t platform_option(void)
{
    static const char sample[] =
        "A line long enough to wrap, or not, as the platform sets it: recieve, teh.\nA second line.";
    uint32_t section = ui_section("A platform option");
    uint32_t plain = ui_create(MITSUAMI_KIND_TEXT_AREA);
    ui_set_text(plain, MITSUAMI_TEXT_PROP_A11Y_LABEL, "Plain");
    ui_set_text(plain, MITSUAMI_TEXT_PROP_VALUE, sample);
    uint32_t tweaked = ui_create(MITSUAMI_KIND_TEXT_AREA);
    ui_set_text(tweaked, MITSUAMI_TEXT_PROP_A11Y_LABEL, "Tweaked");
    ui_set_text(tweaked, MITSUAMI_TEXT_PROP_VALUE, sample);
    bool gtk = ui_gtk_set_int(tweaked, "gtk_text_view_set_monospace", 1);
    ui_add(section, plain, tweaked, 0);
    ui_add(section, ui_caption(gtk ? "GTK: monospace sets the text in the fixed-width font." : "This port sets it on GTK only."), 0);
    return section;
}

uint32_t page_text_area(void)
{
    uint32_t page = ui_page();
    ui_add(page, feedback(), build_log(), playground(), platform_option(), 0);
    return page;
}
