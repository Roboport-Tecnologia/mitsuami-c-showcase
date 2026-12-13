/* Document tabs, as mitsuami's examples/document_tabs.rs: a notepad with
   a tab for each open note, and one text area that shows the chosen note.
   The tabs have no pages.
   - Pick a tab: the area shows its note, which keeps what was typed.
   - Close a tab: a note with changes asks first, by marking its tab, and
     goes on the second close.
   - Drag a tab to another place: the notes' order follows.
   - The new-tab button opens an empty note, and chooses it.
   - "Tabs" picks where they show.
   - A raw platform setting: on Windows, "Chosen tab in the content's
     colour" merges theme resources into the TabView, giving the chosen tab
     and the strip Mica's solid colour (untested: only compiled). The tabs
     are made again to change it, as Rust makes them again.
   Notes and their text are as many and as long as you like. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#include <mitsuami/mitsuami_rop_winui_native.h>
#endif

#include "pages.h"

typedef struct {
  unsigned id;
  char* name;
  char* text;
  /* Changed since it was opened; asked to close once with changes. */
  MimiBool32 edited, asked;
} Note;

typedef struct {
  Note* notes;
  uint32_t count, capacity, current;
  unsigned next;
  MimiNode page, tabs, area, empty;
  MimiDocumentTabsStyle style;
#if defined(_WIN32)
  /* Looked up as the page is built: a tweak can make no mimi calls. */
  PFN_mimiMergeWinUiResourcesROP merge;
  /* The TabView merged into, so a tweak run again merges once. */
  void* merged;
  MimiNode about;
#endif
} State;

static char* copy(const char* text) {
  size_t size = strlen(text) + 1;
  char* out = malloc(size);
  if (!out) {
    fputs("showcase: out of memory\n", stderr);
    abort();
  }
  return memcpy(out, text, size);
}

static void add_note(State* s, unsigned id, const char* name,
                     const char* text) {
  if (s->count == s->capacity) {
    uint32_t capacity = s->capacity ? s->capacity * 2 : 8;
    Note* notes = realloc(s->notes, capacity * sizeof *notes);
    if (!notes) {
      fputs("showcase: out of memory\n", stderr);
      abort();
    }
    s->notes = notes;
    s->capacity = capacity;
  }
  Note* note = &s->notes[s->count++];
  memset(note, 0, sizeof *note);
  note->id = id;
  note->name = copy(name);
  note->text = copy(text);
}

static void free_note(Note* note) {
  free(note->name);
  free(note->text);
}

static void gone(void* user, MimiNode node,
                 const MimiEventDataBaseHeader* event) {
  (void)node;
  (void)event;
  State* s = user;
  for (uint32_t i = 0; i < s->count; i++) free_note(&s->notes[i]);
  free(s->notes);
}

/* Its tab's title: marked while it has changes, as editors mark them. */
static char* title(const Note* note) {
  const char* format = note->asked    ? "%s (close again to discard)"
                       : note->edited ? "\xE2\x80\xA2 %s"
                                      : "%s";
  int size = snprintf(NULL, 0, format, note->name);
  char* out = malloc((size_t)size + 1);
  if (!out) {
    fputs("showcase: out of memory\n", stderr);
    abort();
  }
  snprintf(out, (size_t)size + 1, format, note->name);
  return out;
}

static void show(State* s) {
  char** titles = s->count ? malloc(s->count * sizeof *titles) : NULL;
  if (s->count && !titles) {
    fputs("showcase: out of memory\n", stderr);
    abort();
  }
  for (uint32_t i = 0; i < s->count; i++) titles[i] = title(&s->notes[i]);
  mimiSetTabTitles(s->tabs, s->count, (const char* const*)titles);
  for (uint32_t i = 0; i < s->count; i++) free(titles[i]);
  free(titles);
  if (s->current >= s->count && s->count) s->current = s->count - 1;
  mimiSetSelected(s->tabs, s->count ? (int32_t)s->current : -1);
  mimiSetHidden(s->area, s->count == 0);
  mimiSetHidden(s->empty, s->count != 0);
  if (s->count) mimiSetValue(s->area, s->notes[s->current].text);
}

