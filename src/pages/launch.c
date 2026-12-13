/* Opening files and links in other apps, as mitsuami's examples/launch.rs:
   - the page makes a text file, a web page, a file of a type no app opens,
     and a folder, in a folder of its own. Each Open button opens one in
     the app the platform picks for it, as a double-click in its file
     manager would;
   - the platform decides what happens when no app is set for a type;
     dismissing that is reported as cancelled;
   - Open Link opens the address in the app set for its scheme.
   Paths are the platform's: on Unix its bytes, on Windows UTF-8, made
   through the wide calls (a name with a lone surrogate, which WTF-8
   keeps, comes out replaced). */

#if !defined(_WIN32)
#define _POSIX_C_SOURCE 200809L
#include <sys/stat.h>
#else
#include <windows.h>
#endif

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pages.h"
#include "paths.h"

static const struct {
  const char *title, *name, *text;
} things[] = {
    {"Text file", "Notes.txt", "Opened from mitsuami.\n"},
    {"Web page", "Page.html",
     "<!doctype html><title>mitsuami</title><h1>Opened from mitsuami</h1>\n"},
    {"Unknown type", "Mystery.mitsuami-unknown", "No app opens this.\n"},
    {"Folder", "A folder", NULL},
};
#define THINGS UI_LEN(things)

typedef struct State State;

/* What an Open button opens: a thing's index, or THINGS for the link. */
typedef struct {
  State* state;
  size_t index;
} Open;

/* What's being opened, for its outcome: each request its own, as each
   Rust future captures its own name. The page keeps those still open, to
   free them if it goes first. */
typedef struct Opening Opening;
struct Opening {
  State* state;
  char* what;
  Opening *prev, *next;
};

struct State {
  Showcase* app;
  char* folder;
  char* paths[THINGS];
  char* link;
  Opening* openings;
  MimiNode page, status, open_link;
  Open opens[THINGS + 1];
};

static void* must(void* memory) {
  if (!memory) abort();
  return memory;
}

/* The things to open, made if they're missing. */
static void make_things(State* s) {
  s->folder = paths_example_folder("mitsuami launch example");
  /* The folder first, which makes the one they're in. */
  for (size_t i = 0; i < THINGS; i++) {
    s->paths[i] = paths_join(s->folder, things[i].name);
    if (!things[i].text) paths_make_folders(s->paths[i]);
  }
  for (size_t i = 0; i < THINGS; i++) {
    if (things[i].text && !paths_exists(s->paths[i])) {
      FILE* file = paths_open(s->paths[i], "w");
      if (file) {
        fputs(things[i].text, file);
        fclose(file);
      }
    }
  }
}

/* Unicode's White_Space, which Rust's trim() takes off. */
static bool white_space(uint32_t c) {
  return (c >= 0x09 && c <= 0x0D) || c == 0x20 || c == 0x85 || c == 0xA0 ||
         c == 0x1680 || (c >= 0x2000 && c <= 0x200A) || c == 0x2028 ||
         c == 0x2029 || c == 0x202F || c == 0x205F || c == 0x3000;
}

/* Whether `text` (UTF-8) is empty once trimmed. */
static bool blank(const char* text) {
  const unsigned char* at = (const unsigned char*)text;
  while (*at) {
    uint32_t c = *at;
    int more = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
    c &= more ? 0x3F >> more : 0x7F;
    at++;
    for (; more && (*at & 0xC0) == 0x80; more--) c = c << 6 | (*at++ & 0x3F);
    if (!white_space(c)) return false;
  }
  return true;
}

static void forget(Opening* o) {
  if (o->prev)
    o->prev->next = o->next;
  else
    o->state->openings = o->next;
  if (o->next) o->next->prev = o->prev;
  free(o->what);
  free(o);
}

/* The status a request's outcome gives, as Rust's outcome(). */
static void report(State* s, const char* what,
                   const MimiEventDataRequestFinished* finished) {
  switch (finished->outcome) {
    case MIMI_REQUEST_OUTCOME_COMPLETED:
      mimiSetTextf(s->status, MIMI_TEXT_PROPERTY_TEXT, "Opened %s.", what);
      break;
    case MIMI_REQUEST_OUTCOME_CANCELLED:
      mimiSetTextf(s->status, MIMI_TEXT_PROPERTY_TEXT, "%s: cancelled.", what);
      break;
    case MIMI_REQUEST_OUTCOME_UNAVAILABLE:
      mimiSetTextf(s->status, MIMI_TEXT_PROPERTY_TEXT, "No app opens %s.",
                   what);
      break;
    default:
      mimiSetTextf(s->status, MIMI_TEXT_PROPERTY_TEXT,
                   "%s couldn't be opened: %s", what,
                   finished->message ? finished->message : "");
  }
}

