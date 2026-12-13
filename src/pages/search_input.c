/* Search input, as mitsuami's examples/search_input.rs:
   - a list of fruit, filtered as the platform asks for searches;
   - suggestions: fruit starting with what's typed, in a list under the
     field, each with its colour on a second line;
   - Open Quickly, as Xcode's: the field takes the arrows and Return before
     its own editing, to move through the fruit listed beside it;
   - a playground: what's typed next to what was searched for, with
     switches to search only on Return and to turn the field off.
   - a raw platform setting, on the native field: GTK's search delay, AppKit's
     search on every keystroke, Kirigami's delaySearch, WinUI's Header
     (untested: only compiled). */

#include <ctype.h>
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

static const char* const fruit[] = {"Apple",  "Apricot", "Banana", "Blackberry",
                                    "Cherry", "Grape",   "Lemon",  "Mango",
                                    "Orange", "Peach",   "Pear",   "Plum"};
#define FRUIT UI_LEN(fruit)

/* Text of any length, kept in the page's state: freed with it. */
static void keep(char** kept, const char* text) {
  size_t size = strlen(text) + 1;
  char* grown = realloc(*kept, size);
  if (!grown) abort();
  memcpy(grown, text, size);
  *kept = grown;
}

/* Whether `haystack`, a fruit, holds `needle` (or starts with it), case
   aside, as the Rust page's to_lowercase() and contains(). The fruit are
   ASCII, so a letter of the needle past ASCII matches only if its
   lowercase is ASCII: in all of Unicode that's only the Kelvin sign, K
   (U+212A), whose lowercase is k. Every other one, whatever its case,
   matches no fruit, here as in Rust. */
static bool contains(const char* haystack, const char* needle, bool at_start) {
  static const char kelvin[] = "\xE2\x84\xAA";
  /* The needle in lowercase, at most as long. */
  char* folded = malloc(strlen(needle) + 1);
  if (!folded) abort();
  size_t n = 0;
  for (const char* c = needle; *c;) {
    if (strncmp(c, kelvin, 3) == 0) {
      folded[n++] = 'k';
      c += 3;
    } else {
      folded[n++] = (char)tolower((unsigned char)*c++);
    }
  }
  folded[n] = '\0';
  size_t h = strlen(haystack);
  bool found = false;
  for (size_t at = 0; !found && at + n <= h; at++) {
    size_t i = 0;
    while (i < n && tolower((unsigned char)haystack[at + i]) == folded[i]) i++;
    found = i == n;
    if (at_start) break;
  }
  free(folded);
  return found;
}

static MimiNode search_field(MimiNode parent, const char* label,
                             const char* placeholder, void* on) {
  MimiNode node = mimiSearchInput(parent, .userData = on);
  mimiSetA11yLabel(node, label);
  if (placeholder) mimiSetPlaceholder(node, placeholder);
  return node;
}

static void show_found(MimiNode found_text, const char* query) {
  char found[512] = "";
  for (size_t i = 0; i < FRUIT; i++) {
    if (!contains(fruit[i], query, false)) continue;
    if (found[0]) strncat(found, ", ", sizeof found - strlen(found) - 1);
    strncat(found, fruit[i], sizeof found - strlen(found) - 1);
  }
  mimiSetText(found_text, found[0] ? found : "No fruit matches");
}

static void find(void* user, MimiNode node,
                 const MimiEventDataBaseHeader* event) {
  (void)node;
  MimiNode* found_text = user;
  const MimiEventDataSearched* searched = mimiEventAsSearched(event);
  if (searched) show_found(*found_text, searched->text);
}

static void find_fruit(MimiNode page, MimiNode* found_text) {
  MimiNode section = ui_section(page, "Find a fruit");
  search_field(section, "Fruit", "Search fruit", ui_on(find, found_text));
  *found_text = mimiText(section, "");
  show_found(*found_text, "");
}

static const char* colour(const char* name) {
  static const char* const colours[][2] = {
      {"Banana", "Yellow"},     {"Lemon", "Yellow"},   {"Mango", "Yellow"},
      {"Orange", "Orange"},     {"Apricot", "Orange"}, {"Peach", "Orange"},
      {"Blackberry", "Purple"}, {"Grape", "Purple"},   {"Plum", "Purple"},
      {"Pear", "Green"},
  };
  for (size_t i = 0; i < UI_LEN(colours); i++)
    if (strcmp(colours[i][0], name) == 0) return colours[i][1];
  return "Red";
}

