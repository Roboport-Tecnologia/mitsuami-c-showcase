/* Progress, as mitsuami's examples/progress.rs:
   - bars at a few values, and one for work of unknown length;
   - a playground: set the value, or make it indeterminate, or run a
     pretend download that connects first.
   - a raw platform setting: GTK's show-text, AppKit's small control size,
     Qt Quick's palette.highlight, WinUI's ShowPaused (untested: only
     compiled). */

#include <math.h>

#if defined(__APPLE__)
#include <objc/message.h>
#include <objc/runtime.h>
#endif
#if defined(_WIN32)
#include <mitsuami/mitsuami_rop_winui_native.h>
#elif defined(SHOWCASE_KDE)
#include <mitsuami/mitsuami_rop_qt_native.h>
#endif

#include "pages.h"

static MimiNode bar(MimiNode parent, const char* label, double value) {
  MimiNode node = mimiProgress(parent);
  mimiSetLabel(node, label);
  mimiSetProgress(node, value);
  return node;
}

static void gallery(MimiNode page) {
  MimiNode section = ui_section(page, "Values");
  MimiNode form = ui_form(section);
  mimiSetRowGap(form, UI_SP(MD));
  /* Animated as the platform animates it. */
  mimiText(form, "Not started");
  bar(form, "Not started", 0);
  mimiText(form, "A third");
  bar(form, "A third", 1.0 / 3.0);
  mimiText(form, "Done");
  bar(form, "Done", 1);
  mimiText(form, "Unknown");
  bar(form, "Unknown", NAN);
}

typedef struct {
  MimiNode page;
  double value;
  MimiBool32 indeterminate, running;
  unsigned step;
  UiTimer timer;
  MimiNode bar, label, slider, toggle, download;
  /* Looked up as the page is built, for the platform option's tweak. */
#if defined(_WIN32)
  PFN_mimiSetWinUiPropertyROP set_property;
#elif defined(SHOWCASE_KDE)
  PFN_mimiGetQtObjectPropertyROP get_object;
  PFN_mimiSetQtStringPropertyROP set_string;
#endif
} State;

static void show(State* s) {
  mimiSetProgress(s->bar, s->indeterminate ? NAN : s->value / 100);
  mimiSetTextf(s->label, MIMI_TEXT_PROPERTY_TEXT, "Value (%.0f%%)", s->value);
  mimiSetValueNumber(s->slider, s->value);
  mimiSetChecked(s->toggle, s->indeterminate);
  mimiSetEnabled(s->slider, !s->running);
  mimiSetEnabled(s->toggle, !s->running);
  mimiSetEnabled(s->download, !s->running);
}

/* A second connecting, then twenty steps of a tenth of a second. */
static void tick(void* user, MimiNode node,
                 const MimiEventDataBaseHeader* event) {
  (void)node;
  (void)event;
  State* s = user;
  if (s->step == 0) {
    /* In place of the one-shot timer, let go as it fired. */
    s->indeterminate = MIMI_FALSE;
    s->timer = ui_timer(s->page, 100, true, tick, s);
  } else {
    s->value = s->step * 5.0;
  }
  if (++s->step > 20) {
    ui_timer_stop(&s->timer);
    s->running = MIMI_FALSE;
  }
  show(s);
}

static void value_changed(void* user, MimiNode node,
                          const MimiEventDataBaseHeader* event) {
  (void)node;
  State* s = user;
  const MimiEventDataNumberChanged* changed = mimiEventAsNumberChanged(event);
  if (!changed) return;
  s->value = changed->value;
  show(s);
}

static void indeterminate_toggled(void* user, MimiNode node,
                                  const MimiEventDataBaseHeader* event) {
  (void)node;
  State* s = user;
  const MimiEventDataToggled* toggled = mimiEventAsToggled(event);
  if (!toggled) return;
  s->indeterminate = toggled->checked;
  show(s);
}

