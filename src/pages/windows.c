/* Windows opened while the app runs, as mitsuami's examples/windows.rs:
   - a launcher whose "Edit…" buttons open one machine window each;
   - closing a machine window with unsaved changes asks first; without
     changes, it closes;
   - "Advanced…" in a machine window opens a dialog on that window: OK
     applies its changes to the machine window's form, Cancel (or Escape,
     or its close button) drops them. It closes with the machine window;
   - a machine window's "Maximized" and "Resizable" switches maximize it
     and keep the user from resizing it; maximizing it from its title bar
     sets the switch. Both are kept with the machine, as its row keeps
     them in Rust: a machine window reopens as it was left;
   - "About" opens a window that its close button closes;
   - "Open machines as" picks how the machine windows open: plain windows,
     dialogs on the launcher, or dialogs that block the whole app. It
     applies from the next opening.
   The windows close when the page is left. */

#include <stdio.h>

#include "pages.h"

typedef struct {
  int memory, cpus;
} Settings;

enum {
  CLOSE,
  MEMORY,
  ADVANCED,
  MAXIMIZED,
  RESIZABLE,
  CANCEL,
  SAVE,
  ADVANCED_CLOSE,
  ADVANCED_CPUS,
  ADVANCED_CANCEL,
  ADVANCED_OK,
  EDIT,
  TARGETS
};

typedef struct Page Page;
typedef struct Machine Machine;

/* What a machine's node is, for its handler. */
typedef struct {
  Machine* machine;
  int which;
} Target;

struct Machine {
  Page* page;
  const char* name;
  Settings saved, form;
  /* The "Maximized" and "Resizable" switches, kept across openings. */
  MimiBool32 maximize, resize;
  /* The window while it's open, and what's in it. */
  MimiNode window, edit, summary, cpus_text, note, save, maximized;
  MimiNode advanced;
  int draft_cpus;
  Target targets[TARGETS];
};

struct Page {
  MimiInstance instance;
  MimiNode page, launcher;
  Machine machines[2];
  int open_as;
  MimiNode about;
};

static MimiBool32 unsaved(const Machine* m) {
  return m->form.memory != m->saved.memory || m->form.cpus != m->saved.cpus;
}

static void show_machine(Machine* m) {
  mimiSetTextf(m->summary, MIMI_TEXT_PROPERTY_TEXT, "%d MB, %d CPU",
               m->saved.memory, m->saved.cpus);
  mimiSetEnabled(m->edit, !m->window);
  if (!m->window) return;
  MimiBool32 changed = unsaved(m);
  if (changed)
    mimiSetTextf(m->window, MIMI_TEXT_PROPERTY_TITLE, "%s (edited)", m->name);
  else
    mimiSetTitle(m->window, m->name);
  mimiSetTextf(m->cpus_text, MIMI_TEXT_PROPERTY_TEXT, "Processors: %d",
               m->form.cpus);
  mimiSetHidden(m->note, !changed);
  mimiSetEnabled(m->save, changed);
}

static void close_advanced(Machine* m) {
  if (m->advanced) ui_check(mimiDestroyNode(m->advanced), "close");
  m->advanced = MIMI_NULL_HANDLE;
}

static void close_window(Machine* m) {
  close_advanced(m);
  if (m->window) ui_check(mimiDestroyNode(m->window), "close");
  m->window = MIMI_NULL_HANDLE;
}

static void close_machine(Machine* m) {
  close_window(m);
  show_machine(m);
}

static void ask_answer(void* user, MimiNode node,
                       const MimiEventDataBaseHeader* event) {
  (void)node;
  Machine* m = user;
  const MimiEventDataAlertAnswered* answer = mimiEventAsAlertAnswered(event);
  if (!answer || answer->outcome != MIMI_REQUEST_OUTCOME_COMPLETED) return;
  if (answer->buttonIndex == 0) {
    m->saved = m->form;
    close_machine(m);
  } else if (answer->buttonIndex == 2) {
    close_machine(m);
  }
}