static void close_tab(State* s, uint32_t index) {
  if (index >= s->count) return;
  Note* note = &s->notes[index];
  if (note->edited && !note->asked) {
    note->asked = MIMI_TRUE;
  } else {
    free_note(note);
    memmove(note, note + 1, (s->count - index - 1) * sizeof(Note));
    s->count--;
    if (s->current > index) s->current--;
  }
}

static void move_tab(State* s, uint32_t from, uint32_t to) {
  if (from >= s->count || to >= s->count) return;
  unsigned current = s->notes[s->current].id;
  Note moved = s->notes[from];
  memmove(&s->notes[from], &s->notes[from + 1],
          (s->count - from - 1) * sizeof(Note));
  memmove(&s->notes[to + 1], &s->notes[to], (s->count - 1 - to) * sizeof(Note));
  s->notes[to] = moved;
  for (uint32_t i = 0; i < s->count; i++)
    if (s->notes[i].id == current) s->current = i;
}

static void tabs_event(void* user, MimiNode node,
                       const MimiEventDataBaseHeader* event) {
  (void)node;
  State* s = user;
  const MimiEventDataSelectionChanged* chosen =
      mimiEventAsSelectionChanged(event);
  const MimiEventDataTabCloseRequested* closed =
      mimiEventAsTabCloseRequested(event);
  const MimiEventDataTabMoved* moved = mimiEventAsTabMoved(event);
  if (chosen) {
    s->current = chosen->index;
  } else if (closed) {
    close_tab(s, closed->index);
  } else if (moved) {
    move_tab(s, moved->fromIndex, moved->toIndex);
  } else if (mimiEventAsNewTabRequested(event)) {
    char name[32];
    snprintf(name, sizeof name, "Untitled %u", s->next - 3);
    add_note(s, s->next++, name, "");
    s->current = s->count - 1;
  } else {
    return;
  }
  show(s);
}

static void typed(void* user, MimiNode node,
                  const MimiEventDataBaseHeader* event) {
  (void)node;
  State* s = user;
  const MimiEventDataTextChanged* changed = mimiEventAsTextChanged(event);
  if (!changed || s->current >= s->count) return;
  Note* note = &s->notes[s->current];
  if (strcmp(note->text, changed->text) == 0) return;
  free(note->text);
  note->text = copy(changed->text);
  MimiBool32 was = note->edited && !note->asked;
  note->edited = MIMI_TRUE;
  note->asked = MIMI_FALSE;
  if (!was) show(s);
}

#if defined(_WIN32)
/* The chosen tab's and the strip's theme resources in Mica's solid colour
   (an inactive window's background), light and dark, as Rust's
   tab_in_content_colour. The others keep theirs. */
#define SELECTED                                                   \
  "<StaticResource x:Key=\"TabViewItemHeaderBackgroundSelected\" " \
  "ResourceKey=\"SolidBackgroundFillColorBaseBrush\"/>"            \
  "<StaticResource x:Key=\"TabViewBackground\" "                   \
  "ResourceKey=\"SolidBackgroundFillColorBaseBrush\"/>"
static const char colours[] =
    "<ResourceDictionary "
    "xmlns=\"http://schemas.microsoft.com/winfx/2006/xaml/presentation\" "
    "xmlns:x=\"http://schemas.microsoft.com/winfx/2006/xaml\">"
    "<ResourceDictionary.ThemeDictionaries>"
    "<ResourceDictionary x:Key=\"Default\">" SELECTED
    "</ResourceDictionary>"
    "<ResourceDictionary x:Key=\"Light\">" SELECTED
    "</ResourceDictionary>"
    "</ResourceDictionary.ThemeDictionaries>"
    "</ResourceDictionary>";
#undef SELECTED

static void in_content_colour(MimiNode node, void* view, void* user) {
  (void)node;
  State* s = user;
  if (s->merged == view) return;
  ui_check(s->merge(view, colours), "tab colours");
  s->merged = view;
}
#endif

/* The tabs, first in the page: made again when their tweak changes, as
   tweaks apply as a node is made. */
