/* Groups, as mitsuami's examples/group.rs: a machine's settings in
   groups, as each platform groups settings.
   - "Show headings" takes the headings away: the boxes stay, and their
     content moves up into the room the heading had.
   - The CD drive's group has padding of the app's, on top of the
     platform's margins.
   - a raw platform setting on the last group: GTK's activatable class,
     AppKit's title at the bottom, Qt Quick's background hidden, WinUI's
     square corners (untested: only compiled). */

#if defined(__APPLE__)
#include <objc/message.h>
#include <objc/runtime.h>
#endif
#if defined(SHOWCASE_KDE)
#include <mitsuami/mitsuami_rop_qt_native.h>
#endif
#if defined(_WIN32)
#include <mitsuami/mitsuami_rop_winui_native.h>
#endif

#include "pages.h"

static const char* const titles[] = {"CD drive", "Machine",
                                     "A platform option"};

typedef struct {
  MimiNode groups[UI_LEN(titles)];
#if defined(SHOWCASE_KDE)
  /* Looked up as the page is built: a tweak can make no mimi calls. */
  PFN_mimiGetQtObjectPropertyROP get_object;
  PFN_mimiSetQtBoolPropertyROP set_bool;
#elif defined(_WIN32)
  /* Looked up as the page is built: a tweak can make no mimi calls. */
  PFN_mimiSetWinUiPropertyROP set_property;
#endif
} State;

static void headings(void* user, MimiNode node,
                     const MimiEventDataBaseHeader* event) {
  (void)node;
  State* s = user;
  const MimiEventDataToggled* toggled = mimiEventAsToggled(event);
  if (!toggled) return;
  for (size_t i = 0; i < UI_LEN(titles); i++)
    mimiSetTitle(s->groups[i], toggled->checked ? titles[i] : "");
}

/* The platform's own setting for the group, past mitsuami's props. It runs
   again when they change, so it has to be idempotent. */
#if defined(__APPLE__)
static void tweak(MimiNode node, void* box, void* user) {
  (void)node;
  (void)user;
  /* NSAtBottom */
  ((void (*)(void*, SEL, unsigned long))objc_msgSend)(
      box, sel_registerName("setTitlePosition:"), 5);
}
#elif defined(SHOWCASE_KDE)
static void tweak(MimiNode node, void* box, void* user) {
  (void)node;
  const State* s = user;
  void* frame = NULL;
  ui_check(s->get_object(box, "background", &frame), "background");
  if (frame) ui_check(s->set_bool(frame, "visible", MIMI_FALSE), "visible");
}
#elif defined(_WIN32)
static void tweak(MimiNode node, void* card, void* user) {
  (void)node;
  PFN_mimiSetWinUiPropertyROP set_property =
      *(PFN_mimiSetWinUiPropertyROP*)user;
  ui_check(set_property(card, "CornerRadius", "0"), "CornerRadius");
}
#endif

void page_group(Showcase* app, MimiNode parent) {
  (void)app;
  State* s = ui_new(sizeof *s);
  MimiNode page = ui_page(parent, s, NULL);
  mimiSetGap(page, UI_SP(LG));

  /* The switch alone: its label is its accessible name. */
  MimiNode show = mimiSwitch(page, "Show headings", ui_on(headings, s));
  mimiSetChecked(show, MIMI_TRUE);

  MimiNode cd = s->groups[0] =
      mimiGroup(page, titles[0], .padding = mimiEdgesAll(UI_SP(SM)));
  MimiNode cd_row = ui_row(cd, MIMI_SPACING_MD);
  MimiNode cd_text = mimiColumn(cd_row, .grow = 1);
  ui_heading(cd_text, "Total Annihilation (1997)");
  MimiNode kind = mimiText(cd_text, "ISO image");
  mimiSetTextColor(kind,
                   mimiColorSemantic(MIMI_SEMANTIC_COLOR_SECONDARY_LABEL));
  mimiButton(cd_row, "Eject");

  MimiNode machine = s->groups[1] =
      mimiGroup(page, titles[1], .gap = UI_SP(SM));
  MimiNode memory_row = ui_row(machine, MIMI_SPACING_MD);
  mimiText(memory_row, "Memory (MB)", .grow = 1);
  MimiNode memory = mimiNumberInput(memory_row);
  mimiSetLabel(memory, "Memory");
  mimiSetNumberRange(memory, 16, 512, 16);
  mimiSetValueNumber(memory, 64);
  mimiCheckbox(machine, "Start with sound");
  mimiCheckbox(machine, "Pause in the background");

  MimiNode option = s->groups[2] = mimiGroup(page, titles[2]);
#if defined(__APPLE__)
  const char* about =
      ui_appkit_tweak(option, tweak, NULL)
          ? "AppKit: titlePosition puts the heading at the bottom of the box."
          : "This port doesn't set it here.";
#elif defined(_WIN32)
  s->set_property =
      (PFN_mimiSetWinUiPropertyROP)ui_proc(option, "mimiSetWinUiPropertyROP");
  const char* about =
      s->set_property && ui_winui_tweak(option, tweak, &s->set_property)
          ? "WinUI: CornerRadius squares the card's corners."
          : ui_no_winui();
#elif defined(SHOWCASE_KDE)
  s->get_object = (PFN_mimiGetQtObjectPropertyROP)ui_proc(
      option, "mimiGetQtObjectPropertyROP");
  s->set_bool =
      (PFN_mimiSetQtBoolPropertyROP)ui_proc(option, "mimiSetQtBoolPropertyROP");
  const char* about =
      s->get_object && s->set_bool && ui_qt_tweak(option, tweak, s)
          ? "Qt Quick: hiding its background draws the group "
            "box without its frame."
          : "This port doesn't set it here.";
#else
  const char* about = ui_gtk_add_class(option, "activatable")
                          ? "GTK: the activatable class highlights the card "
                            "under the pointer."
                          : "This port doesn't set it here.";
#endif
  mimiText(option, about);
}