static void ask_to_close(Machine* m) {
  if (!unsaved(m)) {
    close_machine(m);
    return;
  }
  char title[96];
  snprintf(title, sizeof title, "Save the changes to %s?", m->name);
  const MimiAlertButton buttons[] = {
      {.type = MIMI_TYPE_ALERT_BUTTON, .title = "Save"},
      {.type = MIMI_TYPE_ALERT_BUTTON, .title = "Cancel"},
      {.type = MIMI_TYPE_ALERT_BUTTON, .title = "Don't Save"},
  };
  MimiAlertInfo info = {
      .type = MIMI_TYPE_ALERT_INFO,
      .window = m->window,
      .userData = ui_request(m->page->page, ask_answer, m),
      .title = title,
      .message = "Your changes are lost if you don't save them.",
      .style = MIMI_ALERT_STYLE_WARNING,
      .buttonCount = UI_LEN(buttons),
      .buttons = buttons,
  };
  ui_check(mimiShowAlert(m->page->instance, &info, NULL), "alert");
}

static void open_advanced(Machine* m);
static void open_machine(Machine* m);

static void machine_event(void* user, MimiNode node,
                          const MimiEventDataBaseHeader* event) {
  (void)node;
  /* Heard after the page has gone, which destroys its windows. */
  if (mimiEventAsNodeDestroyed(event)) return;
  Target* t = user;
  Machine* m = t->machine;
  MimiBool32 click = mimiEventAsClicked(event) != NULL;
  const MimiEventDataToggled* toggled = mimiEventAsToggled(event);
  const MimiEventDataNumberChanged* number = mimiEventAsNumberChanged(event);
  switch (t->which) {
    case CLOSE: {
      const MimiEventDataWindowMaximizedChanged* maximized =
          mimiEventAsWindowMaximizedChanged(event);
      if (mimiEventAsWindowCloseRequested(event))
        ask_to_close(m);
      else if (maximized) {
        m->maximize = maximized->maximized;
        mimiSetChecked(m->maximized, m->maximize);
      }
      return;
    }
    case MEMORY:
      if (!number) return;
      m->form.memory = (int)number->value;
      break;
    case ADVANCED:
      if (click) open_advanced(m);
      return;
    case MAXIMIZED:
      if (!toggled) return;
      m->maximize = toggled->checked;
      mimiSetMaximized(m->window, m->maximize);
      return;
    case RESIZABLE:
      if (!toggled) return;
      m->resize = toggled->checked;
      mimiSetResizable(m->window, m->resize);
      return;
    case CANCEL:
      if (click) ask_to_close(m);
      return;
    case SAVE:
      if (!click) return;
      m->saved = m->form;
      close_machine(m);
      return;
    case ADVANCED_CLOSE:
      if (mimiEventAsWindowCloseRequested(event)) close_advanced(m);
      return;
    case ADVANCED_CPUS:
      if (number) m->draft_cpus = (int)number->value;
      return;
    case ADVANCED_CANCEL:
      if (click) close_advanced(m);
      return;
    case ADVANCED_OK:
      if (!click) return;
      m->form.cpus = m->draft_cpus;
      close_advanced(m);
      break;
    case EDIT:
      if (click) open_machine(m);
      return;
  }
  show_machine(m);
}

/* The userData of a machine's node: its handler, and which it is. */
static void* on(Machine* m, int which) {
  Target* t = &m->targets[which];
  t->machine = m;
  t->which = which;
  return ui_on(machine_event, t);
}

static MimiNode labelled_row(MimiNode parent, const char* label) {
  MimiNode row = ui_row(parent, MIMI_SPACING_MD);
  mimiText(row, label);
  return row;
}

/* A dialog's buttons, at its end. */
static MimiNode button_row(MimiNode parent) {
  return mimiRow(parent, .gap = UI_SP(SM), .alignItems = MIMI_ALIGN_CENTER,
                 .justifyContent = MIMI_JUSTIFY_END);
}