typedef struct {
  MimiNode field, picked;
  const char* shown[FRUIT];
  size_t count;
} Suggest;

/* The fruit starting with `text`, under the field. */
static void suggest(Suggest* s, const char* text) {
  const char* details[FRUIT];
  s->count = 0;
  for (size_t i = 0; i < FRUIT && text[0]; i++) {
    if (!contains(fruit[i], text, true)) continue;
    s->shown[s->count] = fruit[i];
    details[s->count] = colour(fruit[i]);
    s->count++;
  }
  ui_check(mimiSetSuggestions(s->field, (uint32_t)s->count, s->shown, details),
           "suggestions");
}

static void suggest_event(void* user, MimiNode node,
                          const MimiEventDataBaseHeader* event) {
  (void)node;
  Suggest* s = user;
  const MimiEventDataSuggestionChosen* chosen =
      mimiEventAsSuggestionChosen(event);
  if (chosen && chosen->index < s->count) {
    const char* name = s->shown[chosen->index];
    mimiSetTextf(s->picked, MIMI_TEXT_PROPERTY_TEXT, "Picked %s.", name);
    /* The app sets the text, which says nothing of it: the list follows
       it here, to just that fruit. */
    mimiSetValue(s->field, name);
    suggest(s, name);
    return;
  }
  const MimiEventDataTextChanged* changed = mimiEventAsTextChanged(event);
  if (changed) suggest(s, changed->text);
}

static void suggest_fruit(Suggest* s, MimiNode page) {
  MimiNode section = ui_section(page, "Suggestions");
  s->field =
      mimiSearchInput(section, .userData = ui_on(suggest_event, s),
                      .width = UI_PT(280), .alignSelf = MIMI_ALIGN_START);
  mimiSetA11yLabel(s->field, "Suggested fruit");
  mimiSetPlaceholder(s->field, "Type a, b, p\xE2\x80\xA6");
  s->picked = mimiText(section, "Nothing picked yet.");
}

typedef struct {
  char* typed;
  size_t marked;
  MimiNode names[FRUIT], opened;
} Quick;

/* The fruit matching what's typed, in order; the marked one is bold. */
static size_t show_quick(Quick* q, const char** matches) {
  size_t count = 0;
  for (size_t i = 0; i < FRUIT; i++) {
    bool match = contains(fruit[i], q->typed, false);
    mimiSetHidden(q->names[i], !match);
    mimiSetFontWeight(q->names[i], match && count == q->marked
                                       ? MIMI_FONT_WEIGHT_BOLD
                                       : MIMI_FONT_WEIGHT_REGULAR);
    if (match) matches[count++] = fruit[i];
  }
  return count;
}

/* The keys the field takes, by their index in it. */
enum { KEY_DOWN, KEY_UP, KEY_RETURN };

static void quick_event(void* user, MimiNode node,
                        const MimiEventDataBaseHeader* event) {
  (void)node;
  Quick* q = user;
  const MimiEventDataTextChanged* changed = mimiEventAsTextChanged(event);
  const MimiEventDataKeyPressed* key = mimiEventAsKeyPressed(event);
  if (!changed && !key) return;
  const char* matches[FRUIT];
  size_t count = show_quick(q, matches);
  if (changed) {
    /* Typing starts the marking over at the first match. */
    keep(&q->typed, changed->text);
    q->marked = 0;
  } else if (key->index == KEY_DOWN) {
    if (q->marked + 1 < count) q->marked++;
  } else if (key->index == KEY_UP) {
    if (q->marked > 0) q->marked--;
  } else if (key->index == KEY_RETURN) {
    if (q->marked < count)
      mimiSetTextf(q->opened, MIMI_TEXT_PROPERTY_TEXT, "Opened %s.",
                   matches[q->marked]);
    return;
  } else {
    return;
  }
  show_quick(q, matches);
}

