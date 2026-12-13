/* Text area, as mitsuami's examples/text_area.rs:
   - a feedback form: Return starts a new line in the message, and the
     button sends it; past 280 characters the message has an error, and
     can't be sent;
   - a build log, in the monospace text style: Start adds a line every
     quarter second (a timer), and the log keeps its end in view.
     "Save…" opens the platform's save dialog, named build.log, with log
     files first and every file as a second filter, in the folder it last
     saved to, and writes the log there;
   - a playground: how many lines tall it is, whether its lines wrap,
     read-only, enabled, and what the text holds.
   - a raw platform setting, on the native text view: GTK's monospace, AppKit's
     continuous spell checking, Qt Quick's wrapMode, WinUI's Header (untested:
     only compiled). */

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(__APPLE__)
#include <objc/message.h>
#include <objc/runtime.h>
#endif

#include <mitsuami/mitsuami_rop_qt_native.h>
#include <mitsuami/mitsuami_rop_winui_native.h>

#include "pages.h"
#include "paths.h"

#define LIMIT 280

/* Text of any length, kept in the page's state: freed with it. */
static void keep(char** kept, const char* text) {
  size_t size = strlen(text) + 1;
  char* grown = realloc(*kept, size);
  if (!grown) abort();
  memcpy(grown, text, size);
  *kept = grown;
}

static unsigned long chars(const char* text) {
  unsigned long n = 0;
  for (const unsigned char* p = (const unsigned char*)text; *p; p++)
    n += (*p & 0xc0) != 0x80;
  return n;
}

static bool blank(const char* text) {
  for (; *text; text++)
    if (!isspace((unsigned char)*text)) return false;
  return true;
}

/* A caption that takes a row's free width. */
static MimiNode growing_caption(MimiNode row) {
  MimiNode node = mimiText(row, "", .grow = 1);
  mimiSetTextStyle(node, MIMI_TEXT_STYLE_CAPTION);
  return node;
}

typedef struct {
  /* The subject and message, and the subject last sent (NULL until
     then). */
  char *subject, *message, *sent;
  MimiNode area, caption, send;
} Form;

static void show_form(Form* f) {
  unsigned long length = chars(f->message);
  if (length > LIMIT) {
    /* Past the limit, the caption is the error. */
    mimiSetTextf(f->area, MIMI_TEXT_PROPERTY_ERROR,
                 "%lu characters over the %d a message can have",
                 length - LIMIT, LIMIT);
    mimiSetTextf(f->caption, MIMI_TEXT_PROPERTY_TEXT,
                 "%lu characters over the %d a message can have",
                 length - LIMIT, LIMIT);
  } else {
    mimiSetError(f->area, "");
    if (f->sent && f->sent[0])
      mimiSetTextf(f->caption, MIMI_TEXT_PROPERTY_TEXT,
                   "Sent \xE2\x80\x9C%s\xE2\x80\x9D", f->sent);
    else if (f->sent)
      mimiSetText(f->caption, "Sent");
    else
      mimiSetText(f->caption, "Return starts a new line; the button sends it");
  }
  mimiSetEnabled(f->send, !blank(f->message) && length <= LIMIT);
}

static void subject_changed(void* user, MimiNode node,
                            const MimiEventDataBaseHeader* event) {
  (void)node;
  Form* f = user;
  const MimiEventDataTextChanged* changed = mimiEventAsTextChanged(event);
  if (changed) keep(&f->subject, changed->text);
}

static void message_changed(void* user, MimiNode node,
                            const MimiEventDataBaseHeader* event) {
  (void)node;
  Form* f = user;
  const MimiEventDataTextChanged* changed = mimiEventAsTextChanged(event);
  if (!changed) return;
  keep(&f->message, changed->text);
  show_form(f);
}

