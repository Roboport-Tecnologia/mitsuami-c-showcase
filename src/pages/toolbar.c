/* A window's toolbar, as mitsuami's examples/toolbar.rs: 2ksbox's
   launcher header, at the bar's trailing end a download's progress (only
   while it runs) and a status line cut off at one line.
   - Start and stop the download: its item comes and goes.
   - Make the status long: it's cut off, and its tooltip has all of it.
   - The toolbar's button works like any other.
   The items are the showcase window's, so they go when the page is left. */

#include <stdio.h>
#include <stdlib.h>

#include "pages.h"

static const char long_status[] =
    "Couldn't start the player: /Applications/2ksbox.app/Contents/MacOS/"
    "player exited with status 1 before its window opened.";

typedef struct {
  Showcase* app;
  /* The window's going: its items go with it. */
  MimiBool32 window_closing;
  MimiBool32 busy;
  unsigned machines;
  /* The download's item, while it runs; the status's; the button's. */
  MimiNode download, status, button;
  MimiNode status_text, machines_text, toggle;
} State;

static void show_machines(State* s) {
  if (s->machines == 0)
    mimiSetText(s->machines_text, "No machines yet.");
  else if (s->machines == 1)
    mimiSetText(s->machines_text, "1 machine.");
  else
    mimiSetTextf(s->machines_text, MIMI_TEXT_PROPERTY_TEXT, "%u machines.",
                 s->machines);
}

static void set_status(State* s, const char* text) {
  mimiSetText(s->status_text, text);
  mimiSetTooltip(s->status_text, text);
}

static void remove_item(MimiNode* item) {
  mimiDestroyNode(*item);
  *item = MIMI_NULL_HANDLE;
}

static void new_machine(void* user, MimiNode node,
                        const MimiEventDataBaseHeader* event) {
  (void)node;
  State* s = user;
  if (!mimiEventAsClicked(event)) return;
  s->machines++;
  show_machines(s);
}

/* Where `item` is among the window's children. */
static uint32_t index_of(MimiNode window, MimiNode item) {
  uint32_t count = 0, index = 0;
  MimiNode* children = mimiEnumerateChildrenAlloc(window, &count);
  if (!children) {
    fputs("showcase: can't list the window's children\n", stderr);
    abort();
  }
  while (index < count && children[index] != item) index++;
  free(children);
  return index;
}

/* The download's item, before the status's, as it comes. */
static void show_download(State* s) {
  MimiNode window = showcase_window(s->app);
  if (!s->busy) {
    remove_item(&s->download);
    return;
  }
  s->download = mimiToolbarItem(window);
  MimiNode row = ui_row(s->download, MIMI_SPACING_SM);
  MimiNode spinner = mimiSpinner(row);
  mimiSetLabel(spinner, "Downloading presets");
  mimiSetRunning(spinner, MIMI_TRUE);
  mimiText(row, "Downloading presets\xE2\x80\xA6 12 MB");
  ui_check(mimiInsertChild(window, s->download, index_of(window, s->status)),
           "place the download's item");
}

/* The status and the button, in the window's toolbar. */
static void show_items(State* s) {
  MimiNode window = showcase_window(s->app);
  s->status = mimiToolbarItem(window);
  s->status_text = mimiText(s->status, "", .maxWidth = UI_PT(320));
  mimiSetMaxLines(s->status_text, 1);
  set_status(s, "Ready");
  s->button = mimiToolbarItem(window);
  mimiButton(s->button, "New machine", ui_on(new_machine, s));
}

static void download_clicked(void* user, MimiNode node,
                             const MimiEventDataBaseHeader* event) {
  (void)node;
  State* s = user;
  if (!mimiEventAsClicked(event)) return;
  s->busy = !s->busy;
  mimiSetLabel(s->toggle, s->busy ? "Stop the download" : "Start a download");
  show_download(s);
}

static void long_clicked(void* user, MimiNode node,
                         const MimiEventDataBaseHeader* event) {
  (void)node;
  if (mimiEventAsClicked(event)) set_status(user, long_status);
}

static void short_clicked(void* user, MimiNode node,
                          const MimiEventDataBaseHeader* event) {
  (void)node;
  if (mimiEventAsClicked(event)) set_status(user, "Ready");
}

/* The window's events, while the page shows. */
static void window_event(void* user, MimiNode node,
                         const MimiEventDataBaseHeader* event) {
  (void)node;
  if (mimiEventAsWindowCloseRequested(event))
    ((State*)user)->window_closing = MIMI_TRUE;
}

/* The page is gone: its items go from the window, if the window stays. */
static void gone(void* user, MimiNode node,
                 const MimiEventDataBaseHeader* event) {
  (void)node;
  State* s = user;
  if (!mimiEventAsNodeDestroyed(event) || s->window_closing) return;
  remove_item(&s->download);
  remove_item(&s->status);
  remove_item(&s->button);
}

void page_toolbar(Showcase* app, MimiNode parent) {
  State* s = ui_new(sizeof *s);
  s->app = app;
  MimiNode page = ui_page(parent, s, gone);
  mimiSetGap(page, UI_SP(LG));
  show_items(s);
  s->machines_text = mimiText(page, "");
  show_machines(s);
  MimiNode buttons = ui_row(page, MIMI_SPACING_MD);
  s->toggle =
      mimiButton(buttons, "Start a download", ui_on(download_clicked, s));
  mimiButton(buttons, "Long status", ui_on(long_clicked, s));
  mimiButton(buttons, "Short status", ui_on(short_clicked, s));
  showcase_listen(app, window_event, s);
}