static void open_quickly(Quick* q, MimiNode page) {
  static const MimiShortcut keys[] = {
      [KEY_DOWN] = {.key = MIMI_KEY_DOWN},
      [KEY_UP] = {.key = MIMI_KEY_UP},
      [KEY_RETURN] = {.key = MIMI_KEY_ENTER},
  };
  keep(&q->typed, "");
  MimiNode section = ui_section(page, "Open Quickly");
  MimiNode row =
      mimiRow(section, .gap = UI_SP(XL), .alignItems = MIMI_ALIGN_START);
  MimiNode field = mimiSearchInput(row, .userData = ui_on(quick_event, q),
                                   .width = UI_PT(280));
  mimiSetA11yLabel(field, "Open Quickly");
  mimiSetPlaceholder(field, "Open Quickly");
  ui_check(mimiSetKeys(field, UI_LEN(keys), keys), "keys");
  MimiNode list = ui_column(row, MIMI_SPACING_XS);
  for (size_t i = 0; i < FRUIT; i++) q->names[i] = mimiText(list, fruit[i]);
  const char* matches[FRUIT];
  show_quick(q, matches);
  q->opened = mimiText(section, "Nothing opened yet.");
}

typedef struct {
  /* What's typed, and what was last searched for (NULL until then). */
  char *typed, *searched;
  unsigned searches;
  MimiNode field, caption;
} Play;

static void show_play(Play* p) {
  if (p->searched)
    mimiSetTextf(p->caption, MIMI_TEXT_PROPERTY_TEXT,
                 "Typed \"%s\"; searched for \"%s\" (%u searches)", p->typed,
                 p->searched, p->searches);
  else
    mimiSetTextf(p->caption, MIMI_TEXT_PROPERTY_TEXT,
                 "Typed \"%s\"; no search yet", p->typed);
}

static void play_event(void* user, MimiNode node,
                       const MimiEventDataBaseHeader* event) {
  (void)node;
  Play* p = user;
  const MimiEventDataTextChanged* changed = mimiEventAsTextChanged(event);
  const MimiEventDataSearched* searched = mimiEventAsSearched(event);
  if (changed) {
    keep(&p->typed, changed->text);
  } else if (searched) {
    keep(&p->searched, searched->text);
    p->searches++;
  } else {
    return;
  }
  show_play(p);
}

static void on_return_toggled(void* user, MimiNode node,
                              const MimiEventDataBaseHeader* event) {
  (void)node;
  Play* p = user;
  const MimiEventDataToggled* toggled = mimiEventAsToggled(event);
  if (toggled) mimiSetSearchOnReturn(p->field, toggled->checked);
}

static void enabled_toggled(void* user, MimiNode node,
                            const MimiEventDataBaseHeader* event) {
  (void)node;
  Play* p = user;
  const MimiEventDataToggled* toggled = mimiEventAsToggled(event);
  if (toggled) mimiSetEnabled(p->field, toggled->checked);
}

static void playground(Play* p, MimiNode page) {
  keep(&p->typed, "");
  MimiNode section = ui_section(page, "Try it");
  MimiNode form = ui_form(section);
  mimiText(form, "Search");
  p->field = search_field(form, "Playground", NULL, ui_on(play_event, p));
  mimiText(form, "Search on Return");
  mimiSwitch(form, "Search on Return", ui_on(on_return_toggled, p));
  mimiText(form, "Enabled");
  MimiNode enabled = mimiSwitch(form, "Enabled", ui_on(enabled_toggled, p));
  mimiSetChecked(enabled, MIMI_TRUE);
  p->caption = ui_caption(section, "");
  show_play(p);
}

typedef struct {
  unsigned plain, tweaked;
  MimiNode caption;
} Delay;

/* What a field counts its searches in. */
typedef struct {
  Delay* delay;
  unsigned* count;
} Counter;

static void show_searches(Delay* d) {
  mimiSetTextf(d->caption, MIMI_TEXT_PROPERTY_TEXT,
               "Searches: %u plain, %u tweaked", d->plain, d->tweaked);
}

static void counted(void* user, MimiNode node,
                    const MimiEventDataBaseHeader* event) {
  (void)node;
  const Counter* c = user;
  if (!mimiEventAsSearched(event)) return;
  (*c->count)++;
  show_searches(c->delay);
}

/* The platform's own setting for a field, past what mitsuami's props say.
   It runs again when they change: setting the same again changes
   nothing. */
