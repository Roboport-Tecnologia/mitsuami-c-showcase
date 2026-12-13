/* Menu buttons, as mitsuami's examples/menu_button.rs. Click a button to
   open its menu, as the platform shows it.
   - A gallery: a caption, an icon before it, the icon alone, borderless,
     and disabled.
   - A machine's actions: items that change with its state (Start or Stop,
     a disabled Reset while it's off), a submenu of radio items, a check
     item and separators. The log under it says what was chosen.
   - A menu built as it opens: Finish names the branch chosen beside it
     when the menu opens, and isn't there on main.
   - a raw platform setting, through the platform's native tweak: GTK's
     direction up, AppKit's large control size, Qt Quick's flat button, WinUI's
     corner radius (untested: only compiled). */

#include <stdio.h>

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

static void add_button(MimiNode row, const char* icon, MimiBool32 icon_only,
                       MimiButtonStyle style, MimiBool32 enabled) {
  const MimiMenuItem menu[] = {
      MIMI_MENU_ITEM(1, "Disc image\xE2\x80\xA6"),
      MIMI_MENU_ITEM(2, "Folder\xE2\x80\xA6"),
      MIMI_MENU_SEPARATOR,
      MIMI_MENU_ITEM(3, "Guest tools"),
  };
  MimiNode button = mimiMenuButton(row, "Add");
  if (icon) mimiSetIcon(button, icon);
  if (icon_only) {
    mimiSetIconOnly(button, MIMI_TRUE);
    mimiSetTooltip(button, "Add");
  }
  mimiSetButtonStyle(button, style);
  mimiSetEnabled(button, enabled);
  set_menu(button, menu, UI_LEN(menu));
}

static void gallery(MimiNode page) {
  MimiNode section = ui_section(page, "Menu buttons");
  MimiNode row = ui_row(section, MIMI_SPACING_MD);
  add_button(row, NULL, MIMI_FALSE, MIMI_BUTTON_STYLE_AUTOMATIC, MIMI_TRUE);
  add_button(row, PLUS, MIMI_FALSE, MIMI_BUTTON_STYLE_AUTOMATIC, MIMI_TRUE);
  add_button(row, PLUS, MIMI_TRUE, MIMI_BUTTON_STYLE_AUTOMATIC, MIMI_TRUE);
  add_button(row, PLUS, MIMI_FALSE, MIMI_BUTTON_STYLE_BORDERLESS, MIMI_TRUE);
  add_button(row, NULL, MIMI_FALSE, MIMI_BUTTON_STYLE_AUTOMATIC, MIMI_FALSE);
}

enum { START_STOP = 1, RESET, SLOW, NORMAL, FAST, SOUND };
static const char* const speeds[] = {"Slow", "Normal", "Fast"};

static const char* const branches[] = {"main", "feature/login", "release/2.0"};

typedef struct {
  /* The machine's. */
  MimiBool32 running, sound;
  unsigned speed;
  const char* said;
  MimiNode button, state, log;
  /* The flow's. */
  size_t branch;
  MimiNode flow_log;
  /* The platform option's Qt setter. */
  PFN_mimiSetQtBoolPropertyROP qt;
  /* Its WinUI setter. */
  PFN_mimiSetWinUiPropertyROP winui;
} Page;

static MimiMenuCheck radio(bool on) {
  return on ? MIMI_MENU_CHECK_RADIO_ON : MIMI_MENU_CHECK_RADIO_OFF;
}

/* The menu as the machine's state has it: set again whenever it changes. */
static void show_machine(Page* p) {
  const MimiMenuItem menu[] = {
      MIMI_MENU_ITEM(START_STOP, p->running ? "Stop" : "Start"),
      MIMI_MENU_ITEM(RESET, "Reset", .disabled = !p->running),
      MIMI_MENU_SEPARATOR,
      MIMI_MENU_SUBMENU("Speed"),
      MIMI_MENU_ITEM(SLOW, "Slow", .check = radio(p->speed == 0)),
      MIMI_MENU_ITEM(NORMAL, "Normal", .check = radio(p->speed == 1)),
      MIMI_MENU_ITEM(FAST, "Fast", .check = radio(p->speed == 2)),
      MIMI_MENU_SUBMENU_END,
      MIMI_MENU_ITEM(SOUND, "Sound",
                     .check = p->sound ? MIMI_MENU_CHECK_CHECKBOX_ON
                                       : MIMI_MENU_CHECK_CHECKBOX_OFF),
  };
  set_menu(p->button, menu, UI_LEN(menu));
  mimiSetText(p->state,
              p->running ? "Windows 98 is running" : "Windows 98 is off");
  mimiSetTextf(p->log, MIMI_TEXT_PROPERTY_TEXT,
               "%s \xC2\xB7 speed %s \xC2\xB7 sound %s", p->said,
               speeds[p->speed], p->sound ? "on" : "off");
}