/* A request's answer, heard once. */
static void outcome(void* user, MimiNode node,
                    const MimiEventDataBaseHeader* event) {
  (void)node;
  Opening* o = user;
  const MimiEventDataRequestFinished* finished =
      mimiEventAsRequestFinished(event);
  if (finished) report(o->state, o->what, finished);
  forget(o);
}

static void open_thing(void* user, MimiNode node,
                       const MimiEventDataBaseHeader* event) {
  (void)node;
  const Open* a = user;
  State* s = a->state;
  if (!mimiEventAsClicked(event)) return;
  bool url = a->index == THINGS;
  Opening* o = must(calloc(1, sizeof *o));
  o->state = s;
  o->what = paths_copy(url ? s->link : things[a->index].name);
  o->next = s->openings;
  if (o->next) o->next->prev = o;
  s->openings = o;
  MimiLaunchInfo info = {
      .type = MIMI_TYPE_LAUNCH_INFO,
      .window = showcase_window(s->app),
      .userData = ui_request(s->page, outcome, o),
      .targetType = url ? MIMI_LAUNCH_TARGET_URL : MIMI_LAUNCH_TARGET_PATH,
      .target = url ? s->link : s->paths[a->index],
  };
  ui_check(mimiLaunch(ui_instance(s->page), &info, NULL), "launch");
}

static void link_changed(void* user, MimiNode node,
                         const MimiEventDataBaseHeader* event) {
  (void)node;
  State* s = user;
  const MimiEventDataTextChanged* changed = mimiEventAsTextChanged(event);
  if (!changed) return;
  free(s->link);
  s->link = paths_copy(changed->text);
  mimiSetEnabled(s->open_link, !blank(s->link));
}

/* What the page keeps goes with it, and the openings not answered. */
static void gone(void* user, MimiNode node,
                 const MimiEventDataBaseHeader* event) {
  (void)node;
  (void)event;
  State* s = user;
  while (s->openings) forget(s->openings);
  for (size_t i = 0; i < THINGS; i++) free(s->paths[i]);
  free(s->folder);
  free(s->link);
}

void page_launch(Showcase* app, MimiNode parent) {
  State* s = ui_new(sizeof *s);
  s->app = app;
  make_things(s);
  s->link = paths_copy("https://www.rust-lang.org");
  s->page = ui_page(parent, s, gone);
  MimiNode page = ui_column(s->page, MIMI_SPACING_MD);
  MimiNode where = mimiText(page, "");
  mimiSetTextf(where, MIMI_TEXT_PROPERTY_TEXT, "In %s", s->folder);
  mimiSetTextColor(where,
                   mimiColorSemantic(MIMI_SEMANTIC_COLOR_SECONDARY_LABEL));

  MimiNode rows = ui_column(mimiGroup(page, "Files"), MIMI_SPACING_SM);
  for (size_t i = 0; i < THINGS; i++) {
    s->opens[i] = (Open){s, i};
    MimiNode row = ui_row(rows, MIMI_SPACING_MD);
    mimiText(row, things[i].title, .grow = 1);
    MimiNode open = mimiButton(row, "Open", ui_on(open_thing, &s->opens[i]));
    mimiSetTextf(open, MIMI_TEXT_PROPERTY_A11Y_LABEL, "Open %s",
                 things[i].title);
  }

  MimiNode link_row = ui_row(mimiGroup(page, "Links"), MIMI_SPACING_SM);
  MimiNode address =
      mimiTextInput(link_row, .userData = ui_on(link_changed, s), .grow = 1);
  mimiSetA11yLabel(address, "Address");
  mimiSetValue(address, s->link);
  s->opens[THINGS] = (Open){s, THINGS};
  s->open_link =
      mimiButton(link_row, "Open Link", ui_on(open_thing, &s->opens[THINGS]));

  s->status = mimiText(page, "");
  mimiSetTestId(s->status, "status");
}
