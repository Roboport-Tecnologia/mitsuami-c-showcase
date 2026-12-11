/* Password input, as mitsuami's examples/password_input.rs:
   - a sign-in form: Return in the password field signs in;
   - a playground: a new password and its confirmation, which must match
     (the confirmation has an error while they don't), and a switch to
     turn the fields off.
   - a raw platform setting: GTK's peek icon. */

#include <stdio.h>
#include <string.h>

#include "pages.h"
#include "ui.h"

static uint32_t field(uint32_t kind, const char *label, const char *placeholder)
{
    uint32_t id = ui_create(kind);
    ui_set_text(id, MITSUAMI_TEXT_PROP_A11Y_LABEL, label);
    if (placeholder)
        ui_set_text(id, MITSUAMI_TEXT_PROP_PLACEHOLDER, placeholder);
    return id;
}

static struct {
    char user[256], password[256];
    uint32_t caption, button;
} sign;

static void submit(void)
{
    if (!sign.password[0])
        return;
    char text[300];
    if (sign.user[0])
        snprintf(text, sizeof text, "Signed in as %s", sign.user);
    else
        snprintf(text, sizeof text, "Signed in");
    ui_set_text(sign.caption, MITSUAMI_TEXT_PROP_TEXT, text);
}

enum { USER, PASSWORD, BUTTON };

static void sign_event(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)node;
    uintptr_t which = (uintptr_t)user;
    if ((which == PASSWORD && event->kind == MITSUAMI_EVENT_KIND_SUBMIT) ||
        (which == BUTTON && event->kind == MITSUAMI_EVENT_KIND_CLICK)) {
        submit();
    } else if (event->kind == MITSUAMI_EVENT_KIND_CHANGED) {
        ui_event_text(event, which == USER ? sign.user : sign.password, sizeof sign.user);
        ui_set_bool(sign.button, MITSUAMI_BOOL_PROP_ENABLED, sign.password[0] != '\0');
    }
}

static uint32_t sign_in(void)
{
    sign.user[0] = sign.password[0] = '\0';
    uint32_t section = ui_section("Sign in");
    uint32_t form = ui_form();
    uint32_t user = field(MITSUAMI_KIND_TEXT_INPUT, "User", "Name or email");
    ui_on(user, sign_event, (void *)USER);
    uint32_t password = field(MITSUAMI_KIND_PASSWORD_INPUT, "Password", "Required");
    ui_on(password, sign_event, (void *)PASSWORD);
    ui_add(form, ui_text("User"), user, ui_text("Password"), password, 0);
    sign.caption = ui_caption("Press Return in the password field to sign in");
    ui_check(mitsuami_set_grow(sign.caption, 1), "grow");
    sign.button = ui_button("Sign in", sign_event, (void *)BUTTON);
    ui_set_enum(sign.button, MITSUAMI_ENUM_PROP_BUTTON_ROLE, 1);
    ui_set_bool(sign.button, MITSUAMI_BOOL_PROP_ENABLED, false);
    uint32_t row = ui_row(SP_MD);
    ui_add(row, sign.caption, sign.button, 0);
    ui_add(section, form, row, 0);
    return section;
}

static struct {
    char new_password[256], confirm[256];
    uint32_t new_field, confirm_field, caption;
} play;

static void show_match(void)
{
    size_t length = 0;
    for (const unsigned char *p = (const unsigned char *)play.new_password; *p; p++)
        length += (*p & 0xc0) != 0x80;
    bool match = strcmp(play.new_password, play.confirm) == 0;
    ui_set_text(play.confirm_field, MITSUAMI_TEXT_PROP_ERROR,
                play.confirm[0] && !match ? "The passwords don't match" : "");
    char text[128];
    if (!play.new_password[0])
        snprintf(text, sizeof text, "Type a new password");
    else if (!play.confirm[0])
        snprintf(text, sizeof text, "%zu characters; now confirm it", length);
    else
        snprintf(text, sizeof text, "%zu characters; they %s", length, match ? "match" : "don't match");
    ui_set_text(play.caption, MITSUAMI_TEXT_PROP_TEXT, text);
}

enum { NEW, CONFIRM, ENABLED };

static void play_event(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)node;
    if (event->kind != MITSUAMI_EVENT_KIND_CHANGED)
        return;
    switch ((uintptr_t)user) {
    case NEW:
        ui_event_text(event, play.new_password, sizeof play.new_password);
        break;
    case CONFIRM:
        ui_event_text(event, play.confirm, sizeof play.confirm);
        break;
    case ENABLED:
        ui_set_bool(play.new_field, MITSUAMI_BOOL_PROP_ENABLED, event->flag);
        ui_set_bool(play.confirm_field, MITSUAMI_BOOL_PROP_ENABLED, event->flag);
        return;
    }
    show_match();
}

static uint32_t playground(void)
{
    play.new_password[0] = play.confirm[0] = '\0';
    uint32_t section = ui_section("Try it");
    uint32_t form = ui_form();
    play.new_field = field(MITSUAMI_KIND_PASSWORD_INPUT, "New password", NULL);
    ui_on(play.new_field, play_event, (void *)NEW);
    play.confirm_field = field(MITSUAMI_KIND_PASSWORD_INPUT, "Confirm password", NULL);
    ui_on(play.confirm_field, play_event, (void *)CONFIRM);
    uint32_t enabled = ui_labelled(MITSUAMI_KIND_SWITCH, "Enabled");
    ui_set_bool(enabled, MITSUAMI_BOOL_PROP_CHECKED, true);
    ui_on(enabled, play_event, (void *)ENABLED);
    ui_add(form, ui_text("New"), play.new_field, ui_text("Confirm"), play.confirm_field, ui_text("Enabled"), enabled,
           0);
    play.caption = ui_caption("");
    show_match();
    ui_add(section, form, play.caption, 0);
    return section;
}

static uint32_t platform_option(void)
{
    uint32_t section = ui_section("A platform option");
    uint32_t plain = field(MITSUAMI_KIND_PASSWORD_INPUT, "Plain", NULL);
    ui_set_text(plain, MITSUAMI_TEXT_PROP_VALUE, "correct horse");
    uint32_t tweaked = field(MITSUAMI_KIND_PASSWORD_INPUT, "Tweaked", NULL);
    ui_set_text(tweaked, MITSUAMI_TEXT_PROP_VALUE, "correct horse");
    bool gtk = ui_gtk_set_int(tweaked, "gtk_password_entry_set_show_peek_icon", 1);
    ui_add(section, plain, tweaked, 0);
    ui_add(section, ui_caption(gtk ? "GTK: show-peek-icon adds the eye button that shows the password." : "This port sets it on GTK only."), 0);
    return section;
}

uint32_t page_password_input(void)
{
    uint32_t page = ui_page();
    ui_add(page, sign_in(), playground(), platform_option(), 0);
    return page;
}
