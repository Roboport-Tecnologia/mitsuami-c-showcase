/* Focus from code, as mitsuami's examples/focus.rs:
   - a form's buttons focus a field, as a click or Tab would: the one left
     empty after a failed Save;
   - a file name's field, with buttons that select its name without the
     extension, the extension, or all of it;
   - Rename… opens a dialog whose field is focused with the name selected
     as it opens.
   Selections count characters as people see them (graphemes), as
   mimiSelectText does. */

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "pages.h"

/* How many graphemes the first `bytes` of `text` hold. */
static uint32_t chars(const char* text, size_t bytes) {
  uint32_t n = 0;
  ui_check(mimiCountGraphemes(text, (uint32_t)bytes, &n), "graphemes");
  return n;
}

/* Its length, and where its name ends before the extension. */
static void parts(const char* name, uint32_t* len, uint32_t* stem) {
  *len = chars(name, strlen(name));
  const char* dot = strrchr(name, '.');
  *stem = dot && dot > name ? chars(name, (size_t)(dot - name)) : *len;
}

/* Unicode's White_Space, which Rust's trim() takes off. */
static MimiBool32 white_space(uint32_t c) {
  return (c >= 0x09 && c <= 0x0D) || c == 0x20 || c == 0x85 || c == 0xA0 ||
         c == 0x1680 || (c >= 0x2000 && c <= 0x200A) || c == 0x2028 ||
         c == 0x2029 || c == 0x202F || c == 0x205F || c == 0x3000;
}

/* Whether `text` (UTF-8) is empty once trimmed. */
static MimiBool32 blank(const char* text) {
  const unsigned char* at = (const unsigned char*)text;
  while (*at) {
    uint32_t c = *at;
    int more = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
    c &= more ? 0x3F >> more : 0x7F;
    at++;
    for (; more && (*at & 0xC0) == 0x80; more--) c = c << 6 | (*at++ & 0x3F);
    if (!white_space(c)) return MIMI_FALSE;
  }
  return MIMI_TRUE;
}

/* Replaces a page's string with a copy of `text`. */
static void keep(char** into, const char* text) {
  size_t size = strlen(text) + 1;
  char* copy = realloc(*into, size);
  if (!copy) abort();
  memcpy(copy, text, size);
  *into = copy;
}

typedef struct Page Page;

/* What a button of the page does. */
typedef struct {
  Page* page;
  int which;
} Action;

enum {
  FOCUS_NAME,
  FOCUS_EMAIL,
  SAVE,
  SELECT_NAME,
  SELECT_EXTENSION,
  SELECT_ALL,
  OPEN,
  CANCEL,
  COMMIT,
  ACTIONS
};

struct Page {
  MimiInstance instance;
  MimiNode launcher;
  Action actions[ACTIONS];
  /* The form's. Each string is the page's, freed with it. */
  char *name, *email;
  MimiNode name_field, email_field, status;
  /* The file name's. */
  char* file_name;
  MimiNode file_field;
  /* The dialog's. */
  char *file, *draft;
  MimiNode file_text, dialog, rename;
};

static MimiNode field(MimiNode parent, const char* label,
                      const char* placeholder, void* on) {
  MimiNode node = mimiTextInput(parent, .userData = on);
  mimiSetA11yLabel(node, label);
  if (placeholder) mimiSetPlaceholder(node, placeholder);
  return node;
}

/* A group's content, in the group. */
static MimiNode group(MimiNode parent, const char* title, MimiNode* content,
                      MimiBool32 row) {
  MimiNode node = mimiGroup(parent, title);
  *content =
      row ? ui_row(node, MIMI_SPACING_MD) : ui_column(node, MIMI_SPACING_SM);
  return node;
}

static void close_dialog(Page* p) {
  if (p->dialog) ui_check(mimiDestroyNode(p->dialog), "close");
  p->dialog = MIMI_NULL_HANDLE;
}

