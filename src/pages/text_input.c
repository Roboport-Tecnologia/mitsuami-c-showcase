/* Text input, as mitsuami's examples/text_input.rs:
   - a few fields: empty with a placeholder, with text, read-only,
     disabled, and one with more text than fits;
   - checked fields: an email address and a port, each with an error while
     what's typed isn't one, the message under it;
   - a playground: type, change the placeholder, say what it's for, make it
     read-only or turn it off, press Return to submit.
   - a raw platform setting, on the native field: a search icon in GTK's entry,
     AppKit's field without its bezel, Qt Quick's maximumLength, WinUI's Header
     (untested: only compiled). */

#include <stdio.h>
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

static MimiNode field(MimiNode parent, const char* label, const char* value,
                      void* on) {
  MimiNode node = mimiTextInput(parent, value, on);
  mimiSetA11yLabel(node, label);
  return node;
}

static void gallery(MimiNode page) {
  MimiNode section = ui_section(page, "Fields");
  MimiNode form = ui_form(section);
  mimiText(form, "Empty");
  MimiNode empty = field(form, "Empty", NULL, NULL);
  mimiSetPlaceholder(empty, "A placeholder");
  mimiText(form, "With text");
  field(form, "With text", "Ada Lovelace", NULL);
  mimiText(form, "Read-only");
  /* Selectable and copyable, and read as usual. */
  MimiNode read_only = field(form, "Read-only", "ABCD-1234-EFGH", NULL);
  mimiSetReadOnly(read_only, MIMI_TRUE);
  mimiText(form, "Disabled");
  MimiNode disabled = field(form, "Disabled", "Can't edit this", NULL);
  mimiSetEnabled(disabled, MIMI_FALSE);
  mimiText(form, "Long");
  field(form, "Long",
        "A line of text much longer than the field is wide, to scroll through",
        NULL);
}

/* What's wrong with an email address, if anything: an empty field isn't
   wrong yet. */
static const char* email_error(const char* text) {
  const char* at = strchr(text, '@');
  bool valid = at && at > text && strchr(at + 1, '.');
  return *text && !valid ? "An email address has a name, an @ and a domain"
                         : NULL;
}

/* As Rust's str::parse::<u16>: an optional +, then digits only, at most
   65535; and a port isn't 0. */
static const char* port_error(const char* text) {
  const char* digit = text + (*text == '+');
  bool valid = *digit != '\0';
  unsigned long port = 0;
  for (; valid && *digit; digit++) {
    valid = *digit >= '0' && *digit <= '9';
    port = port * 10 + (unsigned long)(*digit - '0');
    valid = valid && port <= 65535;
  }
  valid = valid && port > 0;
  return *text && !valid ? "A port is a number from 1 to 65535" : NULL;
}

typedef struct {
  const char* (*check)(const char*);
  MimiNode field, spacer, message;
} Checked;

/* Marks the field and shows the message under it, while there's one. */
static void check(Checked* c, const char* text) {
  const char* error = c->check(text);
  mimiSetError(c->field, error ? error : "");
  mimiSetText(c->message, error ? error : "");
  mimiSetHidden(c->spacer, !error);
  mimiSetHidden(c->message, !error);
}

static void checked_changed(void* user, MimiNode node,
                            const MimiEventDataBaseHeader* event) {
  (void)node;
  const MimiEventDataTextChanged* changed = mimiEventAsTextChanged(event);
  if (changed) check(user, changed->text);
}

static void checked_row(MimiNode form, Checked* c, const char* label,
                        const char* placeholder, const char* value) {
  mimiText(form, label);
  c->field = field(form, label, value, ui_on(checked_changed, c));
  if (placeholder) mimiSetPlaceholder(c->field, placeholder);
  c->spacer = mimiText(form, "");
  c->message = ui_caption(form, "");
  check(c, value ? value : "");
}

static void checked(MimiNode page, Checked* email, Checked* port) {
  MimiNode section = ui_section(page, "Checked");
  MimiNode form = ui_form(section);
  email->check = email_error;
  port->check = port_error;
  checked_row(form, email, "Email", "name@example.com", NULL);
  mimiSetInputPurpose(email->field, MIMI_INPUT_PURPOSE_EMAIL);
  checked_row(form, port, "Port", NULL, "8080x");
}

