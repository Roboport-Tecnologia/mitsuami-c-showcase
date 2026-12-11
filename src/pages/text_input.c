/* Text input, as mitsuami's examples/text_input.rs:
   - a few fields: empty with a placeholder, with text, read-only,
     disabled, and one with more text than fits;
   - checked fields: an email address and a port, each with an error while
     what's typed isn't one, the message under it;
   - a playground: type, change the placeholder, say what it's for, make it
     read-only or turn it off, press Return to submit.
   - a raw platform setting: a search icon in GTK's entry. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pages.h"
#include "ui.h"

static uint32_t field(const char *label, const char *value)
{
    uint32_t id = ui_create(MITSUAMI_KIND_TEXT_INPUT);
    ui_set_text(id, MITSUAMI_TEXT_PROP_A11Y_LABEL, label);
    if (value)
        ui_set_text(id, MITSUAMI_TEXT_PROP_VALUE, value);
    return id;
}

static uint32_t gallery(void)
{
    uint32_t section = ui_section("Fields");
    uint32_t form = ui_form();
    uint32_t empty = field("Empty", NULL);
    ui_set_text(empty, MITSUAMI_TEXT_PROP_PLACEHOLDER, "A placeholder");
    /* Selectable and copyable, and read as usual. */
    uint32_t read_only = field("Read-only", "ABCD-1234-EFGH");
    ui_set_bool(read_only, MITSUAMI_BOOL_PROP_READ_ONLY, true);
    uint32_t disabled = field("Disabled", "Can't edit this");
    ui_set_bool(disabled, MITSUAMI_BOOL_PROP_ENABLED, false);
    ui_add(form, ui_text("Empty"), empty, ui_text("With text"), field("With text", "Ada Lovelace"),
           ui_text("Read-only"), read_only, ui_text("Disabled"), disabled, ui_text("Long"),
           field("Long", "A line of text much longer than the field is wide, to scroll through"), 0);
    ui_add(section, form, 0);
    return section;
}

/* What's wrong with an email address, if anything: an empty field isn't
   wrong yet. */
static const char *email_error(const char *text)
{
    const char *at = strchr(text, '@');
    bool valid = at && at > text && strchr(at + 1, '.');
    return *text && !valid ? "An email address has a name, an @ and a domain" : NULL;
}

static const char *port_error(const char *text)
{
    char *end;
    long port = strtol(text, &end, 10);
    bool valid = *end == '\0' && port > 0 && port <= 65535;
    return *text && !valid ? "A port is a number from 1 to 65535" : NULL;
}

typedef struct {
    const char *(*check)(const char *);
    uint32_t field, spacer, message;
} Checked;

static Checked email, port;

/* Marks the field and shows the message under it, while there's one. */
static void check(Checked *c, const char *text)
{
    const char *error = c->check(text);
    ui_set_text(c->field, MITSUAMI_TEXT_PROP_ERROR, error ? error : "");
    ui_set_text(c->message, MITSUAMI_TEXT_PROP_TEXT, error ? error : "");
    ui_check(mitsuami_set_hidden(c->spacer, !error), "hidden");
    ui_check(mitsuami_set_hidden(c->message, !error), "hidden");
}

static void checked_event(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)node;
    char text[256];
    if (event->kind == MITSUAMI_EVENT_KIND_CHANGED)
        check(user, ui_event_text(event, text, sizeof text));
}

static void checked_row(uint32_t form, Checked *c, const char *label, const char *placeholder, const char *value)
{
    c->field = field(label, value);
    if (placeholder)
        ui_set_text(c->field, MITSUAMI_TEXT_PROP_PLACEHOLDER, placeholder);
    ui_on(c->field, checked_event, c);
    c->spacer = ui_text("");
    c->message = ui_caption("");
    ui_add(form, ui_text(label), c->field, c->spacer, c->message, 0);
    check(c, value ? value : "");
}

static uint32_t checked(void)
{
    uint32_t section = ui_section("Checked");
    uint32_t form = ui_form();
    email.check = email_error;
    port.check = port_error;
    checked_row(form, &email, "Email", "name@example.com", NULL);
    ui_set_enum(email.field, MITSUAMI_ENUM_PROP_INPUT_PURPOSE, 1);
    checked_row(form, &port, "Port", NULL, "8080x");
    ui_add(section, form, 0);
    return section;
}

static struct {
    uint32_t name, caption;
    char text[256], submitted[256];
    bool has_submitted;
} play;

enum { PLACEHOLDER, PURPOSE, READ_ONLY, ENABLED, NAME };