/* As Rust's: Enter in the field commits even a blank name. */
static void commit(Page* p) {
  keep(&p->file, p->draft);
  mimiSetText(p->file_text, p->file);
  close_dialog(p);
}

static void open_dialog(Page* p);

static void form_save(Page* p) {
  if (blank(p->name)) {
    mimiSetText(p->status, "A name is needed.");
    ui_check(mimiFocusNode(p->name_field), "focus");
  } else if (blank(p->email)) {
    mimiSetText(p->status, "An email address is needed.");
    ui_check(mimiFocusNode(p->email_field), "focus");
  } else {
    mimiSetText(p->status, "Saved.");
  }
}

static void clicked(void* user, MimiNode node,
                    const MimiEventDataBaseHeader* event) {
  (void)node;
  if (!mimiEventAsClicked(event)) return;
  const Action* a = user;
  Page* p = a->page;
  uint32_t len, stem;
  parts(p->file_name, &len, &stem);
  switch (a->which) {
    case FOCUS_NAME:
      ui_check(mimiFocusNode(p->name_field), "focus");
      break;
    case FOCUS_EMAIL:
      ui_check(mimiFocusNode(p->email_field), "focus");
      break;
    case SAVE:
      form_save(p);
      break;
    case SELECT_NAME:
      ui_check(mimiSelectText(p->file_field, 0, stem), "select");
      break;
    case SELECT_EXTENSION:
      ui_check(
          mimiSelectText(p->file_field, stem + 1 < len ? stem + 1 : len, len),
          "select");
      break;
    case SELECT_ALL:
      ui_check(mimiSelectText(p->file_field, 0, UINT32_MAX), "select");
      break;
    case OPEN:
      open_dialog(p);
      break;
    case CANCEL:
      close_dialog(p);
      break;
    case COMMIT:
      commit(p);
      break;
  }
}

static void* on(Page* p, int which) {
  p->actions[which] = (Action){p, which};
  return ui_on(clicked, &p->actions[which]);
}

/* Keeps a field's text in one of the page's strings. */
static void keep_text(char** into, const MimiEventDataBaseHeader* event) {
  const MimiEventDataTextChanged* changed = mimiEventAsTextChanged(event);
  if (changed) keep(into, changed->text);
}

static void name_changed(void* user, MimiNode node,
                         const MimiEventDataBaseHeader* event) {
  (void)node;
  keep_text(&((Page*)user)->name, event);
}

static void email_changed(void* user, MimiNode node,
                          const MimiEventDataBaseHeader* event) {
  (void)node;
  keep_text(&((Page*)user)->email, event);
}

static void file_name_changed(void* user, MimiNode node,
                              const MimiEventDataBaseHeader* event) {
  (void)node;
  keep_text(&((Page*)user)->file_name, event);
}

static void a_form(Page* p, MimiNode page) {
  MimiNode column;
  group(page, "Focus a field", &column, MIMI_FALSE);
  p->name_field = field(column, "Name", "Name", ui_on(name_changed, p));
  p->email_field = field(column, "Email", "Email", ui_on(email_changed, p));
  MimiNode row = ui_row(column, MIMI_SPACING_SM);
  mimiButton(row, "Focus Name", on(p, FOCUS_NAME));
  mimiButton(row, "Focus Email", on(p, FOCUS_EMAIL));
  MimiNode save = mimiButton(row, "Save", on(p, SAVE));
  mimiSetButtonRole(save, MIMI_BUTTON_ROLE_DEFAULT);
  p->status = mimiText(row, "");
  mimiSetTextColor(p->status,
                   mimiColorSemantic(MIMI_SEMANTIC_COLOR_SECONDARY_LABEL));
}

