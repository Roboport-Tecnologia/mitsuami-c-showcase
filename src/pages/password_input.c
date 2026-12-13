/* Password input, as mitsuami's examples/password_input.rs:
   - a sign-in form: Return in the password field signs in;
   - a playground: a new password and its confirmation, which must match
     (the confirmation has an error while they don't), and a switch to
     turn the fields off.
   - a raw platform setting, on the native field: GTK's peek icon, AppKit's
     field that echoes no bullets, Kirigami's showPassword, WinUI's
     PasswordChar (untested: only compiled). */

#include <stdlib.h>
#include <string.h>

#if defined(__APPLE__)
#include <objc/message.h>
#include <objc/runtime.h>
#endif

#include <mitsuami/mitsuami_rop_qt_native.h>
#include <mitsuami/mitsuami_rop_winui_native.h>

#include "pages.h"

/* Text of any length, kept in the page's state: freed with it. */
static void keep(char** kept, const char* text) {
  size_t size = strlen(text) + 1;
  char* grown = realloc(*kept, size);
  if (!grown) abort();
  memcpy(grown, text, size);
  *kept = grown;
}

static MimiNode field(MimiNode parent, MimiNodeKind kind, const char* label,
                      const char* placeholder, void* on) {
  MimiNode node = kind == MIMI_NODE_KIND_PASSWORD_INPUT
                      ? mimiPasswordInput(parent, .userData = on)
                      : mimiTextInput(parent, .userData = on);
  mimiSetA11yLabel(node, label);
  if (placeholder) mimiSetPlaceholder(node, placeholder);
  return node;
}

typedef struct {
  char *user, *password;
  MimiNode caption, button;
} Sign;

static void submit(Sign* s) {
  if (!s->password[0]) return;
  if (s->user[0])
    mimiSetTextf(s->caption, MIMI_TEXT_PROPERTY_TEXT, "Signed in as %s",
                 s->user);
  else
    mimiSetText(s->caption, "Signed in");
}

static void user_changed(void* user, MimiNode node,
                         const MimiEventDataBaseHeader* event) {
  (void)node;
  Sign* s = user;
  const MimiEventDataTextChanged* changed = mimiEventAsTextChanged(event);
  if (changed) keep(&s->user, changed->text);
}

static void password_event(void* user, MimiNode node,
                           const MimiEventDataBaseHeader* event) {
  (void)node;
  Sign* s = user;
  const MimiEventDataTextChanged* changed = mimiEventAsTextChanged(event);
  if (mimiEventAsSubmitted(event)) {
    submit(s);
  } else if (changed) {
    keep(&s->password, changed->text);
    mimiSetEnabled(s->button, s->password[0] != '\0');
  }
}

static void sign_clicked(void* user, MimiNode node,
                         const MimiEventDataBaseHeader* event) {
  (void)node;
  if (mimiEventAsClicked(event)) submit(user);
}

static void sign_in(Sign* s, MimiNode page) {
  keep(&s->user, "");
  keep(&s->password, "");
  MimiNode section = ui_section(page, "Sign in");
  MimiNode form = ui_form(section);
  mimiText(form, "User");
  field(form, MIMI_NODE_KIND_TEXT_INPUT, "User", "Name or email",
        ui_on(user_changed, s));
  mimiText(form, "Password");
  field(form, MIMI_NODE_KIND_PASSWORD_INPUT, "Password", "Required",
        ui_on(password_event, s));
  MimiNode row = ui_row(section, MIMI_SPACING_MD);
  s->caption =
      mimiText(row, "Press Return in the password field to sign in", .grow = 1);
  mimiSetTextStyle(s->caption, MIMI_TEXT_STYLE_CAPTION);
  s->button = mimiButton(row, "Sign in", ui_on(sign_clicked, s));
  mimiSetButtonRole(s->button, MIMI_BUTTON_ROLE_DEFAULT);
  mimiSetEnabled(s->button, MIMI_FALSE);
}

typedef struct {
  char *new_password, *confirm;
  MimiNode new_field, confirm_field, caption;
} Play;

static void show_match(Play* p) {
  unsigned long length = 0;
  for (const unsigned char* c = (const unsigned char*)p->new_password; *c; c++)
    length += (*c & 0xc0) != 0x80;
  bool match = strcmp(p->new_password, p->confirm) == 0;
  mimiSetError(p->confirm_field,
               p->confirm[0] && !match ? "The passwords don't match" : "");
  if (!p->new_password[0])
    mimiSetText(p->caption, "Type a new password");
  else if (!p->confirm[0])
    mimiSetTextf(p->caption, MIMI_TEXT_PROPERTY_TEXT,
                 "%lu characters; now confirm it", length);
  else
    mimiSetTextf(p->caption, MIMI_TEXT_PROPERTY_TEXT, "%lu characters; they %s",
                 length, match ? "match" : "don't match");
}

static void new_changed(void* user, MimiNode node,
                        const MimiEventDataBaseHeader* event) {
  (void)node;
  Play* p = user;
  const MimiEventDataTextChanged* changed = mimiEventAsTextChanged(event);
  if (!changed) return;
  keep(&p->new_password, changed->text);
  show_match(p);
}

static void confirm_changed(void* user, MimiNode node,
                            const MimiEventDataBaseHeader* event) {
  (void)node;
  Play* p = user;
  const MimiEventDataTextChanged* changed = mimiEventAsTextChanged(event);
  if (!changed) return;
  keep(&p->confirm, changed->text);
  show_match(p);
}