static void send_clicked(void* user, MimiNode node,
                         const MimiEventDataBaseHeader* event) {
  (void)node;
  Form* f = user;
  if (!mimiEventAsClicked(event)) return;
  keep(&f->sent, f->subject);
  keep(&f->message, "");
  mimiSetValue(f->area, "");
  show_form(f);
}

static void feedback(Form* f, MimiNode page) {
  keep(&f->subject, "");
  keep(&f->message, "");
  MimiNode section = ui_section(page, "Feedback");
  MimiNode subject =
      mimiTextInput(section, .userData = ui_on(subject_changed, f));
  mimiSetA11yLabel(subject, "Subject");
  mimiSetPlaceholder(subject, "Subject");
  f->area = mimiTextArea(section, .userData = ui_on(message_changed, f));
  mimiSetA11yLabel(f->area, "Message");
  mimiSetPlaceholder(f->area, "What happened?");
  mimiSetLines(f->area, 5);
  MimiNode row = ui_row(section, MIMI_SPACING_MD);
  f->caption = growing_caption(row);
  f->send = mimiButton(row, "Send", ui_on(send_clicked, f));
  mimiSetButtonRole(f->send, MIMI_BUTTON_ROLE_DEFAULT);
  show_form(f);
}

static const char* const steps[] = {"Resolving", "Downloading", "Compiling",
                                    "Linking", "Testing"};

typedef struct {
  /* The log, `length` bytes of `size`, ending in a NUL. */
  char* text;
  size_t length, size;
  unsigned line;
  UiTimer timer;
  /* Where it was last saved, and what came of it (NULL: neither yet). */
  char *saved_in, *saved;
  MimiNode window, area, count, clear, save, start;
} Build;

static bool running(const Build* b) {
  return b->timer.timer != MIMI_NULL_HANDLE;
}

static void show_build(Build* b) {
  mimiSetValue(b->area, b->text);
  unsigned lines = 0;
  for (const char* p = b->text; *p; p++) lines += *p == '\n';
  if (b->saved)
    mimiSetTextf(b->count, MIMI_TEXT_PROPERTY_TEXT, "%u lines. %s", lines,
                 b->saved);
  else
    mimiSetTextf(b->count, MIMI_TEXT_PROPERTY_TEXT, "%u lines", lines);
  mimiSetEnabled(b->clear, !running(b));
  mimiSetEnabled(b->save, !running(b) && b->length > 0);
  mimiSetLabel(b->start, running(b) ? "Stop" : "Start");
}

/* Adds `line` to the log, which grows as it needs. */
static void append(Build* b, const char* line) {
  size_t length = strlen(line);
  if (b->length + length + 1 > b->size) {
    size_t size = b->size ? b->size : 256;
    while (b->length + length + 1 > size) size *= 2;
    char* grown = realloc(b->text, size);
    if (!grown) abort();
    b->text = grown;
    b->size = size;
  }
  memcpy(b->text + b->length, line, length + 1);
  b->length += length;
}

static void next_line(void* user, MimiNode node,
                      const MimiEventDataBaseHeader* event) {
  (void)node;
  (void)event;
  Build* b = user;
  if (++b->line > 60) {
    append(b, "     Finished\n");
    ui_timer_stop(&b->timer);
  } else {
    /* A line's number and its step's name: far shorter than this. */
    char line[64];
    const char* step = steps[(b->line - 1) * UI_LEN(steps) / 60];
    snprintf(line, sizeof line, "%3u  %s unit %u\n", b->line, step, b->line);
    append(b, line);
  }
  show_build(b);
}

static void clear_clicked(void* user, MimiNode node,
                          const MimiEventDataBaseHeader* event) {
  (void)node;
  Build* b = user;
  if (!mimiEventAsClicked(event)) return;
  b->length = 0;
  b->text[0] = '\0';
  show_build(b);
}

/* What came of a save, for the caption: malloc'd. */
static char* outcome(const char* format, const char* text) {
  int size = snprintf(NULL, 0, format, text);
  char* out = ui_new((size_t)(size > 0 ? size : 0) + 1);
  snprintf(out, (size_t)size + 1, format, text);
  return out;
}