static void make_tabs(State* s, MimiBool32 tweaked) {
  (void)tweaked;
  if (s->tabs != MIMI_NULL_HANDLE) mimiDestroyNode(s->tabs);
  s->tabs = mimiDocumentTabs(s->page, ui_on(tabs_event, s));
  mimiInsertChild(s->page, s->tabs, 0);
  mimiSetTabsClosable(s->tabs, MIMI_TRUE);
  mimiSetTabsReorderable(s->tabs, MIMI_TRUE);
  mimiSetNewTabButton(s->tabs, MIMI_TRUE);
  mimiSetDocumentTabsStyle(s->tabs, s->style);
#if defined(_WIN32)
  s->merged = NULL;
  if (tweaked) ui_winui_tweak(s->tabs, in_content_colour, s);
#endif
}

static void style_chosen(void* user, MimiNode node,
                         const MimiEventDataBaseHeader* event) {
  (void)node;
  State* s = user;
  const MimiEventDataSelectionChanged* chosen =
      mimiEventAsSelectionChanged(event);
  if (!chosen) return;
  s->style = (MimiDocumentTabsStyle)chosen->index;
  mimiSetDocumentTabsStyle(s->tabs, s->style);
}

#if defined(_WIN32)
static void tweak_toggled(void* user, MimiNode node,
                          const MimiEventDataBaseHeader* event) {
  (void)node;
  State* s = user;
  const MimiEventDataToggled* toggled = mimiEventAsToggled(event);
  if (!toggled) return;
  make_tabs(s, toggled->checked);
  show(s);
  mimiSetHidden(s->about, !toggled->checked);
}
#endif

void page_document_tabs(Showcase* app, MimiNode parent) {
  (void)app;
  static const char* const styles[] = {"The platform's place", "A strip",
                                       "The window's", "The title's row"};
  State* s = ui_new(sizeof *s);
  MimiNode page = s->page = ui_page(parent, s, gone);
  add_note(s, 1, "Groceries", "Milk\nEggs\nBread\n");
  add_note(s, 2, "Ideas", "A notepad with tabs.\n");
  add_note(s, 3, "Todo", "Write the docs.\n");
  s->next = 4;

  MimiLayoutInfo layout = {.type = MIMI_TYPE_LAYOUT_INFO,
                           .mask = MIMI_LAYOUT_GAP_BIT |
                                   MIMI_LAYOUT_PADDING_BIT |
                                   MIMI_LAYOUT_GROW_BIT,
                           .gap = UI_PT(0),
                           .padding = mimiEdgesAll(UI_PT(0)),
                           .grow = 1};
  mimiSetLayout(page, &layout);

  make_tabs(s, MIMI_FALSE);

  /* No gap after the tabs: where they're the window's, they take no room
     here. */
  MimiNode body = mimiColumn(page, .gap = UI_SP(MD), .grow = 1);
  s->area = mimiTextArea(body, .userData = ui_on(typed, s), .grow = 1);
  mimiSetA11yLabel(s->area, "Note");
  s->empty = mimiText(body, "No notes open: the new-tab button opens one.");
  show(s);

  MimiNode row = ui_row(body, MIMI_SPACING_MD);
  mimiText(row, "Tabs");
  MimiNode style = mimiSelect(row, ui_on(style_chosen, s));
  mimiSetLabel(style, "Tabs");
  mimiSetOptions(style, UI_LEN(styles), styles);
  mimiSetSelected(style, 0);
#if defined(_WIN32)
  s->merge = (PFN_mimiMergeWinUiResourcesROP)ui_proc(
      page, "mimiMergeWinUiResourcesROP");
  if (s->merge && ui_proc(page, "mimiSetWinUiTweakROP")) {
    static const char chosen[] = "Chosen tab in the content's colour";
    MimiNode option = ui_row(row, MIMI_SPACING_SM);
    mimiText(option, chosen);
    mimiSwitch(option, chosen, ui_on(tweak_toggled, s));
    s->about = ui_caption(body,
                          "WinUI: the chosen tab and the title bar in the "
                          "window's background, as Terminal's tab takes its "
                          "terminal's colour.");
    mimiSetHidden(s->about, MIMI_TRUE);
  }
#endif
}
