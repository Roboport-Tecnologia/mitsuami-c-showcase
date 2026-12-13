/* Split buttons, as mitsuami's examples/split_button.rs. Click a button
   for its own action, or its arrow for a menu of others.
   - A gallery: a caption, an icon before it, the icon alone, borderless,
     and disabled.
   - A rebase stopped at a commit: Continue applies the next one; its menu
     commits the message typed as the commit to edit (only once there's
     one), skips the commit, or aborts.
   - a raw platform setting, through the platform's native tweak: GTK's
     direction up, AppKit's unified combo button, Qt Quick's flat buttons,
     WinUI's corner radius (untested: only compiled). */

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#if defined(__APPLE__)
#include <objc/message.h>
#include <objc/runtime.h>
#endif

#include <mitsuami/mitsuami_rop_qt_native.h>
#include <mitsuami/mitsuami_rop_winui_native.h>

#include "pages.h"

#define PLUS UI_ICON("plus", "list-add-symbolic", "list-add", "\xEE\x9C\x90")

static void set_menu(MimiNode button, const MimiMenuItem* items,
                     uint32_t count) {
  ui_check(mimiSetMenu(button, MIMI_MENU_TARGET_BUTTON_MENU, count, items),
           "menu");
}

/* A split button with the gallery's and the platform option's menu. */
static MimiNode split(MimiNode row, const char* label) {
  const MimiMenuItem menu[] = {
      MIMI_MENU_ITEM(1, "Folder\xE2\x80\xA6"),
      MIMI_MENU_ITEM(2, "Disc image\xE2\x80\xA6"),
  };
  MimiNode button = mimiSplitButton(row, label);
  set_menu(button, menu, UI_LEN(menu));
  return button;
}

static void add_button(MimiNode row, const char* icon, MimiBool32 icon_only,
                       MimiButtonStyle style, MimiBool32 enabled) {
  MimiNode button = split(row, "Add");
  if (icon) mimiSetIcon(button, icon);
  if (icon_only) {
    mimiSetIconOnly(button, MIMI_TRUE);
    mimiSetTooltip(button, "Add");
  }
  mimiSetButtonStyle(button, style);
  mimiSetEnabled(button, enabled);
}

static void gallery(MimiNode page) {
  MimiNode section = ui_section(page, "Split buttons");
  MimiNode row = ui_row(section, MIMI_SPACING_MD);
  add_button(row, NULL, MIMI_FALSE, MIMI_BUTTON_STYLE_AUTOMATIC, MIMI_TRUE);
  add_button(row, PLUS, MIMI_FALSE, MIMI_BUTTON_STYLE_AUTOMATIC, MIMI_TRUE);
  add_button(row, PLUS, MIMI_TRUE, MIMI_BUTTON_STYLE_AUTOMATIC, MIMI_TRUE);
  add_button(row, PLUS, MIMI_FALSE, MIMI_BUTTON_STYLE_BORDERLESS, MIMI_TRUE);
  add_button(row, NULL, MIMI_FALSE, MIMI_BUTTON_STYLE_AUTOMATIC, MIMI_FALSE);
}

/* The commits the rebase applies, in order. */
static const char* const commits[] = {"Add the parser", "Fix a typo",
                                      "Speed up the lexer", "Update the docs"};

enum { COMMIT_TO_EDIT = 1, SKIP, ABORT };

typedef struct {
  /* The commit it stopped at; past the end, it's done. */
  size_t at;
  /* The message typed, the page's: freed when it goes. */
  char* message;
  MimiNode status, field, button, log_text;
  /* The platform option's Qt setter. */
  PFN_mimiSetQtBoolPropertyROP qt;
  /* Its WinUI setter. */
  PFN_mimiSetWinUiPropertyROP winui;
} Page;

static void gone(void* user, MimiNode node,
                 const MimiEventDataBaseHeader* event) {
  (void)node;
  (void)event;
  Page* p = user;
  free(p->message);
}

