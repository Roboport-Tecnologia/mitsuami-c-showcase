/* Separator, as mitsuami's examples/separator.rs:
   - lines between groups of settings, across the column;
   - vertical lines between groups of buttons in a row;
   - a playground: turn a bar of buttons from a row to a column, and its
     separators with it.
   - a raw platform setting: GTK's spacer class, AppKit's transparent,
     Kirigami's light weight; on Windows there's none, as Fluent's divider
     is a plain line. */

#if defined(__APPLE__)
#include <objc/message.h>
#include <objc/runtime.h>
#endif
#if defined(SHOWCASE_KDE)
#include <mitsuami/mitsuami_rop_qt_native.h>
#endif

#include "pages.h"

typedef struct {
  MimiNode bar, line;
#if defined(SHOWCASE_KDE)
  /* Looked up as the page is built: a tweak can make no mimi calls. */
  PFN_mimiSetQtIntPropertyROP set_int;
#endif
} State;

static void gallery(MimiNode page) {
  MimiNode section = ui_section(page, "Between groups");
  mimiCheckbox(section, "Start with sound");
  mimiCheckbox(section, "Pause in the background");
  mimiSeparator(section);
  mimiCheckbox(section, "Check for updates");
  mimiSeparator(section);
  /* Stretched, so the vertical line runs the row's height. */
  MimiNode row =
      mimiRow(section, .gap = UI_SP(SM), .alignItems = MIMI_ALIGN_STRETCH);
  mimiButton(row, "Cut");
  mimiButton(row, "Copy");
  mimiButton(row, "Paste");
  mimiSetOrientation(mimiSeparator(row), MIMI_ORIENTATION_VERTICAL);
  mimiButton(row, "Undo");
  mimiButton(row, "Redo");
}

static void turned(void* user, MimiNode node,
                   const MimiEventDataBaseHeader* event) {
  (void)node;
  State* s = user;
  const MimiEventDataToggled* toggled = mimiEventAsToggled(event);
  if (!toggled) return;
  mimiSetDirection(s->bar, toggled->checked ? MIMI_LAYOUT_DIRECTION_COLUMN
                                            : MIMI_LAYOUT_DIRECTION_ROW);
  mimiSetOrientation(s->line, toggled->checked ? MIMI_ORIENTATION_HORIZONTAL
                                               : MIMI_ORIENTATION_VERTICAL);
}

/* A bar of buttons that turns, and its separators with it. */
static void playground(State* s, MimiNode page) {
  MimiNode section = ui_section(page, "Try it");
  /* The switch alone: its label is its accessible name. */
  mimiSwitch(section, "Buttons in a column", ui_on(turned, s));
  s->bar = mimiRow(section, .gap = UI_SP(SM), .alignSelf = MIMI_ALIGN_START);
  mimiButton(s->bar, "Back");
  mimiButton(s->bar, "Forward");
  s->line = mimiSeparator(s->bar);
  mimiSetOrientation(s->line, MIMI_ORIENTATION_VERTICAL);
  mimiButton(s->bar, "Reload");
}

/* The platform's own setting for the separator, past mitsuami's props. It
   runs again when they change, so it has to be idempotent. */
#if defined(__APPLE__)
static void tweak(MimiNode node, void* box, void* user) {
  (void)node;
  (void)user;
  ((void (*)(void*, SEL, BOOL))objc_msgSend)(
      box, sel_registerName("setTransparent:"), YES);
}
#elif defined(SHOWCASE_KDE)
static void tweak(MimiNode node, void* separator, void* user) {
  (void)node;
  PFN_mimiSetQtIntPropertyROP set_int = *(PFN_mimiSetQtIntPropertyROP*)user;
  /* Kirigami.Separator.Weight.Light */
  ui_check(set_int(separator, "weight", 0), "weight");
}
#endif

static void platform_option(State* s, MimiNode page) {
  (void)s;
  MimiNode section = ui_section(page, "A platform option");
  mimiText(section, "Plain");
  mimiSeparator(section);
  mimiText(section, "Tweaked");
  MimiNode tweaked = mimiSeparator(section);
#if defined(__APPLE__)
  const char* about =
      ui_appkit_tweak(tweaked, tweak, NULL)
          ? "AppKit: transparent keeps the separator's room but draws nothing."
          : "This port doesn't set it here.";
#elif defined(_WIN32)
  (void)tweaked;
  const char* about = "WinUI: none; Fluent's divider is a plain line.";
#elif defined(SHOWCASE_KDE)
  s->set_int =
      (PFN_mimiSetQtIntPropertyROP)ui_proc(tweaked, "mimiSetQtIntPropertyROP");
  const char* about = s->set_int && ui_qt_tweak(tweaked, tweak, &s->set_int)
                          ? "Kirigami: the light weight, as inside lists and "
                            "cards."
                          : "This port doesn't set it here.";
#else
  const char* about =
      ui_gtk_add_class(tweaked, "spacer")
          ? "GTK: the spacer class keeps the separator's room but draws "
            "nothing, as libadwaita spaces groups."
          : "This port doesn't set it here.";
#endif
  ui_caption(section, about);
}

void page_separator(Showcase* app, MimiNode parent) {
  (void)app;
  State* s = ui_new(sizeof *s);
  MimiNode page = ui_page(parent, s, NULL);
  gallery(page);
  playground(s, page);
  platform_option(s, page);
}