static void download_clicked(void* user, MimiNode node,
                             const MimiEventDataBaseHeader* event) {
  (void)node;
  State* s = user;
  if (!mimiEventAsClicked(event)) return;
  s->running = s->indeterminate = MIMI_TRUE;
  s->value = 0;
  s->step = 0;
  s->timer = ui_timer(s->page, 1000, false, tick, s);
  show(s);
}

/* Its timer stops with it. */
static void gone(void* user, MimiNode node,
                 const MimiEventDataBaseHeader* event) {
  (void)node;
  (void)event;
  ui_timer_stop(&((State*)user)->timer);
}

static void playground(State* s, MimiNode page) {
  s->value = 40;
  MimiNode section = ui_section(page, "Try it");
  MimiNode form = ui_form(section);
  s->label = mimiText(form, "");
  s->slider = mimiSlider(form, ui_on(value_changed, s));
  mimiSetLabel(s->slider, "Value");
  mimiSetNumberRange(s->slider, 0, 100, 0);
  mimiText(form, "Indeterminate");
  s->toggle =
      mimiSwitch(form, "Indeterminate", ui_on(indeterminate_toggled, s));
  MimiNode row = ui_row(section, MIMI_SPACING_MD);
  s->bar = mimiProgress(row, .grow = 1);
  mimiSetLabel(s->bar, "Download");
  s->download = mimiButton(row, "Download", ui_on(download_clicked, s));
  show(s);
}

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
#elif defined(_WIN32)
static void paused(MimiNode node, void* bar, void* user) {
  (void)node;
  PFN_mimiSetWinUiPropertyROP set_property =
      *(PFN_mimiSetWinUiPropertyROP*)user;
  ui_check(set_property(bar, "ShowPaused", "True"), "ShowPaused");
}
#elif defined(SHOWCASE_KDE)
static void highlight(MimiNode node, void* bar, void* user) {
  (void)node;
  const State* s = user;
  void* palette = NULL;
  ui_check(s->get_object(bar, "palette", &palette), "palette");
  if (palette)
    ui_check(s->set_string(palette, "highlight", "#8e44ad"), "highlight");
}
#endif

static void platform_option(State* s, MimiNode page) {
  (void)s;
  MimiNode section = ui_section(page, "A platform option");
  bar(section, "Plain", 0.6);
  MimiNode tweaked = bar(section, "Tweaked", 0.6);
#if defined(__APPLE__)
  const char* about =
      ui_appkit_tweak(tweaked, small, NULL)
          ? "AppKit: controlSize small draws a thinner bar, as in a status "
            "bar or a list row."
          : "This port doesn't set it here.";
#elif defined(_WIN32)
  s->set_property =
      (PFN_mimiSetWinUiPropertyROP)ui_proc(tweaked, "mimiSetWinUiPropertyROP");
  const char* about =
      s->set_property && ui_winui_tweak(tweaked, paused, &s->set_property)
          ? "WinUI: ShowPaused draws the bar in its paused state."
          : "This port doesn't set it here.";
#elif defined(SHOWCASE_KDE)
  s->get_object = (PFN_mimiGetQtObjectPropertyROP)ui_proc(
      tweaked, "mimiGetQtObjectPropertyROP");
  s->set_string = (PFN_mimiSetQtStringPropertyROP)ui_proc(
      tweaked, "mimiSetQtStringPropertyROP");
  const char* about =
      s->get_object && s->set_string && ui_qt_tweak(tweaked, highlight, s)
          ? "Qt Quick: palette.highlight colours the filled part, in styles "
            "that draw it with the palette."
          : "This port doesn't set it here.";
#else
  static const UiGtkInt show_text = {"gtk_progress_bar_set_show_text", 1};
  const char* about = ui_gtk_set_int(tweaked, &show_text)
                          ? "GTK: show-text draws the percentage with the bar."
                          : "This port doesn't set it here.";
#endif
  ui_caption(section, about);
}

void page_progress(Showcase* app, MimiNode parent) {
  (void)app;
  State* s = ui_new(sizeof *s);
  s->page = ui_page(parent, s, gone);
  gallery(s->page);
  playground(s, s->page);
  platform_option(s, s->page);
}
