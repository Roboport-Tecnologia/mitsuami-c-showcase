/* Menus, as mitsuami's examples/menus.rs: 2ksbox's launcher with a menu
   bar: the app's menus (File, Help), and each window's own (the Launcher's
   Machine and View, the Editor's Format). Where they show is the
   platform's.
   - Machine › Start becomes Pause while it runs, and Reset appears.
   - View › Show Sidebar and the zoom choices show check marks.
   - File › Open Recent grows as machines are started.
   - Settings… and About go where the platform puts them; Quit asks first.
   - File › Edit Notes… opens the Editor, with the app's menus and its own
     Format menu.
   - Settings… opens a dialog, which has no menus where dialogs don't.
   The page's menus and windows go when it's left, as the Rust page's.
   On Windows, the standalone Rust example picks the menu bar's place
   from its command line before it runs; the showcase, like Rust's,
   keeps WinUI's default, a row under the title bar. */

#include <stdio.h>
#include <stdlib.h>

#include "pages.h"

enum {
  EDIT_NOTES = 1,
  SETTINGS,
  QUIT,
  ABOUT,
  START,
  RESET,
  SIDEBAR,
  SMALL,
  LARGE,
  BOLD,
  RECENT_FIRST = 100,
};

typedef struct {
  Showcase* app;
  MimiInstance instance;
  /* The window's going, or the app: what the page set on it goes too. */
  MimiBool32 window_closing, exiting;
  MimiBool32 running, sidebar, large;
  unsigned recent;
  MimiNode page, editor, settings, state, view, log;
} State;

static void say(State* s, const char* what) {
  mimiSetTextf(s->log, MIMI_TEXT_PROPERTY_TEXT, "Chose %s.", what);
}

/* ⌘ or Ctrl and a letter. */
static MimiShortcut primary(char ch) {
  MimiShortcut key = {MIMI_KEY_CHARACTER, (uint32_t)ch,
                      MIMI_SHORTCUT_MODIFIER_PRIMARY_BIT};
  return key;
}

static MimiInstance instance_of(State* s) { return s->instance; }

static void* alloc(size_t size) {
  void* memory = malloc(size);
  if (!memory) {
    fputs("showcase: out of memory\n", stderr);
    abort();
  }
  return memory;
}

/* The app's menus, in every window but dialogs. */
static void set_app_menus(State* s) {
  enum { NAME = 24 };
  /* File, with Open Recent and its machines, and Help: 11 items and the
     machines. */
  MimiMenuItem* items = alloc((11 + (size_t)s->recent) * sizeof *items);
  /* Each recent machine's name, newest first. */
  char* names = alloc((size_t)s->recent * NAME + 1);
  uint32_t n = 0;
  items[n++] = MIMI_MENU_SUBMENU("File");
  items[n++] = MIMI_MENU_ITEM(EDIT_NOTES, "Edit Notes\xE2\x80\xA6",
                              .shortcut = primary('e'));
  if (s->recent) {
    items[n++] = MIMI_MENU_SUBMENU("Open Recent");
    for (unsigned i = s->recent; i > 0; i--) {
      char* name = names + (size_t)(i - 1) * NAME;
      snprintf(name, NAME, "Machine %u", i);
      items[n++] = MIMI_MENU_ITEM(RECENT_FIRST + i, name);
    }
    items[n++] = MIMI_MENU_SUBMENU_END;
  }
  items[n++] = MIMI_MENU_SEPARATOR;
  items[n++] = MIMI_MENU_ITEM(SETTINGS, "Settings\xE2\x80\xA6",
                              .role = MIMI_MENU_ROLE_SETTINGS);
  items[n++] = MIMI_MENU_ITEM(QUIT, "Exit", .role = MIMI_MENU_ROLE_QUIT);
  items[n++] = MIMI_MENU_SUBMENU_END;
  items[n++] = MIMI_MENU_SUBMENU("Help");
  items[n++] =
      MIMI_MENU_ITEM(ABOUT, "About the Launcher", .role = MIMI_MENU_ROLE_ABOUT);
  items[n++] = MIMI_MENU_SUBMENU_END;
  mimiSetMenuBar(instance_of(s), MIMI_NULL_HANDLE, n, items);
  free(names);
  free(items);
}