typedef struct {
  MimiNode name, caption;
  /* What's typed, and what was last submitted (NULL until then). */
  char *text, *submitted;
} Play;

static void show_typed(Play* p) {
  unsigned long chars = 0;
  for (const unsigned char* c = (const unsigned char*)p->text; *c; c++)
    chars += (*c & 0xc0) != 0x80;
  if (p->submitted)
    mimiSetTextf(p->caption, MIMI_TEXT_PROPERTY_TEXT,
                 "%lu characters; submitted \"%s\"", chars, p->submitted);
  else
    mimiSetTextf(p->caption, MIMI_TEXT_PROPERTY_TEXT,
                 "%lu characters; press Return to submit", chars);
}

static void placeholder_changed(void* user, MimiNode node,
                                const MimiEventDataBaseHeader* event) {
  (void)node;
  Play* p = user;
  const MimiEventDataTextChanged* changed = mimiEventAsTextChanged(event);
  if (changed) mimiSetPlaceholder(p->name, changed->text);
}

static void purpose_chosen(void* user, MimiNode node,
                           const MimiEventDataBaseHeader* event) {
  (void)node;
  static const MimiInputPurpose purposes[] = {
      MIMI_INPUT_PURPOSE_TEXT, MIMI_INPUT_PURPOSE_EMAIL, MIMI_INPUT_PURPOSE_URL,
      MIMI_INPUT_PURPOSE_PHONE};
  Play* p = user;
  const MimiEventDataSelectionChanged* chosen =
      mimiEventAsSelectionChanged(event);
  if (chosen && chosen->index < UI_LEN(purposes))
    mimiSetInputPurpose(p->name, purposes[chosen->index]);
}

static void read_only_toggled(void* user, MimiNode node,
                              const MimiEventDataBaseHeader* event) {
  (void)node;
  Play* p = user;
  const MimiEventDataToggled* toggled = mimiEventAsToggled(event);
  if (toggled) mimiSetReadOnly(p->name, toggled->checked);
}

static void enabled_toggled(void* user, MimiNode node,
                            const MimiEventDataBaseHeader* event) {
  (void)node;
  Play* p = user;
  const MimiEventDataToggled* toggled = mimiEventAsToggled(event);
  if (toggled) mimiSetEnabled(p->name, toggled->checked);
}

static void name_event(void* user, MimiNode node,
                       const MimiEventDataBaseHeader* event) {
  (void)node;
  Play* p = user;
  const MimiEventDataTextChanged* changed = mimiEventAsTextChanged(event);
  if (mimiEventAsSubmitted(event)) {
    keep(&p->submitted, p->text);
  } else if (changed) {
    keep(&p->text, changed->text);
  } else {
    return;
  }
  show_typed(p);
}

static void playground(Play* p, MimiNode page) {
  static const char* const purposes[] = {"Text", "Email", "URL", "Phone"};
  MimiNode section = ui_section(page, "Try it");
  MimiNode form = ui_form(section);
  mimiText(form, "Placeholder");
  field(form, "Placeholder", "Your name", ui_on(placeholder_changed, p));
  mimiText(form, "For");
  MimiNode purpose =
      mimiSelect(ui_row(form, MIMI_SPACING_NONE), ui_on(purpose_chosen, p));
  mimiSetLabel(purpose, "For");
  mimiSetOptions(purpose, UI_LEN(purposes), purposes);
  mimiSetSelected(purpose, 0);
  mimiText(form, "Read-only");
  mimiSwitch(form, "Read-only", ui_on(read_only_toggled, p));
  mimiText(form, "Enabled");
  MimiNode enabled = mimiSwitch(form, "Enabled", ui_on(enabled_toggled, p));
  mimiSetChecked(enabled, MIMI_TRUE);
  mimiText(form, "Name");
  p->name = field(form, "Name", NULL, ui_on(name_event, p));
  mimiSetPlaceholder(p->name, "Your name");
  keep(&p->text, "");
  p->caption = ui_caption(section, "");
  show_typed(p);
}

/* The platform's own setting for a field, past what mitsuami's props say.
   It runs again when they change: setting the same again changes
   nothing. */