static void saved(void* user, MimiNode node,
                  const MimiEventDataBaseHeader* event) {
  (void)node;
  Build* b = user;
  const MimiEventDataFileDialogAnswered* answer =
      mimiEventAsFileDialogAnswered(event);
  if (!answer || answer->outcome != MIMI_REQUEST_OUTCOME_COMPLETED ||
      !answer->pathCount)
    return;
  const char* path = answer->paths[0];
  FILE* file = paths_open(path, "wb");
  bool written = file && fwrite(b->text, 1, b->length, file) == b->length;
  /* As Rust's io::Error says it: the system's text, then its number. */
  int error = errno;
  if (file && fclose(file) != 0 && written) {
    written = false;
    error = errno;
  }
  free(b->saved);
  if (written) {
    b->saved = outcome("Saved to %s", path);
  } else {
    char reason[256];
    snprintf(reason, sizeof reason, "%s (os error %d)", strerror(error), error);
    b->saved = outcome("Not saved: %s", reason);
  }
  free(b->saved_in);
  b->saved_in = paths_parent(path);
  show_build(b);
}

static void save_clicked(void* user, MimiNode node,
                         const MimiEventDataBaseHeader* event) {
  Build* b = user;
  if (!mimiEventAsClicked(event)) return;
  static const char* const logs[] = {"log", "txt"};
  const MimiFileFilter filters[] = {
      {.type = MIMI_TYPE_FILE_FILTER,
       .name = "Log files",
       .extensionCount = UI_LEN(logs),
       .extensions = logs},
      /* No extensions: every file. */
      {.type = MIMI_TYPE_FILE_FILTER, .name = "All files"},
  };
  MimiSaveFileDialogInfo info = {
      .type = MIMI_TYPE_SAVE_FILE_DIALOG_INFO,
      .window = b->window,
      .userData = ui_request(node, saved, b),
      .title = "Save build log",
      .name = "build.log",
      .startFolder = b->saved_in,
      .filterCount = UI_LEN(filters),
      .filters = filters,
  };
  ui_check(mimiShowSaveFileDialog(ui_instance(node), &info, NULL), "save file");
}

static void start_clicked(void* user, MimiNode node,
                          const MimiEventDataBaseHeader* event) {
  (void)node;
  Build* b = user;
  if (!mimiEventAsClicked(event)) return;
  if (running(b)) {
    ui_timer_stop(&b->timer);
  } else {
    b->line = 0;
    /* The log's timer goes with the page, as the Rust page's task does. */
    b->timer = ui_timer(b->area, 250, true, next_line, b);
  }
  show_build(b);
}

static void build_log(Build* b, MimiNode page) {
  append(b, "");
  MimiNode section = ui_section(page, "Build log");
  b->area = mimiTextArea(section);
  mimiSetA11yLabel(b->area, "Build log");
  mimiSetLines(b->area, 6);
  mimiSetReadOnly(b->area, MIMI_TRUE);
  mimiSetLineWrap(b->area, MIMI_FALSE);
  mimiSetFollowsEnd(b->area, MIMI_TRUE);
  mimiSetTextStyle(b->area, MIMI_TEXT_STYLE_MONOSPACE);
  MimiNode row = ui_row(section, MIMI_SPACING_MD);
  b->count = growing_caption(row);
  mimiSetMaxLines(b->count, 1);
  b->clear = mimiButton(row, "Clear", ui_on(clear_clicked, b));
  b->save = mimiButton(row, "Save\xE2\x80\xA6", ui_on(save_clicked, b));
  b->start = mimiButton(row, "Start", ui_on(start_clicked, b));
  show_build(b);
}

typedef struct {
  char* text;
  MimiNode area, caption;
} Play;