static void set_message(Page* p, const char* text) {
  size_t length = strlen(text);
  free(p->message);
  p->message = ui_new(length + 1);
  memcpy(p->message, text, length);
}

/* The message without the space around it: where it starts, and how long
   it is. */
static const char* trimmed(const char* text, int* length) {
  while (*text && isspace((unsigned char)*text)) text++;
  size_t n = strlen(text);
  while (n > 0 && isspace((unsigned char)text[n - 1])) n--;
  *length = (int)n;
  return text;
}

static void show_rebase(Page* p) {
  bool done = p->at >= UI_LEN(commits);
  if (done)
    mimiSetText(p->status, "The rebase is done");
  else
    mimiSetTextf(p->status, MIMI_TEXT_PROPERTY_TEXT,
                 "Rebasing: commit %lu of %lu, \xE2\x80\x9C%s\xE2\x80\x9D",
                 (unsigned long)p->at + 1, (unsigned long)UI_LEN(commits),
                 commits[p->at]);
  mimiSetEnabled(p->field, !done);
  mimiSetEnabled(p->button, !done);
  int length;
  trimmed(p->message, &length);
  bool typed = length > 0;
  const MimiMenuItem menu[] = {
      MIMI_MENU_ITEM(COMMIT_TO_EDIT, "Commit to Edit", .disabled = !typed),
      MIMI_MENU_ITEM(SKIP, "Skip"),
      MIMI_MENU_SEPARATOR,
      MIMI_MENU_ITEM(ABORT, "Abort"),
  };
  set_menu(p->button, menu, UI_LEN(menu));
}

static void clear_message(Page* p) {
  set_message(p, "");
  mimiSetValue(p->field, "");
}

static void typed(void* user, MimiNode node,
                  const MimiEventDataBaseHeader* event) {
  (void)node;
  Page* p = user;
  const MimiEventDataTextChanged* changed = mimiEventAsTextChanged(event);
  if (!changed) return;
  set_message(p, changed->text);
  show_rebase(p);
}

static void continued(void* user, MimiNode node,
                      const MimiEventDataBaseHeader* event) {
  (void)node;
  Page* p = user;
  const char* subject = p->at < UI_LEN(commits) ? commits[p->at] : "";
  const MimiEventDataMenuItemChosen* chosen = mimiEventAsMenuItemChosen(event);
  if (mimiEventAsClicked(event)) {
    mimiSetTextf(p->log_text, MIMI_TEXT_PROPERTY_TEXT,
                 "Applied \xE2\x80\x9C%s\xE2\x80\x9D", subject);
    p->at++;
  } else if (chosen && chosen->itemId == COMMIT_TO_EDIT) {
    int length;
    const char* message = trimmed(p->message, &length);
    mimiSetTextf(p->log_text, MIMI_TEXT_PROPERTY_TEXT,
                 "Committed \xE2\x80\x9C%.*s\xE2\x80\x9D", length, message);
    p->at++;
    clear_message(p);
  } else if (chosen && chosen->itemId == SKIP) {
    mimiSetTextf(p->log_text, MIMI_TEXT_PROPERTY_TEXT,
                 "Skipped \xE2\x80\x9C%s\xE2\x80\x9D", subject);
    p->at++;
  } else if (chosen && chosen->itemId == ABORT) {
    p->at = 1;
    clear_message(p);
    mimiSetTextf(p->log_text, MIMI_TEXT_PROPERTY_TEXT,
                 "Aborted, and started again at \xE2\x80\x9C%s\xE2\x80\x9D",
                 commits[1]);
  } else {
    return;
  }
  show_rebase(p);
}