/* The Launcher's own menus. */
static void set_window_menus(State* s) {
  MimiMenuItem items[12];
  uint32_t n = 0;
  items[n++] = MIMI_MENU_SUBMENU("Machine");
  items[n++] = MIMI_MENU_ITEM(START, s->running ? "Pause" : "Start",
                              .shortcut = primary('r'));
  if (s->running) items[n++] = MIMI_MENU_ITEM(RESET, "Reset");
  items[n++] = MIMI_MENU_SUBMENU_END;
  items[n++] = MIMI_MENU_SUBMENU("View");
  items[n++] =
      MIMI_MENU_ITEM(SIDEBAR, "Show Sidebar",
                     .check = s->sidebar ? MIMI_MENU_CHECK_CHECKBOX_ON
                                         : MIMI_MENU_CHECK_CHECKBOX_OFF);
  items[n++] = MIMI_MENU_SEPARATOR;
  items[n++] = MIMI_MENU_ITEM(
      SMALL, "Small",
      .check = s->large ? MIMI_MENU_CHECK_RADIO_OFF : MIMI_MENU_CHECK_RADIO_ON);
  items[n++] = MIMI_MENU_ITEM(
      LARGE, "Large",
      .check = s->large ? MIMI_MENU_CHECK_RADIO_ON : MIMI_MENU_CHECK_RADIO_OFF);
  items[n++] = MIMI_MENU_SUBMENU_END;
  mimiSetMenuBar(instance_of(s), showcase_window(s->app), n, items);
}

static void show(State* s) {
  set_app_menus(s);
  set_window_menus(s);
  mimiSetText(s->state, s->running ? "Running." : "Stopped.");
  mimiSetTextf(s->view, MIMI_TEXT_PROPERTY_TEXT, "Sidebar %s, zoom %s.",
               s->sidebar ? "shown" : "hidden", s->large ? "large" : "small");
}

static void quit_answered(void* user, MimiNode node,
                          const MimiEventDataBaseHeader* event) {
  (void)node;
  const MimiEventDataAlertAnswered* answer = mimiEventAsAlertAnswered(event);
  if (answer && answer->outcome == MIMI_REQUEST_OUTCOME_COMPLETED &&
      answer->buttonIndex == 0) {
    State* s = user;
    s->exiting = MIMI_TRUE;
    mimiRequestExit(instance_of(s));
  }
}

static void chosen(State* s, uint32_t id);

/* The Editor's and the Settings' events: the Editor's Format menu, and
   either closing. Each closes itself, and is forgotten as it does; the page
   destroys those still open when it goes. */
static void dialog_event(void* user, MimiNode node,
                         const MimiEventDataBaseHeader* event) {
  const MimiEventDataMenuItemChosen* item = mimiEventAsMenuItemChosen(event);
  if (item) {
    chosen(user, item->itemId);
  } else if (mimiEventAsWindowCloseRequested(event)) {
    State* s = user;
    if (node == s->editor) s->editor = MIMI_NULL_HANDLE;
    if (node == s->settings) s->settings = MIMI_NULL_HANDLE;
  }
}

static MimiNode dialog(State* s, const char* title) {
  return mimiWindow(instance_of(s), title,
                    .flags = MIMI_WINDOW_CREATE_DESTROY_ON_CLOSE_BIT,
                    .userData = ui_on(dialog_event, s), .size = {360, 0},
                    .sizing = MIMI_WINDOW_SIZING_FOLLOW_CONTENT_HEIGHT);
}

static void open_editor(State* s) {
  if (s->editor) return;
  s->editor = dialog(s, "Editor");
  MimiNode content = mimiColumn(s->editor, .gap = UI_SP(MD),
                                .padding = mimiEdgesAll(UI_SP(XL)));
  MimiNode notes = mimiTextInput(content);
  mimiSetA11yLabel(notes, "Notes");
  mimiSetPlaceholder(notes, "Notes");
  MimiMenuItem format[] = {
      MIMI_MENU_SUBMENU("Format"),
      MIMI_MENU_ITEM(BOLD, "Bold", .shortcut = primary('b')),
      MIMI_MENU_SUBMENU_END,
  };
  mimiSetMenuBar(instance_of(s), s->editor, UI_LEN(format), format);
}