static void enabled_toggled(void* user, MimiNode node,
                            const MimiEventDataBaseHeader* event) {
  (void)node;
  Play* p = user;
  const MimiEventDataToggled* toggled = mimiEventAsToggled(event);
  if (!toggled) return;
  mimiSetEnabled(p->new_field, toggled->checked);
  mimiSetEnabled(p->confirm_field, toggled->checked);
}

static void playground(Play* p, MimiNode page) {
  keep(&p->new_password, "");
  keep(&p->confirm, "");
  MimiNode section = ui_section(page, "Try it");
  MimiNode form = ui_form(section);
  mimiText(form, "New");
  p->new_field = field(form, MIMI_NODE_KIND_PASSWORD_INPUT, "New password",
                       NULL, ui_on(new_changed, p));
  mimiText(form, "Confirm");
  p->confirm_field = field(form, MIMI_NODE_KIND_PASSWORD_INPUT,
                           "Confirm password", NULL, ui_on(confirm_changed, p));
  mimiText(form, "Enabled");
  MimiNode enabled = mimiSwitch(form, "Enabled", ui_on(enabled_toggled, p));
  mimiSetChecked(enabled, MIMI_TRUE);
  p->caption = ui_caption(section, "");
  show_match(p);
}

/* The platform's own setting for a field, past what mitsuami's props say.
   It runs again when they change: setting the same again changes
   nothing. */
#if defined(__APPLE__)
static void no_bullets(MimiNode node, void* field, void* user) {
  (void)node;
  (void)user;
  void* cell =
      ((void* (*)(void*, SEL))objc_msgSend)(field, sel_registerName("cell"));
  Class secure = (Class)objc_getClass("NSSecureTextFieldCell");
  if (!cell || !secure ||
      !((BOOL (*)(void*, SEL, Class))objc_msgSend)(
          cell, sel_registerName("isKindOfClass:"), secure))
    return;
  ((void (*)(void*, SEL, BOOL))objc_msgSend)(
      cell, sel_registerName("setEchosBullets:"), NO);
}
#endif

#if defined(SHOWCASE_KDE)
/* `set` is the extension's setter, looked up when the page is built: a
   tweak makes no mimi calls. */
static void shown(MimiNode node, void* item, void* user) {
  (void)node;
  const PFN_mimiSetQtBoolPropertyROP* set = user;
  ui_check((*set)(item, "showPassword", MIMI_TRUE), "showPassword");
}
#elif defined(_WIN32)
/* `set` is the extension's setter, looked up when the page is built: a
   tweak makes no mimi calls. */
static void asterisks(MimiNode node, void* element, void* user) {
  (void)node;
  const PFN_mimiSetWinUiPropertyROP* set = user;
  ui_check((*set)(element, "PasswordChar", "*"), "PasswordChar");
}
#endif

static void platform_option(PFN_mimiSetQtBoolPropertyROP* qt,
                            PFN_mimiSetWinUiPropertyROP* winui, MimiNode page) {
  (void)qt;
  (void)winui;
  MimiNode section = ui_section(page, "A platform option");
  MimiNode plain =
      field(section, MIMI_NODE_KIND_PASSWORD_INPUT, "Plain", NULL, NULL);
  mimiSetValue(plain, "correct horse");
  MimiNode tweaked =
      field(section, MIMI_NODE_KIND_PASSWORD_INPUT, "Tweaked", NULL, NULL);
  mimiSetValue(tweaked, "correct horse");
#if defined(__APPLE__)
  const char* about =
      ui_appkit_tweak(tweaked, no_bullets, NULL)
          ? "AppKit: echosBullets off shows nothing as you type, not even "
            "bullets."
          : "This port doesn't set it here.";
#elif defined(_WIN32)
  *winui =
      (PFN_mimiSetWinUiPropertyROP)ui_proc(tweaked, "mimiSetWinUiPropertyROP");
  const char* about = *winui && ui_winui_tweak(tweaked, asterisks, winui)
                          ? "WinUI: PasswordChar hides the text behind "
                            "asterisks instead of dots."
                          : "This port doesn't set it here.";
#elif defined(SHOWCASE_KDE)
  *qt = (PFN_mimiSetQtBoolPropertyROP)ui_proc(tweaked,
                                              "mimiSetQtBoolPropertyROP");
  const char* about = *qt && ui_qt_tweak(tweaked, shown, qt)
                          ? "Kirigami: showPassword starts with the password "
                            "shown; the eye button hides it."
                          : "This port doesn't set it here.";
#else
  static const UiGtkInt peek = {"gtk_password_entry_set_show_peek_icon", 1};
  const char* about = ui_gtk_set_int(tweaked, &peek)
                          ? "GTK: show-peek-icon adds the eye button that "
                            "shows the password."
                          : "This port doesn't set it here.";
#endif
  ui_caption(section, about);
}

typedef struct {
  Sign sign;
  Play play;
  /* The platform option's Qt setter. */
  PFN_mimiSetQtBoolPropertyROP qt;
  /* Its WinUI setter. */
  PFN_mimiSetWinUiPropertyROP winui;
} State;

/* Frees what was typed. */
static void gone(void* user, MimiNode node,
                 const MimiEventDataBaseHeader* event) {
  (void)node;
  (void)event;
  State* s = user;
  free(s->sign.user);
  free(s->sign.password);
  free(s->play.new_password);
  free(s->play.confirm);
}

void page_password_input(Showcase* app, MimiNode parent) {
  (void)app;
  State* s = ui_new(sizeof *s);
  MimiNode page = ui_page(parent, s, gone);
  sign_in(&s->sign, page);
  playground(&s->play, page);
  platform_option(&s->qt, &s->winui, page);
}
