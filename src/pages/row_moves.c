/* Moving rows, as mitsuami's examples/row_moves.rs:
   - Groups: repositories under groups. Drag a repository onto a group to
     put it in, onto another repository to put it in that one's group, or
     onto the empty part of the list to take it out of every group. The
     list takes drops onto rows only.
   - Playlist: songs that reorder. Drag one between two others, or to the
     empty part for the end. The list takes drops between rows only.
   - Select several songs and drag one to move them all.
   - Repositories in a group are indented as the platform indents a tree's
     levels.
   - Dragging isn't reachable from the keyboard or a screen reader, so Move
     Up and Move Down move the selected songs too.
   - Rows don't animate in on WinUI (MIMI_ROWS_CREATE_NO_ROW_ANIMATIONS_BIT,
     Rust's winui::without_item_animations), so a moved row just takes its
     place. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pages.h"

static const char* const group_names[] = {"Work", "Personal"};
static const char* const repo_names[] = {"mitsuami", "sourcegit", "2ksbox",
                                         "dotfiles"};
static const char* const song_names[] = {"Intro", "Blue Train", "So What",
                                         "Naima", "Take Five"};

#define GROUPS UI_LEN(group_names)
#define REPOS UI_LEN(repo_names)
#define SONGS UI_LEN(song_names)

/* A group's key is its place in group_names; a repository's, GROUPS past
   its place in repo_names. A song's, its place in song_names. */
#define REPO_KEY(r) ((MimiRowKey)(GROUPS + (r)))

typedef struct Repos Repos;

/* A repository's name in the list, while its row is there: its indent
   changes in place as it moves in or out of a group. */
typedef struct {
  Repos* repos;
  MimiNode text;
} Name;

struct Repos {
  /* Each repository's group: an index into group_names, or -1. */
  int group[REPOS];
  Name names[REPOS];
  MimiNode list, status;
};

typedef struct {
  /* The songs, in order. */
  MimiRowKey songs[SONGS];
  MimiNode list, up, down;
} Playlist;

/* What Move Up and Move Down are given. */
typedef struct {
  Playlist* playlist;
  bool down;
} Step;

typedef struct {
  Repos repos;
  Playlist playlist;
  Step up, down;
} State;

/* Each group and its repositories under it, then those in none. */
static void show_groups(Repos* r) {
  MimiRowKey rows[GROUPS + REPOS];
  uint32_t n = 0;
  for (size_t g = 0; g < GROUPS; g++) {
    rows[n++] = g;
    for (size_t i = 0; i < REPOS; i++)
      if (r->group[i] == (int)g) rows[n++] = REPO_KEY(i);
  }
  for (size_t i = 0; i < REPOS; i++)
    if (r->group[i] < 0) rows[n++] = REPO_KEY(i);
  ui_check(mimiSetRows(r->list, n, rows), "rows");
}

static MimiNode padded(MimiNode parent) {
  MimiLength x = UI_SP(MD), y = UI_SP(XS);
  return mimiRow(parent, .alignItems = MIMI_ALIGN_CENTER,
                 .padding = {.top = y, .end = x, .bottom = y, .start = x});
}

/* One level in, by the platform's own tree indentation, in a group. */
static MimiLength indent(const Repos* r, size_t i) {
  return r->group[i] >= 0 ? UI_SP(INDENT) : UI_PT(0);
}

static void name_event(void* user, MimiNode node,
                       const MimiEventDataBaseHeader* event) {
  Name* name = user;
  if (mimiEventAsNodeDestroyed(event) && name->text == node)
    name->text = MIMI_NULL_HANDLE;
}

static void group_row(MimiNode list, MimiNode parent, MimiRowKey key,
                      void* userData) {
  (void)list;
  Repos* r = ui_user(userData);
  if (key < GROUPS) {
    MimiNode text = mimiText(padded(parent), group_names[key]);
    mimiSetFontWeight(text, MIMI_FONT_WEIGHT_BOLD);
  } else if (key < GROUPS + REPOS) {
    /* A row stays while its key does, so its indent follows the data:
       groups_moved changes it on the name kept here. */
    size_t i = key - GROUPS;
    MimiLength none = UI_PT(0);
    r->names[i].text = mimiText(
        padded(parent), repo_names[i], ui_on(name_event, &r->names[i]),
        .margin = {
            .top = none, .end = none, .bottom = none, .start = indent(r, i)});
  }
}