static void close_settings(void* user, MimiNode node,
                           const MimiEventDataBaseHeader* event) {
  (void)node;
  State* s = user;
  if (!mimiEventAsClicked(event)) return;
  mimiDestroyNode(s->settings);
  s->settings = MIMI_NULL_HANDLE;
}

static void open_settings(State* s) {
  if (s->settings) return;
  s->settings = dialog(s, "Settings");
  mimiSetWindowModal(s->settings, showcase_window(s->app),
                     MIMI_MODALITY_APPLICATION);
  MimiNode content = mimiColumn(s->settings, .gap = UI_SP(MD),
                                .padding = mimiEdgesAll(UI_SP(XL)));
  mimiText(content, "No menus here on Windows, GNOME and KDE.");
  MimiNode close = mimiButton(content, "Close", ui_on(close_settings, s));
  mimiSetButtonRole(close, MIMI_BUTTON_ROLE_CANCEL);
}

static void ask_to_quit(State* s) {
  static const MimiAlertButton buttons[] = {
      {.type = MIMI_TYPE_ALERT_BUTTON, .title = "Quit"},
      {.type = MIMI_TYPE_ALERT_BUTTON, .title = "Cancel"},
  };
  MimiAlertInfo info = {.type = MIMI_TYPE_ALERT_INFO,
                        .window = showcase_window(s->app),
                        .userData = ui_request(s->page, quit_answered, s),
                        .title = "Quit the launcher?",
                        .message = "",
                        .buttonCount = UI_LEN(buttons),
                        .buttons = buttons};
  ui_check(mimiShowAlert(instance_of(s), &info, NULL), "alert");
}

static void chosen(State* s, uint32_t id) {
  switch (id) {
    case EDIT_NOTES:
      open_editor(s);
      break;
    case SETTINGS:
      open_settings(s);
      break;
    case QUIT:
      ask_to_quit(s);
      break;
    case ABOUT:
      say(s, "About");
      break;
    case START:
      s->running = !s->running;
      if (s->running) s->recent++;
      break;
    case RESET:
      say(s, "Reset");
      break;
    case SIDEBAR:
      s->sidebar = !s->sidebar;
      break;
    case SMALL:
    case LARGE:
      s->large = id == LARGE;
      break;
    case BOLD:
      say(s, "Bold");
      break;
  }
  show(s);
}

/* The app's menu bar's and the window's events, while the page shows. */
static void menu_event(void* user, MimiNode node,
                       const MimiEventDataBaseHeader* event) {
  (void)node;
  const MimiEventDataMenuItemChosen* item = mimiEventAsMenuItemChosen(event);
  if (item && item->menu == MIMI_MENU_TARGET_MENU_BAR)
    chosen(user, item->itemId);
  else if (mimiEventAsWindowCloseRequested(event))
    ((State*)user)->window_closing = MIMI_TRUE;
}

/* The page is gone: so are its menus and its windows. Unless the app is
   ending, which takes them all; a window closed is gone before its page,
   with its menus. */
static void gone(void* user, MimiNode node,
                 const MimiEventDataBaseHeader* event) {
  (void)node;
  State* s = user;
  if (!mimiEventAsNodeDestroyed(event) || s->exiting) return;
  mimiSetMenuBar(instance_of(s), MIMI_NULL_HANDLE, 0, NULL);
  if (!s->window_closing)
    mimiSetMenuBar(instance_of(s), showcase_window(s->app), 0, NULL);
  mimiDestroyNode(s->editor);
  mimiDestroyNode(s->settings);
}

void page_menus(Showcase* app, MimiNode parent) {
  State* s = ui_new(sizeof *s);
  s->app = app;
  s->instance = ui_instance(parent);
  s->sidebar = MIMI_TRUE;
  s->page = ui_page(parent, s, gone);
  mimiSetGap(s->page, UI_SP(MD));
  s->state = mimiText(s->page, "");
  s->view = mimiText(s->page, "");
  s->log = mimiText(s->page, "Nothing chosen yet.");
  show(s);
  showcase_listen(app, menu_event, s);
}