static void show_typed(void)
{
    size_t chars = 0;
    for (const unsigned char *p = (const unsigned char *)play.text; *p; p++)
        chars += (*p & 0xc0) != 0x80;
    char text[600];
    if (play.has_submitted)
        snprintf(text, sizeof text, "%zu characters; submitted \"%s\"", chars, play.submitted);
    else
        snprintf(text, sizeof text, "%zu characters; press Return to submit", chars);
    ui_set_text(play.caption, MITSUAMI_TEXT_PROP_TEXT, text);
}

static void play_event(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)node;
    char text[256];
    uintptr_t which = (uintptr_t)user;
    if (which == NAME && event->kind == MITSUAMI_EVENT_KIND_SUBMIT) {
        snprintf(play.submitted, sizeof play.submitted, "%s", play.text);
        play.has_submitted = true;
        show_typed();
        return;
    }
    if (event->kind != MITSUAMI_EVENT_KIND_CHANGED)
        return;
    switch (which) {
    case PLACEHOLDER:
        ui_set_text(play.name, MITSUAMI_TEXT_PROP_PLACEHOLDER, ui_event_text(event, text, sizeof text));
        break;
    case PURPOSE:
        ui_set_enum(play.name, MITSUAMI_ENUM_PROP_INPUT_PURPOSE, (uint32_t)event->index);
        break;
    case READ_ONLY:
        ui_set_bool(play.name, MITSUAMI_BOOL_PROP_READ_ONLY, event->flag);
        break;
    case ENABLED:
        ui_set_bool(play.name, MITSUAMI_BOOL_PROP_ENABLED, event->flag);
        break;
    case NAME:
        ui_event_text(event, play.text, sizeof play.text);
        show_typed();
        break;
    }
}

static uint32_t on(uint32_t id, uintptr_t which)
{
    ui_on(id, play_event, (void *)which);
    return id;
}

static uint32_t playground(void)
{
    static const char *const purposes[] = {"Text", "Email", "URL", "Phone"};
    play.text[0] = '\0';
    play.has_submitted = false;
    uint32_t section = ui_section("Try it");
    uint32_t form = ui_form();
    uint32_t purpose = on(ui_select("For", purposes, 4, 0), PURPOSE);
    uint32_t purpose_row = ui_row(SP_NONE);
    ui_add(purpose_row, purpose, 0);
    uint32_t read_only = on(ui_labelled(MITSUAMI_KIND_SWITCH, "Read-only"), READ_ONLY);
    uint32_t enabled = on(ui_labelled(MITSUAMI_KIND_SWITCH, "Enabled"), ENABLED);
    ui_set_bool(enabled, MITSUAMI_BOOL_PROP_CHECKED, true);
    play.name = on(field("Name", NULL), NAME);
    ui_set_text(play.name, MITSUAMI_TEXT_PROP_PLACEHOLDER, "Your name");
    ui_add(form, ui_text("Placeholder"), on(field("Placeholder", "Your name"), PLACEHOLDER), ui_text("For"),
           purpose_row, ui_text("Read-only"), read_only, ui_text("Enabled"), enabled, ui_text("Name"), play.name,
           0);
    play.caption = ui_caption("");
    show_typed();
    ui_add(section, form, play.caption, 0);
    return section;
}

static void search_icon(void *user, void *entry)
{
    (void)user;
    void (*set_icon)(void *, int, const char *);
    *(void **)&set_icon = ui_gtk_function("gtk_entry_set_icon_from_icon_name");
    /* GTK_ENTRY_ICON_PRIMARY */
    set_icon(entry, 0, "system-search-symbolic");
}

static uint32_t platform_option(void)
{
    uint32_t section = ui_section("A platform option");
    uint32_t plain = field("Plain", NULL);
    ui_set_text(plain, MITSUAMI_TEXT_PROP_PLACEHOLDER, "Plain");
    uint32_t tweaked = field("Tweaked", NULL);
    ui_set_text(tweaked, MITSUAMI_TEXT_PROP_PLACEHOLDER, "Tweaked");
    bool gtk = ui_gtk_function("gtk_entry_set_icon_from_icon_name") != NULL;
    if (gtk)
        ui_check(mitsuami_set_native_tweak(tweaked, search_icon, NULL), "native tweak");
    ui_add(section, plain, tweaked,
           ui_caption(gtk ? "GTK: an entry can show icons at either end; this one a search icon." : "This port sets it on GTK only."), 0);
    return section;
}

uint32_t page_text_input(void)
{
    uint32_t page = ui_page();
    ui_add(page, gallery(), checked(), playground(), platform_option(), 0);
    return page;
}