/* Onto a group: into it; onto a repository: into its group; the empty
   part: out of every group. */
static void groups_moved(void* user, MimiNode node,
                         const MimiEventDataBaseHeader* event) {
  (void)node;
  Repos* r = user;
  const MimiEventDataRowsMoved* moved = mimiEventAsRowsMoved(event);
  if (!moved) return;
  int group = -1;
  if (moved->drop == MIMI_ROW_DROP_ONTO_ROW && moved->targetRow < GROUPS)
    group = (int)moved->targetRow;
  else if (moved->drop == MIMI_ROW_DROP_ONTO_ROW &&
           moved->targetRow < GROUPS + REPOS)
    group = r->group[moved->targetRow - GROUPS];
  char names[256] = "";
  for (uint32_t k = 0; k < moved->rowCount; k++) {
    MimiRowKey key = moved->rows[k];
    if (key < GROUPS || key >= GROUPS + REPOS) continue;
    r->group[key - GROUPS] = group;
    if (names[0]) strncat(names, ", ", sizeof names - strlen(names) - 1);
    strncat(names, repo_names[key - GROUPS], sizeof names - strlen(names) - 1);
  }
  mimiSetTextf(r->status, MIMI_TEXT_PROPERTY_TEXT, "Moved %s to %s", names,
               group >= 0 ? group_names[group] : "no group");
  show_groups(r);
  for (size_t i = 0; i < REPOS; i++) {
    if (!r->names[i].text) continue;
    MimiLength none = UI_PT(0);
    mimiSetMargin(
        r->names[i].text,
        (MimiEdges){
            .top = none, .end = none, .bottom = none, .start = indent(r, i)});
  }
}

static MimiNode column(MimiNode parent, const char* heading) {
  MimiNode column =
      mimiColumn(parent, .gap = UI_SP(SM), .grow = 1, .basis = UI_PT(0));
  ui_heading(column, heading);
  return column;
}

static void groups(Repos* r, MimiNode parent) {
  static const int in_group[REPOS] = {0, 0, 1, -1};
  memcpy(r->group, in_group, sizeof in_group);
  for (size_t i = 0; i < REPOS; i++) r->names[i] = (Name){r, MIMI_NULL_HANDLE};
  MimiNode col = column(parent, "Groups");
  /* Moved rows just take their new places: XAML's list view slid and
     faded every row in again after each move. */
  r->list = mimiList(col, ui_on(groups_moved, r),
                     .moveFlags = MIMI_ROW_MOVE_ONTO_ROWS_BIT,
                     .flags = MIMI_ROWS_CREATE_NO_ROW_ANIMATIONS_BIT,
                     .pfnBuildRow = group_row, .grow = 1);
  mimiSetListStyle(r->list, MIMI_LIST_STYLE_FRAMED);
  show_groups(r);
  r->status = mimiText(col, "Drag a repository onto a group.");
  mimiSetTextColor(r->status,
                   mimiColorSemantic(MIMI_SEMANTIC_COLOR_SECONDARY_LABEL));
}

/* The playlist's selected songs: `*count` of them, for the caller to
   free. */
static MimiRowKey* selection(const Playlist* p, uint32_t* count) {
  MimiRowKey* keys = mimiGetRowSelectionAlloc(p->list, count);
  if (!keys) abort();
  return keys;
}

static void show_songs(Playlist* p) {
  ui_check(mimiSetRows(p->list, SONGS, p->songs), "rows");
  uint32_t count = 0;
  free(selection(p, &count));
  mimiSetEnabled(p->up, count > 0);
  mimiSetEnabled(p->down, count > 0);
}

static void song_row(MimiNode list, MimiNode parent, MimiRowKey key,
                     void* userData) {
  (void)list;
  (void)userData;
  if (key < SONGS) mimiText(padded(parent), song_names[key]);
}

static bool contains(const MimiRowKey* keys, uint32_t count, MimiRowKey key) {
  for (uint32_t i = 0; i < count; i++)
    if (keys[i] == key) return true;
  return false;
}

