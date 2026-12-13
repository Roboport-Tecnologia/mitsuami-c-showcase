/* Switch, as mitsuami's examples/switch.rs:
   - off and on, enabled and disabled, each beside a caption, since most
     platforms draw none: the label is its accessible name;
   - a playground: the switch, and its props to change.
   - a raw platform setting, through the platform's native tweak: GTK's
     state-set, delaying the switch's state; AppKit's small control size; the Qt
     Quick Switch's own text; WinUI's OnContent and OffContent (untested: only
     compiled). */

#include <stdlib.h>
#include <string.h>

#if defined(__APPLE__)
#include <objc/message.h>
#include <objc/runtime.h>
#endif

#include <mitsuami/mitsuami_rop_qt_native.h>
#include <mitsuami/mitsuami_rop_winui_native.h>

#include "pages.h"

/* A caption and a switch, as settings screens pair them: the caption's
   text is the switch's label. */
static MimiNode setting(MimiNode parent, const char* label, MimiBool32 on,
                        MimiBool32 enabled, MimiNode* caption, void* handler) {
  MimiNode row = ui_row(parent, MIMI_SPACING_MD);
  MimiNode text = mimiText(row, label, .grow = 1);
  if (caption) *caption = text;
  MimiNode control = mimiSwitch(row, label, handler);
  mimiSetChecked(control, on);
  mimiSetEnabled(control, enabled);
  return control;
}

static void gallery(MimiNode page) {
  MimiNode section = ui_column(page, MIMI_SPACING_SM);
  ui_heading(section, "States");
  setting(section, "Off", MIMI_FALSE, MIMI_TRUE, NULL, NULL);
  setting(section, "On", MIMI_TRUE, MIMI_TRUE, NULL, NULL);
  setting(section, "Off, disabled", MIMI_FALSE, MIMI_FALSE, NULL, NULL);
  setting(section, "On, disabled", MIMI_TRUE, MIMI_FALSE, NULL, NULL);
}

typedef struct {
  MimiNode control, caption, on, flips_text;
  unsigned flips;
  /* The platform option's Qt setter. */
  PFN_mimiSetQtStringPropertyROP qt;
  /* Its WinUI setter. */
  PFN_mimiSetWinUiPropertyROP winui;
} Page;

static void label_changed(void* user, MimiNode node,
                          const MimiEventDataBaseHeader* event) {
  (void)node;
  Page* p = user;
  const MimiEventDataTextChanged* changed = mimiEventAsTextChanged(event);
  if (!changed) return;
  mimiSetLabel(p->control, changed->text);
  mimiSetText(p->caption, changed->text);
}

static void on_toggled(void* user, MimiNode node,
                       const MimiEventDataBaseHeader* event) {
  (void)node;
  Page* p = user;
  const MimiEventDataToggled* toggled = mimiEventAsToggled(event);
  if (toggled) mimiSetChecked(p->control, toggled->checked);
}

static void enabled_toggled(void* user, MimiNode node,
                            const MimiEventDataBaseHeader* event) {
  (void)node;
  Page* p = user;
  const MimiEventDataToggled* toggled = mimiEventAsToggled(event);
  if (toggled) mimiSetEnabled(p->control, toggled->checked);
}

static void flipped(void* user, MimiNode node,
                    const MimiEventDataBaseHeader* event) {
  (void)node;
  Page* p = user;
  const MimiEventDataToggled* toggled = mimiEventAsToggled(event);
  if (!toggled) return;
  /* The On checkbox and the switch share one value. */
  mimiSetChecked(p->on, toggled->checked);
  p->flips++;
  if (p->flips == 1)
    mimiSetText(p->flips_text, "Flipped once");
  else
    mimiSetTextf(p->flips_text, MIMI_TEXT_PROPERTY_TEXT, "Flipped %u times",
                 p->flips);
}

static MimiNode checkbox(MimiNode form, const char* label, UiHandler handler,
                         Page* p) {
  mimiText(form, label);
  MimiNode box = mimiCheckbox(form, label, ui_on(handler, p));
  mimiSetChecked(box, MIMI_TRUE);
  return box;
}

static void playground(Page* p, MimiNode page) {
  MimiNode section = ui_section(page, "Try it");
  MimiNode form = ui_form(section);
  mimiText(form, "Label");
  MimiNode label = mimiTextInput(form, "Wi-Fi", ui_on(label_changed, p));
  mimiSetA11yLabel(label, "Label");
  p->on = checkbox(form, "On", on_toggled, p);
  checkbox(form, "Enabled", enabled_toggled, p);
  p->control = setting(section, "Wi-Fi", MIMI_TRUE, MIMI_TRUE, &p->caption,
                       ui_on(flipped, p));
  p->flips_text = ui_caption(section, "Not flipped yet");
}

#if defined(__APPLE__)
static void small(MimiNode node, void* view, void* user) {
  (void)node;
  (void)user;
  /* NSControlSizeSmall: as macOS uses in dense settings lists. */
  ((void (*)(void*, SEL, unsigned long))objc_msgSend)(
      view, sel_registerName("setControlSize:"), 1);
}
#elif !defined(_WIN32) && !defined(SHOWCASE_KDE)
/* GTK and GLib, found in the process. */
#define LOOK_UP(var, name) (*(void**)&(var) = ui_gtk_function(name))