static void show_counts(Play* p) {
  unsigned lines = 0, words = 0;
  bool in_word = false;
  for (const char* c = p->text; *c; c++) {
    bool space = isspace((unsigned char)*c);
    words += !space && !in_word;
    in_word = !space;
  }
  /* As Rust's str::lines: a last line without its newline counts. */
  for (const char* c = p->text; *c;) {
    const char* end = strchr(c, '\n');
    lines++;
    c = end ? end + 1 : c + strlen(c);
  }
  mimiSetTextf(p->caption, MIMI_TEXT_PROPERTY_TEXT,
               "%u lines, %u words, %lu characters", lines, words,
               chars(p->text));
}

static void text_changed(void* user, MimiNode node,
                         const MimiEventDataBaseHeader* event) {
  (void)node;
  Play* p = user;
  const MimiEventDataTextChanged* changed = mimiEventAsTextChanged(event);
  if (!changed) return;
  keep(&p->text, changed->text);
  show_counts(p);
}

static void lines_changed(void* user, MimiNode node,
                          const MimiEventDataBaseHeader* event) {
  (void)node;
  Play* p = user;
  const MimiEventDataNumberChanged* changed = mimiEventAsNumberChanged(event);
  if (changed) mimiSetLines(p->area, changed->value);
}

static void wraps_toggled(void* user, MimiNode node,
                          const MimiEventDataBaseHeader* event) {
  (void)node;
  Play* p = user;
  const MimiEventDataToggled* toggled = mimiEventAsToggled(event);
  if (toggled) mimiSetLineWrap(p->area, toggled->checked);
}

static void read_only_toggled(void* user, MimiNode node,
                              const MimiEventDataBaseHeader* event) {
  (void)node;
  Play* p = user;
  const MimiEventDataToggled* toggled = mimiEventAsToggled(event);
  if (toggled) mimiSetReadOnly(p->area, toggled->checked);
}

static void enabled_toggled(void* user, MimiNode node,
                            const MimiEventDataBaseHeader* event) {
  (void)node;
  Play* p = user;
  const MimiEventDataToggled* toggled = mimiEventAsToggled(event);
  if (toggled) mimiSetEnabled(p->area, toggled->checked);
}

static void toggle(MimiNode form, const char* label, bool on, void* handler) {
  MimiNode node = mimiSwitch(form, label, handler);
  mimiSetChecked(node, on ? MIMI_TRUE : MIMI_FALSE);
}

static void playground(Play* p, MimiNode page) {
  keep(&p->text,
       "Edit me.\nEach line ends in a newline, and a line longer than the "
       "area is wide wraps, unless it's told not to.");
  MimiNode section = ui_section(page, "Try it");
  p->area = mimiTextArea(section, p->text, ui_on(text_changed, p));
  mimiSetA11yLabel(p->area, "Playground");
  mimiSetLines(p->area, 3);
  MimiNode form = ui_form(section);
  mimiText(form, "Lines");
  MimiNode lines =
      mimiNumberInput(ui_row(form, MIMI_SPACING_NONE), ui_on(lines_changed, p));
  mimiSetLabel(lines, "Lines");
  mimiSetNumberRange(lines, 1, 12, 0);
  mimiSetValueNumber(lines, 3);
  mimiText(form, "Wraps");
  toggle(form, "Wraps", true, ui_on(wraps_toggled, p));
  mimiText(form, "Read-only");
  toggle(form, "Read-only", false, ui_on(read_only_toggled, p));
  mimiText(form, "Enabled");
  toggle(form, "Enabled", true, ui_on(enabled_toggled, p));
  p->caption = ui_caption(section, "");
  show_counts(p);
}

/* The platform's own setting for a text view, past what mitsuami's props
   say. It runs again when they change: setting the same again changes
   nothing. */
#if defined(__APPLE__)
static void spell_checking(MimiNode node, void* view, void* user) {
  (void)node;
  (void)user;
  ((void (*)(void*, SEL, BOOL))objc_msgSend)(
      view, sel_registerName("setContinuousSpellCheckingEnabled:"), YES);
}
#endif