static MimiNode content_of(MimiNode window, MimiSpacing gap) {
  return mimiColumn(window, .gap = mimiLengthSpacing(gap),
                    .padding = mimiEdgesAll(UI_SP(XL)));
}

/* The advanced settings of a machine window's form, in a dialog on that
   window. Its own draft starts from the form at each opening. */
static void open_advanced(Machine* m) {
  if (m->advanced) return;
  m->draft_cpus = m->form.cpus;
  m->advanced = mimiWindow(m->page->instance, "Advanced",
                           .userData = on(m, ADVANCED_CLOSE), .size = {480, 0},
                           .sizing = MIMI_WINDOW_SIZING_FIT_CONTENT_HEIGHT);
  ui_check(mimiSetWindowModal(m->advanced, m->window, MIMI_MODALITY_OWNER),
           "modal");
  MimiNode content = content_of(m->advanced, MIMI_SPACING_LG);
  MimiNode cpus = mimiNumberInput(labelled_row(content, "Processors"),
                                  on(m, ADVANCED_CPUS));
  mimiSetLabel(cpus, "Processors");
  ui_check(mimiSetNumberRange(cpus, 1, 16, 0), "range");
  mimiSetValueNumber(cpus, m->draft_cpus);
  MimiNode buttons = button_row(content);
  MimiNode cancel = mimiButton(buttons, "Cancel", on(m, ADVANCED_CANCEL));
  mimiSetButtonRole(cancel, MIMI_BUTTON_ROLE_CANCEL);
  MimiNode ok = mimiButton(buttons, "OK", on(m, ADVANCED_OK));
  mimiSetButtonRole(ok, MIMI_BUTTON_ROLE_DEFAULT);
}

static void open_machine(Machine* m) {
  if (m->window) return;
  /* Each opening starts from what's saved. A dialog is as tall as what
     it shows; a plain window has a size of its own. */
  m->form = m->saved;
  MimiBool32 plain = m->page->open_as == 0;
  m->window =
      mimiWindow(m->page->instance, m->name, .userData = on(m, CLOSE),
                 .size = {360, plain ? 260 : 0},
                 .sizing = plain ? MIMI_WINDOW_SIZING_FIXED
                                 : MIMI_WINDOW_SIZING_FOLLOW_CONTENT_HEIGHT);
  if (!plain)
    ui_check(
        mimiSetWindowModal(m->window, m->page->launcher,
                           m->page->open_as == 1 ? MIMI_MODALITY_OWNER
                                                 : MIMI_MODALITY_APPLICATION),
        "modal");
  mimiSetMaximized(m->window, m->maximize);
  mimiSetResizable(m->window, m->resize);

  MimiNode content = content_of(m->window, MIMI_SPACING_LG);
  MimiNode memory =
      mimiNumberInput(labelled_row(content, "Memory (MB)"), on(m, MEMORY));
  mimiSetLabel(memory, "Memory (MB)");
  ui_check(mimiSetNumberRange(memory, 16, 512, 16), "range");
  mimiSetValueNumber(memory, m->form.memory);

  MimiNode cpus_row = ui_row(content, MIMI_SPACING_MD);
  m->cpus_text = mimiText(cpus_row, "", .grow = 1);
  mimiButton(cpus_row, "Advanced\xE2\x80\xA6", on(m, ADVANCED));

  MimiNode switches = ui_row(content, MIMI_SPACING_MD);
  mimiText(switches, "Maximized");
  m->maximized = mimiSwitch(switches, "Maximized", on(m, MAXIMIZED));
  mimiSetChecked(m->maximized, m->maximize);
  mimiText(switches, "Resizable");
  MimiNode resizable = mimiSwitch(switches, "Resizable", on(m, RESIZABLE));
  mimiSetChecked(resizable, m->resize);

  m->note = mimiText(content,
                     "Changes take effect the next time the machine starts.");
  MimiNode buttons = button_row(content);
  MimiNode cancel = mimiButton(buttons, "Cancel", on(m, CANCEL));
  mimiSetButtonRole(cancel, MIMI_BUTTON_ROLE_CANCEL);
  m->save = mimiButton(buttons, "Save", on(m, SAVE));
  mimiSetButtonRole(m->save, MIMI_BUTTON_ROLE_DEFAULT);
  show_machine(m);
}