static void chose(void* user, MimiNode node,
                  const MimiEventDataBaseHeader* event) {
  (void)node;
  Page* p = user;
  const MimiEventDataMenuItemChosen* chosen = mimiEventAsMenuItemChosen(event);
  if (!chosen) return;
  switch (chosen->itemId) {
    case START_STOP:
      p->running = !p->running;
      p->said = p->running ? "Started" : "Stopped";
      break;
    case RESET:
      p->said = "Reset";
      break;
    case SLOW:
    case NORMAL:
    case FAST:
      p->speed = chosen->itemId - SLOW;
      break;
    case SOUND:
      p->sound = !p->sound;
      break;
  }
  show_machine(p);
}

static void a_machine(Page* p, MimiNode page) {
  p->running = MIMI_FALSE;
  p->sound = MIMI_TRUE;
  p->speed = 1;
  p->said = "Nothing chosen yet";
  MimiNode section = ui_section(page, "A machine");
  MimiNode row = ui_row(section, MIMI_SPACING_MD);
  p->state = mimiText(row, "", .grow = 1);
  p->button = mimiMenuButton(row, "Actions", ui_on(chose, p));
  p->log = ui_caption(section, "");
  show_machine(p);
}

static void branch_chosen(void* user, MimiNode node,
                          const MimiEventDataBaseHeader* event) {
  (void)node;
  Page* p = user;
  const MimiEventDataSelectionChanged* chosen =
      mimiEventAsSelectionChanged(event);
  if (chosen) p->branch = chosen->index;
}

/* Reads the branch chosen as the menu opens, and says what was chosen. */
static void flow(void* user, MimiNode node,
                 const MimiEventDataBaseHeader* event) {
  Page* p = user;
  if (mimiEventAsMenuOpening(event)) {
    char finish[64];
    snprintf(finish, sizeof finish, "Finish %s", branches[p->branch]);
    const MimiMenuItem menu[] = {
        MIMI_MENU_ITEM(1, "Start Feature\xE2\x80\xA6"),
        MIMI_MENU_ITEM(2, finish),
    };
    set_menu(node, menu, p->branch == 0 ? 1 : 2);
    return;
  }
  const MimiEventDataMenuItemChosen* chosen = mimiEventAsMenuItemChosen(event);
  if (!chosen) return;
  if (chosen->itemId == 1)
    mimiSetText(p->flow_log, "Started a feature");
  else
    mimiSetTextf(p->flow_log, MIMI_TEXT_PROPERTY_TEXT, "Finished %s",
                 branches[p->branch]);
}

static void git_flow(Page* p, MimiNode page) {
  p->branch = 0;
  MimiNode section = ui_section(page, "Built as it opens");
  MimiNode row = ui_row(section, MIMI_SPACING_MD);
  MimiNode branch = mimiSelect(row, ui_on(branch_chosen, p));
  mimiSetLabel(branch, "Branch");
  mimiSetOptions(branch, UI_LEN(branches), branches);
  mimiSetSelected(branch, 0);
  MimiNode button = mimiMenuButton(row, "Git-Flow", ui_on(flow, p));
  mimiSetBuildsButtonMenu(button, MIMI_TRUE);
  p->flow_log = ui_caption(section, "Nothing chosen yet");
}

#if defined(__APPLE__)
static void large(MimiNode node, void* view, void* user) {
  (void)node;
  (void)user;
  /* NSControlSizeLarge */
  ((void (*)(void*, SEL, unsigned long))objc_msgSend)(
      view, sel_registerName("setControlSize:"), 3);
}
#elif !defined(_WIN32) && !defined(SHOWCASE_KDE)
/* GTK_ARROW_UP */
static const UiGtkInt up = {"gtk_menu_button_set_direction", 0};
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
  const MimiMenuItem menu[] = {
      MIMI_MENU_ITEM(1, "Disc image\xE2\x80\xA6"),
      MIMI_MENU_ITEM(2, "Folder\xE2\x80\xA6"),
  };
  MimiNode section = ui_section(page, "A platform option");
  MimiNode row = ui_row(section, MIMI_SPACING_LG);
  MimiNode plain = mimiMenuButton(row, "Plain");
  set_menu(plain, menu, UI_LEN(menu));
  MimiNode tweaked = mimiMenuButton(row, "Tweaked");
  set_menu(tweaked, menu, UI_LEN(menu));
#if defined(__APPLE__)
  const char* about =
      ui_appkit_tweak(tweaked, large, NULL)
          ? "AppKit: a large control size, as prominent toolbar and sheet "
            "buttons use."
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
          ? "Qt Quick: flat draws the button without a frame until hovered."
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

void page_menu_button(Showcase* app, MimiNode parent) {
  (void)app;
  Page* p = ui_new(sizeof *p);
  MimiNode page = ui_page(parent, p, NULL);
  gallery(page);
  a_machine(p, page);
  git_flow(p, page);
  platform_option(&p->qt, &p->winui, page);
}