static void selection(Page* p, MimiNode page) {
  keep(&p->file_name, "\xF0\x9F\x8C\x85 Sunrise.2026.jpeg");
  MimiNode column;
  group(page, "Select part of a field", &column, MIMI_FALSE);
  p->file_field = field(column, "File name", NULL, ui_on(file_name_changed, p));
  mimiSetValue(p->file_field, p->file_name);
  MimiNode row = ui_row(column, MIMI_SPACING_SM);
  mimiButton(row, "Select Name", on(p, SELECT_NAME));
  mimiButton(row, "Select Extension", on(p, SELECT_EXTENSION));
  mimiButton(row, "Select All", on(p, SELECT_ALL));
}

static void draft_event(void* user, MimiNode node,
                        const MimiEventDataBaseHeader* event) {
  (void)node;
  if (mimiEventAsNodeDestroyed(event)) return;
  Page* p = user;
  if (mimiEventAsTextChanged(event)) {
    keep_text(&p->draft, event);
    mimiSetEnabled(p->rename, !blank(p->draft));
  } else if (mimiEventAsSubmitted(event)) {
    commit(p);
  }
}

static void dialog_closed(void* user, MimiNode node,
                          const MimiEventDataBaseHeader* event) {
  (void)node;
  if (mimiEventAsWindowCloseRequested(event)) close_dialog(user);
}

/* Focused, with the name selected, as it opens: asked before the window
   is up, it's done once the field is there. */
static void open_dialog(Page* p) {
  if (p->dialog) return;
  p->dialog = mimiWindow(p->instance, "Rename",
                         .userData = ui_on(dialog_closed, p), .size = {360, 0},
                         .sizing = MIMI_WINDOW_SIZING_FIT_CONTENT_HEIGHT);
  ui_check(mimiSetWindowModal(p->dialog, p->launcher, MIMI_MODALITY_OWNER),
           "modal");
  keep(&p->draft, p->file);
  MimiNode content = mimiColumn(p->dialog, .gap = UI_SP(MD),
                                .padding = mimiEdgesAll(UI_SP(XL)));
  mimiText(content, "New name:");
  MimiNode name = field(content, "New name", NULL, ui_on(draft_event, p));
  mimiSetValue(name, p->draft);
  MimiNode buttons =
      mimiRow(content, .gap = UI_SP(SM), .alignItems = MIMI_ALIGN_CENTER,
              .justifyContent = MIMI_JUSTIFY_END);
  MimiNode cancel = mimiButton(buttons, "Cancel", on(p, CANCEL));
  mimiSetButtonRole(cancel, MIMI_BUTTON_ROLE_CANCEL);
  p->rename = mimiButton(buttons, "Rename", on(p, COMMIT));
  mimiSetButtonRole(p->rename, MIMI_BUTTON_ROLE_DEFAULT);
  mimiSetEnabled(p->rename, !blank(p->draft));
  uint32_t len, stem;
  parts(p->draft, &len, &stem);
  ui_check(mimiSelectText(name, 0, stem), "select");
}

static void rename_dialog(Page* p, MimiNode page) {
  keep(&p->file, "Quarterly report.pdf");
  MimiNode row;
  group(page, "Focus as a dialog opens", &row, MIMI_TRUE);
  p->file_text = mimiText(row, p->file, .grow = 1);
  mimiButton(row, "Rename\xE2\x80\xA6", on(p, OPEN));
}

/* The dialog goes with the page, and its strings with its state. */
static void gone(void* user, MimiNode node,
                 const MimiEventDataBaseHeader* event) {
  (void)node;
  (void)event;
  Page* p = user;
  close_dialog(p);
  free(p->name);
  free(p->email);
  free(p->file_name);
  free(p->file);
  free(p->draft);
}

void page_focus(Showcase* app, MimiNode parent) {
  Page* p = ui_new(sizeof *p);
  MimiNode page = ui_page(parent, p, gone);
  p->instance = ui_instance(page);
  p->launcher = showcase_window(app);
  keep(&p->name, "");
  keep(&p->email, "");
  MimiNode column = ui_column(page, MIMI_SPACING_LG);
  a_form(p, column);
  selection(p, column);
  rename_dialog(p, column);
}