static void machine_row(Machine* m, MimiNode parent) {
  MimiNode row = ui_row(parent, MIMI_SPACING_MD);
  mimiText(row, m->name, .grow = 1);
  m->summary = mimiText(row, "");
  m->edit = mimiButton(row, "Edit\xE2\x80\xA6", on(m, EDIT));
  show_machine(m);
}

static void about_closed(void* user, MimiNode node,
                         const MimiEventDataBaseHeader* event) {
  (void)node;
  Page* p = user;
  if (!mimiEventAsWindowCloseRequested(event)) return;
  ui_check(mimiDestroyNode(p->about), "close");
  p->about = MIMI_NULL_HANDLE;
}

static void about_clicked(void* user, MimiNode node,
                          const MimiEventDataBaseHeader* event) {
  (void)node;
  Page* p = user;
  if (!mimiEventAsClicked(event) || p->about) return;
  p->about = mimiWindow(p->instance, "About",
                        .userData = ui_on(about_closed, p), .size = {480, 0},
                        .sizing = MIMI_WINDOW_SIZING_FIT_CONTENT_HEIGHT);
  MimiNode content = content_of(p->about, MIMI_SPACING_SM);
  ui_heading(content, "mitsuami");
  mimiText(content, "Windows opened while the app runs.");
}

static void open_as(void* user, MimiNode node,
                    const MimiEventDataBaseHeader* event) {
  (void)node;
  Page* p = user;
  const MimiEventDataSelectionChanged* chosen =
      mimiEventAsSelectionChanged(event);
  if (chosen) p->open_as = (int)chosen->index;
}

/* The windows the page opened go with it. */
static void gone(void* user, MimiNode node,
                 const MimiEventDataBaseHeader* event) {
  (void)node;
  (void)event;
  Page* p = user;
  for (size_t i = 0; i < UI_LEN(p->machines); i++)
    close_window(&p->machines[i]);
  if (p->about) ui_check(mimiDestroyNode(p->about), "close");
  p->about = MIMI_NULL_HANDLE;
}

void page_windows(Showcase* app, MimiNode parent) {
  static const char* const ways[] = {"Plain windows", "Blocking this window",
                                     "Blocking the app"};
  Page* p = ui_new(sizeof *p);
  p->page = ui_page(parent, p, gone);
  p->instance = ui_instance(p->page);
  p->launcher = showcase_window(app);
  p->open_as = 1;
  p->machines[0] = (Machine){
      .page = p, .name = "Windows 98", .saved = {64, 1}, .resize = MIMI_TRUE};
  p->machines[1] = (Machine){
      .page = p, .name = "Windows XP", .saved = {256, 2}, .resize = MIMI_TRUE};

  MimiNode column = ui_column(p->page, MIMI_SPACING_MD);
  MimiNode title = mimiText(column, "Machines");
  mimiSetTextStyle(title, MIMI_TEXT_STYLE_TITLE);
  MimiNode way =
      mimiSelect(labelled_row(column, "Open machines as"), ui_on(open_as, p));
  mimiSetLabel(way, "Open machines as");
  mimiSetOptions(way, UI_LEN(ways), ways);
  mimiSetSelected(way, p->open_as);
  for (size_t i = 0; i < UI_LEN(p->machines); i++)
    machine_row(&p->machines[i], column);
  MimiNode about_row = mimiRow(column, .justifyContent = MIMI_JUSTIFY_END);
  mimiButton(about_row, "About", ui_on(about_clicked, p));
}
