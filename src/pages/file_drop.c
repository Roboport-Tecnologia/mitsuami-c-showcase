/* Dropping files, as mitsuami's examples/file_drop.rs. Drag files and
   folders from the file manager onto the page's groups.
   - "Disc images" takes .iso and .cue files and folders: while they're
     over it, its heading says so; other files are refused.
   - "Anything" takes any file, but no folders.
   - What was dropped is listed under them, newest first. Dragging isn't
     reachable from the keyboard or a screen reader, so "Add…" opens the
     platform's file dialog as the other way in: disc images first, and
     every file as a second filter, so one the types miss can still be
     chosen. It opens in the folder the last files came from.
   Paths are the platform's bytes, shown as they come (on Windows, WTF-8). */

#include <stdlib.h>

#include "pages.h"
#include "paths.h"

static const char* const titles[] = {"Disc images", "Anything"};
static const char* const disc_extensions[] = {"iso", "cue"};

typedef struct State State;

/* A drop zone, for its events. */
typedef struct {
  State* state;
  size_t index;
  MimiNode group;
} Zone;

struct State {
  Showcase* app;
  /* The list's lines are its nodes, after "Nothing yet". */
  MimiNode list, nothing;
  Zone zones[UI_LEN(titles)];
  /* Where the last files chosen were (NULL at first): the dialog opens
     there next. */
  char* last_folder;
};

/* A line, first in the list: newest first. The lines before it stay. */
static void add_line(State* s, const char* from, const char* path) {
  MimiNode line = mimiText(s->list, "");
  mimiSetTextf(line, MIMI_TEXT_PROPERTY_TEXT, "%s: %s", from, path);
  mimiSetMaxLines(line, 1);
  ui_check(mimiInsertChild(s->list, line, 1), "insert");
  mimiSetHidden(s->nothing, MIMI_TRUE);
}

static void zone_event(void* user, MimiNode node,
                       const MimiEventDataBaseHeader* event) {
  (void)node;
  const Zone* z = user;
  const MimiEventDataFileDropHoverChanged* hover =
      mimiEventAsFileDropHoverChanged(event);
  if (hover) {
    if (hover->hovering)
      mimiSetTextf(z->group, MIMI_TEXT_PROPERTY_TITLE, "%s: release to add",
                   titles[z->index]);
    else
      mimiSetTitle(z->group, titles[z->index]);
    return;
  }
  const MimiEventDataFilesDropped* dropped = mimiEventAsFilesDropped(event);
  if (!dropped) return;
  /* The last added is listed first, so the paths go in reverse to keep
     their order. */
  for (uint32_t i = dropped->pathCount; i-- > 0;)
    add_line(z->state, titles[z->index], dropped->paths[i]);
}

static void added(void* user, MimiNode node,
                  const MimiEventDataBaseHeader* event) {
  (void)node;
  State* s = user;
  const MimiEventDataFileDialogAnswered* answer =
      mimiEventAsFileDialogAnswered(event);
  if (!answer || answer->outcome != MIMI_REQUEST_OUTCOME_COMPLETED) return;
  if (answer->pathCount) {
    free(s->last_folder);
    s->last_folder = paths_parent(answer->paths[0]);
  }
  for (uint32_t i = answer->pathCount; i-- > 0;)
    add_line(s, "Added", answer->paths[i]);
}

static void add(void* user, MimiNode node,
                const MimiEventDataBaseHeader* event) {
  State* s = user;
  if (!mimiEventAsClicked(event)) return;
  const MimiFileFilter filters[] = {
      {.type = MIMI_TYPE_FILE_FILTER,
       .name = "Disc images",
       .extensionCount = UI_LEN(disc_extensions),
       .extensions = disc_extensions},
      /* No extensions: every file. */
      {.type = MIMI_TYPE_FILE_FILTER, .name = "All files"},
  };
  MimiOpenFileDialogInfo info = {
      .type = MIMI_TYPE_OPEN_FILE_DIALOG_INFO,
      .window = showcase_window(s->app),
      .userData = ui_request(node, added, s),
      .flags = MIMI_OPEN_FILE_DIALOG_MULTIPLE_BIT,
      .title = "Add disc images",
      .startFolder = s->last_folder,
      .filterCount = UI_LEN(filters),
      .filters = filters,
  };
  ui_check(mimiShowOpenFileDialog(ui_instance(node), &info, NULL), "open file");
}

static void zone(State* s, MimiNode parent, size_t index, const char* hint,
                 const MimiFileDropInfo* drop) {
  Zone* z = &s->zones[index];
  *z = (Zone){s, index, MIMI_NULL_HANDLE};
  z->group = mimiGroup(parent, titles[index], ui_on(zone_event, z), .grow = 1);
  ui_check(mimiSetFileDrop(z->group, drop), "file drop");
  MimiNode text = mimiText(z->group, hint);
  mimiSetTextColor(text,
                   mimiColorSemantic(MIMI_SEMANTIC_COLOR_SECONDARY_LABEL));
}

static void gone(void* user, MimiNode node,
                 const MimiEventDataBaseHeader* event) {
  (void)node;
  (void)event;
  State* s = user;
  free(s->last_folder);
}

void page_file_drop(Showcase* app, MimiNode parent) {
  State* s = ui_new(sizeof *s);
  s->app = app;
  /* The page fills the window, and the list what the rest leaves. */
  MimiNode outer = ui_page(parent, s, gone);
  mimiSetGrow(outer, 1);
  MimiNode page = mimiColumn(outer, .gap = UI_SP(LG), .grow = 1);
  /* The zones stretch to the same height. */
  MimiNode zones = mimiRow(page, .gap = UI_SP(LG));
  const MimiFileDropInfo discs = {
      .type = MIMI_TYPE_FILE_DROP_INFO,
      .flags = MIMI_FILE_DROP_FOLDERS_BIT,
      .extensionCount = UI_LEN(disc_extensions),
      .extensions = disc_extensions,
  };
  const MimiFileDropInfo any = {
      .type = MIMI_TYPE_FILE_DROP_INFO,
      .flags = MIMI_FILE_DROP_ANY_FILE_BIT,
  };
  zone(s, zones, 0, "Drop .iso, .cue files or folders here", &discs);
  zone(s, zones, 1, "Drop any file here", &any);

  MimiNode header = ui_row(page, MIMI_SPACING_MD);
  MimiNode heading = mimiText(header, "Dropped", .grow = 1);
  mimiSetTextStyle(heading, MIMI_TEXT_STYLE_HEADLINE);
  mimiButton(header, "Add\xE2\x80\xA6", ui_on(add, s));

  MimiNode body;
  mimiScrollView(page, .content = &body, .grow = 1);
  s->list = ui_column(body, MIMI_SPACING_XS);
  s->nothing = mimiText(s->list, "Nothing yet");
  mimiSetTextColor(s->nothing,
                   mimiColorSemantic(MIMI_SEMANTIC_COLOR_SECONDARY_LABEL));
}