typedef struct {
  void* widget;
  int on;
} Delayed;

static void settle(void* user) {
  Delayed* delayed = user;
  void (*set_state)(void*, int);
  void (*unref)(void*);
  LOOK_UP(set_state, "gtk_switch_set_state");
  LOOK_UP(unref, "g_object_unref");
  set_state(delayed->widget, delayed->on);
  unref(delayed->widget);
  free(delayed);
}

/* state-set: the state follows a second after the switch is flipped. */
static int state_set(void* widget, int on, void* user) {
  (void)user;
  void* (*ref)(void*);
  unsigned (*timeout_once)(unsigned, void (*)(void*), void*);
  LOOK_UP(ref, "g_object_ref");
  LOOK_UP(timeout_once, "g_timeout_add_once");
  Delayed* delayed = ui_new(sizeof *delayed);
  delayed->widget = ref(widget);
  delayed->on = on;
  timeout_once(1000, settle, delayed);
  return 1; /* handled: GTK leaves the state alone */
}

static void delay_state(MimiNode node, void* widget, void* user) {
  (void)node;
  (void)user;
  const char* (*get_name)(void*);
  void (*set_name)(void*, const char*);
  unsigned long (*connect)(void*, const char*, void*, void*, void*, int);
  LOOK_UP(get_name, "gtk_widget_get_name");
  LOOK_UP(set_name, "gtk_widget_set_name");
  LOOK_UP(connect, "g_signal_connect_data");
  /* Once: a tweak runs again whenever the props change. */
  if (strcmp(get_name(widget), "delayed") == 0) return;
  set_name(widget, "delayed");
  int (*handler)(void*, int, void*) = state_set;
  void* callback;
  memcpy(&callback, &handler, sizeof callback);
  connect(widget, "state-set", callback, NULL, NULL, 0);
}
#endif

#if defined(SHOWCASE_KDE)
/* `set` is the extension's setter, looked up when the page is built: a
   tweak makes no mimi calls. */
static void own_text(MimiNode node, void* item, void* user) {
  (void)node;
  const PFN_mimiSetQtStringPropertyROP* set = user;
  ui_check((*set)(item, "text", "Tweaked"), "text");
}
#elif defined(_WIN32)
/* `set` is the extension's setter, looked up when the page is built: a
   tweak makes no mimi calls. */
static void on_off(MimiNode node, void* element, void* user) {
  (void)node;
  const PFN_mimiSetWinUiPropertyROP* set = user;
  ui_check((*set)(element, "OnContent", "On"), "OnContent");
  ui_check((*set)(element, "OffContent", "Off"), "OffContent");
}
#endif

static void platform_option(PFN_mimiSetQtStringPropertyROP* qt,
                            PFN_mimiSetWinUiPropertyROP* winui, MimiNode page) {
  (void)qt;
  (void)winui;
  MimiNode section = ui_column(page, MIMI_SPACING_SM);
  ui_heading(section, "A platform option");
  setting(section, "Plain", MIMI_TRUE, MIMI_TRUE, NULL, NULL);
  MimiNode tweaked =
      setting(section, "Tweaked", MIMI_TRUE, MIMI_TRUE, NULL, NULL);
#if defined(__APPLE__)
  const char* about =
      ui_appkit_tweak(tweaked, small, NULL)
          ? "AppKit: controlSize small, as macOS uses in dense settings "
            "lists."
          : "This port doesn't set it here.";
#elif defined(_WIN32)
  *winui =
      (PFN_mimiSetWinUiPropertyROP)ui_proc(tweaked, "mimiSetWinUiPropertyROP");
  const char* about =
      *winui && ui_winui_tweak(tweaked, on_off, winui)
          ? "WinUI: OnContent and OffContent say On or Off beside the track."
          : "This port doesn't set it here.";
#elif defined(SHOWCASE_KDE)
  *qt = (PFN_mimiSetQtStringPropertyROP)ui_proc(tweaked,
                                                "mimiSetQtStringPropertyROP");
  const char* about =
      *qt && ui_qt_tweak(tweaked, own_text, qt)
          ? "Qt Quick: a Switch draws its own text beside the track."
          : "This port doesn't set it here.";
#else
  bool gtk = ui_gtk_function("g_timeout_add_once") &&
             ui_gtk_function("gtk_switch_set_state") &&
             ui_gtk_tweak(tweaked, delay_state, NULL);
  const char* about =
      gtk ? "GTK: state-set delays the switch's state by a second after it's "
            "flipped, as GNOME shows a setting that takes time to apply."
          : "This port doesn't set it here.";
#endif
  ui_caption(section, about);
}

void page_switch(Showcase* app, MimiNode parent) {
  (void)app;
  Page* p = ui_new(sizeof *p);
  MimiNode page = ui_page(parent, p, NULL);
  gallery(page);
  playground(p, page);
  platform_option(&p->qt, &p->winui, page);
}
