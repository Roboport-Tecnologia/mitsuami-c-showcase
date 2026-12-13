/* Spinner, as mitsuami's examples/spinner.rs:
   - a spinner running and one stopped: stopped, it shows nothing but keeps
     its place;
   - a playground: start and stop it, or run a pretend load.
   - a raw platform setting: a 32 px size request on GTK, the small
     control size on AppKit, a larger implicit size on KDE, a ProgressRing
   showing a value on Windows (untested: only compiled). */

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

typedef struct {
  MimiNode page;
  MimiBool32 running, loading;
  UiTimer timer;
  MimiNode toggle, load, spinner, text;
#if defined(SHOWCASE_KDE)
  /* Looked up as the page is built: a tweak can make no mimi calls. */
  PFN_mimiSetQtRealPropertyROP set_real;
#elif defined(_WIN32)
  /* Looked up as the page is built: a tweak can make no mimi calls. */
  PFN_mimiSetWinUiPropertyROP set_property;
#endif
} State;

/* A spinner beside what it's for, as apps show them: the row it's in
   takes the text next. */
static MimiNode spinner(MimiNode row, const char* label, MimiBool32 running) {
  MimiNode node = mimiSpinner(row);
  mimiSetLabel(node, label);
  mimiSetRunning(node, running);
  return node;
}

static void gallery(MimiNode page) {
  MimiNode section = ui_section(page, "States");
  MimiNode running = ui_row(section, MIMI_SPACING_SM);
  spinner(running, "Running", MIMI_TRUE);
  mimiText(running, "Running");
  MimiNode stopped = ui_row(section, MIMI_SPACING_SM);
  spinner(stopped, "Stopped", MIMI_FALSE);
  mimiText(stopped, "Stopped: nothing shows, and the text stays put");
}

static void show(State* s) {
  mimiSetRunning(s->spinner, s->running);
  mimiSetChecked(s->toggle, s->running);
  mimiSetEnabled(s->toggle, !s->loading);
  mimiSetEnabled(s->load, !s->loading);
  mimiSetText(s->text,
              s->running ? "Loading photos\xE2\x80\xA6" : "Photos loaded");
}

static void loaded(void* user, MimiNode node,
                   const MimiEventDataBaseHeader* event) {
  (void)node;
  (void)event;
  State* s = user;
  /* A one-shot timer, let go as it fired. */
  s->timer = (UiTimer){MIMI_NULL_HANDLE, NULL};
  s->running = s->loading = MIMI_FALSE;
  show(s);
}

static void running_toggled(void* user, MimiNode node,
                            const MimiEventDataBaseHeader* event) {
  (void)node;
  State* s = user;
  const MimiEventDataToggled* toggled = mimiEventAsToggled(event);
  if (!toggled) return;
  s->running = toggled->checked;
  show(s);
}

static void load_clicked(void* user, MimiNode node,
                         const MimiEventDataBaseHeader* event) {
  (void)node;
  State* s = user;
  if (!mimiEventAsClicked(event)) return;
  s->running = s->loading = MIMI_TRUE;
  s->timer = ui_timer(s->page, 2000, false, loaded, s);
  show(s);
}

/* Its timer, if it's loading, stops with it. */
static void gone(void* user, MimiNode node,
                 const MimiEventDataBaseHeader* event) {
  (void)node;
  (void)event;
  ui_timer_stop(&((State*)user)->timer);
}

static void playground(State* s, MimiNode page) {
  s->running = MIMI_TRUE;
  s->loading = MIMI_FALSE;
  MimiNode section = ui_section(page, "Try it");
  MimiNode row = ui_row(section, MIMI_SPACING_MD);
  mimiText(row, "Running");
  s->toggle = mimiSwitch(row, "Running", ui_on(running_toggled, s));
  s->load = mimiButton(row, "Load for two seconds", ui_on(load_clicked, s));
  MimiNode beside = ui_row(section, MIMI_SPACING_SM);
  s->spinner = spinner(beside, "Photos", MIMI_TRUE);
  s->text = mimiText(beside, "");
  show(s);
}