#if defined(SHOWCASE_KDE)
/* `set` is the extension's setter, looked up when the page is built: a
   tweak makes no mimi calls. */
static void wrap_anywhere(MimiNode node, void* item, void* user) {
  (void)node;
  const PFN_mimiSetQtIntPropertyROP* set = user;
  /* TextEdit.WrapAnywhere */
  ui_check((*set)(item, "wrapMode", 3), "wrapMode");
}
#elif defined(_WIN32)
/* `set` is the extension's setter, looked up when the page is built: a
   tweak makes no mimi calls. */
static void header(MimiNode node, void* element, void* user) {
  (void)node;
  const PFN_mimiSetWinUiPropertyROP* set = user;
  ui_check((*set)(element, "Header", "Message"), "Header");
}
#endif

static void platform_option(PFN_mimiSetQtIntPropertyROP* qt,
                            PFN_mimiSetWinUiPropertyROP* winui, MimiNode page) {
  (void)qt;
  (void)winui;
  static const char sample[] =
      "A line long enough to wrap, or not, as the platform sets it: recieve, "
      "teh.\nA second line.";
  MimiNode section = ui_section(page, "A platform option");
  MimiNode plain = mimiTextArea(section, sample);
  mimiSetA11yLabel(plain, "Plain");
  MimiNode tweaked = mimiTextArea(section, sample);
  mimiSetA11yLabel(tweaked, "Tweaked");
#if defined(__APPLE__)
  const char* about =
      ui_appkit_tweak(tweaked, spell_checking, NULL)
          ? "AppKit: continuous spell checking underlines words as you type."
          : "This port doesn't set it here.";
#elif defined(_WIN32)
  *winui =
      (PFN_mimiSetWinUiPropertyROP)ui_proc(tweaked, "mimiSetWinUiPropertyROP");
  const char* about = *winui && ui_winui_tweak(tweaked, header, winui)
                          ? "WinUI: Header draws a caption above the text box, "
                            "WinUI's own way to label it."
                          : "This port doesn't set it here.";
#elif defined(SHOWCASE_KDE)
  *qt =
      (PFN_mimiSetQtIntPropertyROP)ui_proc(tweaked, "mimiSetQtIntPropertyROP");
  const char* about =
      *qt && ui_qt_tweak(tweaked, wrap_anywhere, qt)
          ? "Qt Quick: wrapMode WrapAnywhere breaks lines anywhere, even "
            "inside a word, instead of between words."
          : "This port doesn't set it here.";
#else
  static const UiGtkInt monospace = {"gtk_text_view_set_monospace", 1};
  const char* about =
      ui_gtk_set_int(tweaked, &monospace)
          ? "GTK: monospace sets the text in the fixed-width font."
          : "This port doesn't set it here.";
#endif
  ui_caption(section, about);
}

typedef struct {
  Form form;
  Build build;
  Play play;
  /* The platform option's Qt setter. */
  PFN_mimiSetQtIntPropertyROP qt;
  /* Its WinUI setter. */
  PFN_mimiSetWinUiPropertyROP winui;
} State;

/* Stops the log's timer as the page goes, and frees the texts. */
static void gone(void* user, MimiNode node,
                 const MimiEventDataBaseHeader* event) {
  (void)node;
  (void)event;
  State* s = user;
  ui_timer_stop(&s->build.timer);
  free(s->form.subject);
  free(s->form.message);
  free(s->form.sent);
  free(s->build.text);
  free(s->build.saved_in);
  free(s->build.saved);
  free(s->play.text);
}

void page_text_area(Showcase* app, MimiNode parent) {
  State* s = ui_new(sizeof *s);
  s->build.window = showcase_window(app);
  MimiNode page = ui_page(parent, s, gone);
  feedback(&s->form, page);
  build_log(&s->build, page);
  playground(&s->play, page);
  platform_option(&s->qt, &s->winui, page);
}