#if defined(__APPLE__)
static void immediately(MimiNode node, void* field, void* user) {
  (void)node;
  (void)user;
  ((void (*)(void*, SEL, BOOL))objc_msgSend)(
      field, sel_registerName("setSendsSearchStringImmediately:"), YES);
}
#endif

#if defined(SHOWCASE_KDE)
/* `set` is the extension's setter, looked up when the page is built: a
   tweak makes no mimi calls. */
static void delayed(MimiNode node, void* item, void* user) {
  (void)node;
  const PFN_mimiSetQtBoolPropertyROP* set = user;
  ui_check((*set)(item, "delaySearch", MIMI_TRUE), "delaySearch");
}
#elif defined(_WIN32)
/* `set` is the extension's setter, looked up when the page is built: a
   tweak makes no mimi calls. */
static void header(MimiNode node, void* element, void* user) {
  (void)node;
  const PFN_mimiSetWinUiPropertyROP* set = user;
  ui_check((*set)(element, "Header", "Find in mail"), "Header");
}
#endif

static void platform_option(Delay* d, Counter* plain_counter,
                            Counter* tweaked_counter,
                            PFN_mimiSetQtBoolPropertyROP* qt,
                            PFN_mimiSetWinUiPropertyROP* winui, MimiNode page) {
  (void)qt;
  (void)winui;
  *plain_counter = (Counter){d, &d->plain};
  *tweaked_counter = (Counter){d, &d->tweaked};
  MimiNode section = ui_section(page, "A platform option");
  search_field(section, "Plain", "Plain", ui_on(counted, plain_counter));
  MimiNode tweaked = search_field(section, "Tweaked", "Tweaked",
                                  ui_on(counted, tweaked_counter));
#if defined(__APPLE__)
  const char* about =
      ui_appkit_tweak(tweaked, immediately, NULL)
          ? "AppKit: sendsSearchStringImmediately searches on every "
            "keystroke, without waiting for a pause."
          : "This port doesn't set it here.";
#elif defined(_WIN32)
  *winui =
      (PFN_mimiSetWinUiPropertyROP)ui_proc(tweaked, "mimiSetWinUiPropertyROP");
  const char* about = *winui && ui_winui_tweak(tweaked, header, winui)
                          ? "WinUI: Header draws a caption above the search "
                            "box, WinUI's own way to label it."
                          : "This port doesn't set it here.";
#elif defined(SHOWCASE_KDE)
  *qt = (PFN_mimiSetQtBoolPropertyROP)ui_proc(tweaked,
                                              "mimiSetQtBoolPropertyROP");
  const char* about =
      *qt && ui_qt_tweak(tweaked, delayed, qt)
          ? "Kirigami: delaySearch waits 2 seconds after typing stops before "
            "it searches, for slow searches."
          : "This port doesn't set it here.";
#else
  static const UiGtkInt delay = {"gtk_search_entry_set_search_delay", 1000};
  const char* about = ui_gtk_set_int(tweaked, &delay)
                          ? "GTK: search-delay waits a second after typing "
                            "stops before it searches, not 150 ms."
                          : "This port doesn't set it here.";
#endif
  d->caption = ui_caption(section, "");
  show_searches(d);
  ui_caption(section, about);
}

typedef struct {
  MimiNode found_text;
  Suggest suggest;
  Quick quick;
  Play play;
  Delay delay;
  Counter plain_counter, tweaked_counter;
  /* The platform option's Qt setter. */
  PFN_mimiSetQtBoolPropertyROP qt;
  /* Its WinUI setter. */
  PFN_mimiSetWinUiPropertyROP winui;
} State;

/* Frees what was typed. */
static void gone(void* user, MimiNode node,
                 const MimiEventDataBaseHeader* event) {
  (void)node;
  (void)event;
  State* s = user;
  free(s->quick.typed);
  free(s->play.typed);
  free(s->play.searched);
}

void page_search_input(Showcase* app, MimiNode parent) {
  (void)app;
  State* s = ui_new(sizeof *s);
  MimiNode page = ui_page(parent, s, gone);
  find_fruit(page, &s->found_text);
  suggest_fruit(&s->suggest, page);
  open_quickly(&s->quick, page);
  playground(&s->play, page);
  platform_option(&s->delay, &s->plain_counter, &s->tweaked_counter, &s->qt,
                  &s->winui, page);
}