#if !defined(__APPLE__) && !defined(_WIN32) && !defined(SHOWCASE_KDE)
static void size_request(MimiNode node, void* widget, void* user) {
  (void)node;
  (void)user;
  void (*request)(void*, int, int);
  *(void**)&request = ui_gtk_function("gtk_widget_set_size_request");
  if (request) request(widget, 32, 32);
}
#endif

/* The platform's own setting, past mitsuami's props. It runs again when
   they change, so it has to be idempotent. */
#if defined(__APPLE__)
static void small(MimiNode node, void* indicator, void* user) {
  (void)node;
  (void)user;
  /* NSControlSizeSmall */
  ((void (*)(void*, SEL, unsigned long))objc_msgSend)(
      indicator, sel_registerName("setControlSize:"), 1);
}
#elif defined(SHOWCASE_KDE)
static void larger(MimiNode node, void* item, void* user) {
  (void)node;
  PFN_mimiSetQtRealPropertyROP set_real = *(PFN_mimiSetQtRealPropertyROP*)user;
  ui_check(set_real(item, "implicitWidth", 48.0), "implicitWidth");
  ui_check(set_real(item, "implicitHeight", 48.0), "implicitHeight");
}
#elif defined(_WIN32)
static void valued(MimiNode node, void* ring, void* user) {
  (void)node;
  PFN_mimiSetWinUiPropertyROP set_property =
      *(PFN_mimiSetWinUiPropertyROP*)user;
  ui_check(set_property(ring, "IsIndeterminate", "False"), "IsIndeterminate");
  ui_check(set_property(ring, "Value", "60"), "Value");
}
#endif

static void platform_option(State* s, MimiNode page) {
  (void)s;
  MimiNode section = ui_section(page, "A platform option");
  MimiNode plain = ui_row(section, MIMI_SPACING_SM);
  spinner(plain, "Plain", MIMI_TRUE);
  mimiText(plain, "Plain");
  MimiNode row = ui_row(section, MIMI_SPACING_SM);
  MimiNode tweaked = spinner(row, "Tweaked", MIMI_TRUE);
  mimiText(row, "Tweaked");
#if defined(__APPLE__)
  const char* about =
      ui_appkit_tweak(tweaked, small, NULL)
          ? "AppKit: controlSize small, as in a text field or a list row."
          : "This port doesn't set it here.";
#elif defined(_WIN32)
  s->set_property =
      (PFN_mimiSetWinUiPropertyROP)ui_proc(tweaked, "mimiSetWinUiPropertyROP");
  const char* about =
      s->set_property && ui_winui_tweak(tweaked, valued, &s->set_property)
          ? "WinUI: a ProgressRing can show a value: IsIndeterminate off, at "
            "60 %."
          : "This port doesn't set it here.";
#elif defined(SHOWCASE_KDE)
  s->set_real = (PFN_mimiSetQtRealPropertyROP)ui_proc(
      tweaked, "mimiSetQtRealPropertyROP");
  const char* about = s->set_real && ui_qt_tweak(tweaked, larger, &s->set_real)
                          ? "Qt Quick: a larger implicit size, as Kirigami "
                            "pages show one while loading."
                          : "This port doesn't set it here.";
#else
  const char* about = ui_gtk_function("gtk_widget_set_size_request") &&
                              ui_gtk_tweak(tweaked, size_request, NULL)
                          ? "GTK: a 32 px size request, as GNOME shows a "
                            "page that's loading."
                          : "This port doesn't set it here.";
#endif
  ui_caption(section, about);
}

void page_spinner(Showcase* app, MimiNode parent) {
  (void)app;
  State* s = ui_new(sizeof *s);
  s->page = ui_page(parent, s, gone);
  gallery(s->page);
  playground(s, s->page);
  platform_option(s, s->page);
}