static void a_rebase(Page* p, MimiNode page) {
  p->at = 1;
  set_message(p, "");
  MimiNode section = ui_section(page, "A rebase");
  p->status = mimiText(section, "");
  MimiNode row = ui_row(section, MIMI_SPACING_MD);
  p->field = mimiTextInput(row, "", ui_on(typed, p), .grow = 1);
  mimiSetPlaceholder(p->field, "A new message for this commit");
  p->button = mimiSplitButton(row, "Continue", ui_on(continued, p));
  p->log_text = ui_caption(section, "");
  mimiSetTextf(p->log_text, MIMI_TEXT_PROPERTY_TEXT,
               "Stopped at \xE2\x80\x9C%s\xE2\x80\x9D", commits[1]);
  show_rebase(p);
}

#if defined(__APPLE__)
static void unified(MimiNode node, void* view, void* user) {
  (void)node;
  (void)user;
  /* Only an NSComboButton has the style (macOS 13 on). */
  void* combo = (void*)objc_getClass("NSComboButton");
  if (!combo || !((BOOL (*)(void*, SEL, void*))objc_msgSend)(
                    view, sel_registerName("isKindOfClass:"), combo))
    return;
  /* NSComboButtonStyleUnified */
  ((void (*)(void*, SEL, long))objc_msgSend)(view,
                                             sel_registerName("setStyle:"), 1);
}
#elif !defined(_WIN32) && !defined(SHOWCASE_KDE)
/* GTK_ARROW_UP, on libadwaita's AdwSplitButton. */
static const UiGtkInt up = {"adw_split_button_set_direction", 0};
#endif

#if defined(SHOWCASE_KDE)
/* `set` is the extension's setter, looked up when the page is built: a
   tweak makes no mimi calls. */
static void flat(MimiNode node, void* item, void* user) {
  (void)node;
  const PFN_mimiSetQtBoolPropertyROP* set = user;
  ui_check((*set)(item, "flat", MIMI_TRUE), "flat");
}
#elif defined(_WIN32)
/* `set` is the extension's setter, looked up when the page is built: a
   tweak makes no mimi calls. */
static void corner_radius(MimiNode node, void* element, void* user) {
  (void)node;
  const PFN_mimiSetWinUiPropertyROP* set = user;
  ui_check((*set)(element, "CornerRadius", "16"), "CornerRadius");
}
#endif

static void platform_option(PFN_mimiSetQtBoolPropertyROP* qt,
                            PFN_mimiSetWinUiPropertyROP* winui, MimiNode page) {
  (void)qt;
  (void)winui;
  MimiNode section = ui_section(page, "A platform option");
  MimiNode row = ui_row(section, MIMI_SPACING_LG);
  split(row, "Plain");
  MimiNode tweaked = split(row, "Tweaked");
#if defined(__APPLE__)
  const char* about =
      ui_appkit_tweak(tweaked, unified, NULL)
          ? "AppKit: the unified style, one segment whose menu opens when "
            "it's held down."
          : "This port doesn't set it here.";
#elif defined(_WIN32)
  *winui =
      (PFN_mimiSetWinUiPropertyROP)ui_proc(tweaked, "mimiSetWinUiPropertyROP");
  const char* about = *winui && ui_winui_tweak(tweaked, corner_radius, winui)
                          ? "WinUI: CornerRadius rounds the button into a pill."
                          : "This port doesn't set it here.";
#elif defined(SHOWCASE_KDE)
  *qt = (PFN_mimiSetQtBoolPropertyROP)ui_proc(tweaked,
                                              "mimiSetQtBoolPropertyROP");
  const char* about =
      *qt && ui_qt_tweak(tweaked, flat, qt)
          ? "Qt Quick: flat draws the buttons without a frame until hovered."
          : "This port doesn't set it here.";
#else
  const char* about =
      ui_gtk_set_int(tweaked, &up)
          ? "GTK: direction up opens the popover above the button, and turns "
            "its arrow."
          : "This port doesn't set it here.";
#endif
  ui_caption(section, about);
}

void page_split_button(Showcase* app, MimiNode parent) {
  (void)app;
  Page* p = ui_new(sizeof *p);
  MimiNode page = ui_page(parent, p, gone);
  gallery(page);
  a_rebase(p, page);
  platform_option(&p->qt, &p->winui, page);
}