/* The dragged songs, in the order they're shown, go before the one
   they're dropped before, or at the end. */
static void songs_moved(Playlist* p, const MimiEventDataRowsMoved* moved) {
  MimiRowKey rest[SONGS];
  size_t n = 0;
  for (size_t i = 0; i < SONGS; i++)
    if (!contains(moved->rows, moved->rowCount, p->songs[i]))
      rest[n++] = p->songs[i];
  size_t at = n;
  for (size_t i = 0; moved->drop != MIMI_ROW_DROP_AT_END && i < n; i++)
    if (rest[i] == moved->targetRow) at = i;
  size_t k = 0;
  for (size_t i = 0; i < at; i++) p->songs[k++] = rest[i];
  for (uint32_t i = 0; i < moved->rowCount && k < SONGS; i++)
    if (moved->rows[i] < SONGS) p->songs[k++] = moved->rows[i];
  for (size_t i = at; i < n && k < SONGS; i++) p->songs[k++] = rest[i];
}

static void playlist_event(void* user, MimiNode node,
                           const MimiEventDataBaseHeader* event) {
  (void)node;
  Playlist* p = user;
  const MimiEventDataRowsMoved* moved = mimiEventAsRowsMoved(event);
  if (moved)
    songs_moved(p, moved);
  else if (!mimiEventAsRowSelectionChanged(event))
    return;
  show_songs(p);
}

/* The keyboard's way: the selected songs one step up or down. */
static void step(void* user, MimiNode node,
                 const MimiEventDataBaseHeader* event) {
  (void)node;
  const Step* s = user;
  Playlist* p = s->playlist;
  if (!mimiEventAsClicked(event)) return;
  uint32_t count = 0;
  MimiRowKey* selected = selection(p, &count);
  for (size_t k = 0; k < SONGS; k++) {
    size_t i = s->down ? SONGS - 1 - k : k;
    if (!contains(selected, count, p->songs[i])) continue;
    size_t j = s->down ? i + 1 : i - 1;
    if (j < SONGS && !contains(selected, count, p->songs[j])) {
      MimiRowKey t = p->songs[i];
      p->songs[i] = p->songs[j];
      p->songs[j] = t;
    }
  }
  free(selected);
  show_songs(p);
}

static void songs(State* s, MimiNode parent) {
  Playlist* p = &s->playlist;
  for (size_t i = 0; i < SONGS; i++) p->songs[i] = i;
  s->up = (Step){p, false};
  s->down = (Step){p, true};
  MimiNode col = column(parent, "Playlist");
  p->list = mimiList(col, ui_on(playlist_event, p),
                     .moveFlags = MIMI_ROW_MOVE_BETWEEN_ROWS_BIT,
                     .flags = MIMI_ROWS_CREATE_NO_ROW_ANIMATIONS_BIT,
                     .pfnBuildRow = song_row, .grow = 1);
  mimiSetSelectionMode(p->list, MIMI_SELECTION_MODE_MULTIPLE);
  mimiSetListStyle(p->list, MIMI_LIST_STYLE_FRAMED);
  MimiNode buttons = ui_row(col, MIMI_SPACING_SM);
  p->up = mimiButton(buttons, "Move Up", ui_on(step, &s->up));
  p->down = mimiButton(buttons, "Move Down", ui_on(step, &s->down));
  show_songs(p);
}

void page_row_moves(Showcase* app, MimiNode parent) {
  (void)app;
  State* s = ui_new(sizeof *s);
  /* The page is a row: the two lists side by side, filling the window
     and growing with it. */
  MimiNode page = ui_page(parent, s, NULL);
  MimiLayoutInfo layout = {
      .type = MIMI_TYPE_LAYOUT_INFO,
      .mask = MIMI_LAYOUT_DIRECTION_BIT | MIMI_LAYOUT_ALIGN_ITEMS_BIT |
              MIMI_LAYOUT_GROW_BIT,
      .direction = MIMI_LAYOUT_DIRECTION_ROW,
      .alignItems = MIMI_ALIGN_STRETCH,
      .grow = 1,
  };
  ui_check(mimiSetLayout(page, &layout), "layout");
  groups(&s->repos, page);
  songs(s, page);
}