#if defined(__APPLE__)
static void bezel_off(MimiNode node, void* field, void* user) {
  (void)node;
  (void)user;
  ((void (*)(void*, SEL, BOOL))objc_msgSend)(
      field, sel_registerName("setBezeled:"), NO);
}
#elif !defined(_WIN32) && !defined(SHOWCASE_KDE)
static void search_icon(MimiNode node, void* entry, void* user) {
  (void)node;
  (void)user;
  void (*set_icon)(void*, int, const char*);
  *(void**)&set_icon = ui_gtk_function("gtk_entry_set_icon_from_icon_name");
  /* GTK_ENTRY_ICON_PRIMARY */
  if (set_icon) set_icon(entry, 0, "system-search-symbolic");
}
#endif

#if defined(SHOWCASE_KDE)
/* `set` is the extension's setter, looked up when the page is built: a
   tweak makes no mimi calls. */
static void max_length(MimiNode node, void* item, void* user) {
  (void)node;
  const PFN_mimiSetQtIntPropertyROP* set = user;
  ui_check((*set)(item, "maximumLength", 8), "maximumLength");
}
#elif defined(_WIN32)
/* `set` is the extension's setter, looked up when the page is built: a
   tweak makes no mimi calls. */
static void header(MimiNode node, void* element, void* user) {
  (void)node;
  const PFN_mimiSetWinUiPropertyROP* set = user;
  ui_check((*set)(element, "Header", "Name"), "Header");
}
#endif

static void platform_option(PFN_mimiSetQtIntPropertyROP* qt,
                            PFN_mimiSetWinUiPropertyROP* winui, MimiNode page) {
  (void)qt;
  (void)winui;
  MimiNode section = ui_section(page, "A platform option");
  MimiNode plain = field(section, "Plain", NULL, NULL);
  mimiSetPlaceholder(plain, "Plain");
  MimiNode tweaked = field(section, "Tweaked", NULL, NULL);
  mimiSetPlaceholder(tweaked, "Tweaked");
#if defined(__APPLE__)
  const char* about =
      ui_appkit_tweak(tweaked, bezel_off, NULL)
          ? "AppKit: bezeled off draws the field without its border, as "
            "fields edited in place are."
          : "This port doesn't set it here.";
#elif defined(_WIN32)
  *winui =
      (PFN_mimiSetWinUiPropertyROP)ui_proc(tweaked, "mimiSetWinUiPropertyROP");
  const char* about = *winui && ui_winui_tweak(tweaked, header, winui)
                          ? "WinUI: Header draws a caption above the text box, "
                            "WinUI's own way to label it."
                          : "This port doesn't set it here.";
#elif defined(SHOWCASE_KDE)
  *qt =
      (PFN_mimiSetQtIntPropertyROP)ui_proc(tweaked, "mimiSetQtIntPropertyROP");
  const char* about = *qt && ui_qt_tweak(tweaked, max_length, qt)
                          ? "Qt Quick: maximumLength stops the field at 8 "
                            "characters: type to see."
                          : "This port doesn't set it here.";
#else
  bool gtk = ui_gtk_function("gtk_entry_set_icon_from_icon_name") &&
             ui_gtk_tweak(tweaked, search_icon, NULL);
  const char* about = gtk ? "GTK: an entry can show icons at either end; "
                            "this one a search icon."
                          : "This port doesn't set it here.";
#endif
  ui_caption(section, about);
}

typedef struct {
  Checked email, port;
  Play play;
  /* The platform option's Qt setter. */
  PFN_mimiSetQtIntPropertyROP qt;
  /* Its WinUI setter. */
  PFN_mimiSetWinUiPropertyROP winui;
} State;

/* Frees the playground's text. */
static void gone(void* user, MimiNode node,
                 const MimiEventDataBaseHeader* event) {
  (void)node;
  (void)event;
  State* s = user;
  free(s->play.text);
  free(s->play.submitted);
}

void page_text_input(Showcase* app, MimiNode parent) {
  (void)app;
  State* s = ui_new(sizeof *s);
  MimiNode page = ui_page(parent, s, gone);
  gallery(page);
  checked(page, &s->email, &s->port);
  playground(&s->play, page);
  platform_option(&s->qt, &s->winui, page);
}
