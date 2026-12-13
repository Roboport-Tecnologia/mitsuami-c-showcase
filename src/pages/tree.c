/* Tree, as mitsuami's examples/tree.rs:
   - the two styles: edge to edge, and framed. The platform draws the
     disclosures and indents the levels;
   - a playground: open and close folders, add a file to the selected
     folder, activate a row, open a remote folder whose files take a moment
     to read (the platform's spinner shows meanwhile), and drag rows onto a
     folder or between rows. The tree shows nothing moved until the app
     moves its data, as here;
   - "Select several rows" switches between selecting several rows and one
     at a time.
   The entries are kept flat, in tree order, each a path: a folder's
   contents follow it, so moving a folder moves that run of entries. Each
   has a key of its own, which stays as it moves, so open folders and the
   selection follow it. The page asks the tree which rows are open and
   selected when it needs them.
   Unlike Rust's, a folder dropped into one of its own folders stays where
   it is (Rust's loses it). */

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pages.h"

typedef struct {
  /* The playground's own are the page's, from `text`: freed with it. */
  char* path;
  bool folder;
  /* Its row's key. */
  MimiRowKey key;
} Entry;

static const struct {
  const char* path;
  bool folder;
} project[] = {
    {"src", true},
    {"src/main.rs", false},
    {"src/ui", true},
    {"src/ui/button.rs", false},
    {"src/ui/list.rs", false},
    {"src/ui/tree.rs", false},
    {"src/app.rs", false},
    {"docs", true},
    {"docs/guide.md", false},
    {"docs/faq.md", false},
    {"assets", true},
    {"Cargo.toml", false},
    {"README.md", false},
};

#define PROJECT UI_LEN(project)

/* Text made as printf makes it, the caller's to free. */
static char* text(const char* format, ...) {
  va_list args;
  va_start(args, format);
  int n = vsnprintf(NULL, 0, format, args);
  va_end(args);
  char* out = malloc((size_t)(n < 0 ? 0 : n) + 1);
  if (!out || n < 0) abort();
  va_start(args, format);
  vsnprintf(out, (size_t)n + 1, format, args);
  va_end(args);
  return out;
}

/* `items`, with room for `want` of `size` bytes where it has room for
   `*room`. */
static void* reserve(void* items, size_t* room, size_t want, size_t size) {
  if (want <= *room) return items;
  size_t grown = *room ? *room * 2 : 32;
  if (grown < want) grown = want;
  void* more = realloc(items, grown * size);
  if (!more) abort();
  *room = grown;
  return more;
}

static const char* name_of(const char* path) {
  const char* slash = strrchr(path, '/');
  return slash ? slash + 1 : path;
}

/* The folder a path is in, the caller's to free; empty at the top. */
static char* parent_of(const char* path) {
  const char* slash = strrchr(path, '/');
  int len = slash ? (int)(slash - path) : 0;
  return text("%.*s", len, path);
}

static bool inside(const char* path, const char* folder) {
  size_t n = strlen(folder);
  return strncmp(path, folder, n) == 0 && path[n] == '/';
}

static void entry_row(MimiNode parent, const char* path) {
  MimiNode row = mimiRow(parent, .alignItems = MIMI_ALIGN_CENTER,
                         .padding = mimiEdgesAll(UI_SP(XS)));
  mimiText(row, name_of(path));
}

/* Gives the tree its rows: those at the top, then each folder's, but for
   the folders in `unread`, whose children aren't known yet. */
static void set_nodes(MimiNode tree, const Entry* entries, size_t count,
                      const MimiRowKey* unread, size_t unread_count) {
  MimiTreeItem* items = malloc((count ? count : 1) * sizeof *items);
  if (!items) abort();
  for (size_t f = 0; f <= count; f++) {
    /* The top first, then each folder. */
    const char* folder = f == 0 ? "" : entries[f - 1].path;
    if (f > 0) {
      if (!entries[f - 1].folder) continue;
      bool known = true;
      for (size_t u = 0; u < unread_count; u++)
        known &= unread[u] != entries[f - 1].key;
      if (!known) continue;
    }
    uint32_t n = 0;
    for (size_t i = 0; i < count; i++) {
      char* parent = parent_of(entries[i].path);
      bool in = strcmp(parent, folder) == 0;
      free(parent);
      if (!in) continue;
      items[n++] = (MimiTreeItem){
          .type = MIMI_TYPE_TREE_ITEM,
          .key = entries[i].key,
          .flags = entries[i].folder ? MIMI_TREE_ITEM_OPENS_BIT : 0,
      };
    }
    if (f == 0)
      ui_check(mimiSetTreeRoots(tree, n, items), "tree roots");
    else
      ui_check(mimiSetTreeChildren(tree, entries[f - 1].key, n, items),
               "tree children");
  }
  free(items);
}

/* A project tree's key is its entry's place in `project`. */
static void project_row(MimiNode tree, MimiNode row, MimiRowKey key,
                        void* userData) {
  (void)tree;
  (void)userData;
  if (key < PROJECT) entry_row(row, project[key].path);
}

static void project_tree(MimiNode parent, MimiListStyle style) {
  MimiNode tree = mimiTree(parent, NULL, 0, .pfnBuildRow = project_row,
                           .height = UI_PT(180), .grow = 1);
  /* Nothing is bound to its selection, so it has none, as in Rust. */
  mimiSetSelectionMode(tree, MIMI_SELECTION_MODE_NONE);
  Entry entries[PROJECT];
  for (size_t i = 0; i < PROJECT; i++)
    entries[i] = (Entry){(char*)project[i].path, project[i].folder, i};
  set_nodes(tree, entries, PROJECT, NULL, 0);
  /* "src". */
  MimiRowKey open = 0;
  ui_check(mimiSetTreeExpanded(tree, 1, &open), "expanded");
  mimiSetListStyle(tree, style);
}

static void styled(MimiNode parent, const char* caption, MimiListStyle style) {
  MimiNode column = mimiColumn(parent, .gap = UI_SP(SM), .grow = 1);
  ui_caption(column, caption);
  project_tree(column, style);
}

static void gallery(MimiNode page) {
  MimiNode section = ui_section(page, "Styles");
  MimiNode row = mimiRow(section, .gap = UI_SP(LG));
  styled(row, "Plain", MIMI_LIST_STYLE_PLAIN);
  styled(row, "Framed", MIMI_LIST_STYLE_FRAMED);
}

/* The remote folders, and how long each takes to read, as a folder on a
   network share does: one quicker than the tree's spinner waits, which
   shows none, and one slow. Each with its files, once read. */
#define REMOTE_FILES 3
static const struct {
  unsigned millis;
  const char* paths[1 + REMOTE_FILES];
} remotes[] = {
    {300,
     {"fast remote", "fast remote/report 1.pdf", "fast remote/report 2.pdf",
      "fast remote/report 3.pdf"}},
    {3000,
     {"slow remote", "slow remote/report 1.pdf", "slow remote/report 2.pdf",
      "slow remote/report 3.pdf"}},
};

#define REMOTES UI_LEN(remotes)
/* A remote folder's key, and its files' after it; the playground's own
   entries' keys count from 1. */
#define REMOTE_KEY(r) (((MimiRowKey)1 << 32) + (MimiRowKey)(r) * 4)

typedef struct Page Page;

/* What a remote folder's read is given. */
typedef struct {
  Page* page;
  size_t r;
} Remote;

struct Page {
  Entry* entries;
  size_t count, room;
  /* Or NULL. */
  char* activated;
  unsigned next;
  MimiRowKey next_key;
  bool read[REMOTES], reading[REMOTES];
  Remote remote[REMOTES];
  MimiNode tree, add, caption;
};

static void gone(void* user, MimiNode node,
                 const MimiEventDataBaseHeader* event) {
  (void)node;
  (void)event;
  Page* p = user;
  for (size_t i = 0; i < p->count; i++) free(p->entries[i].path);
  free(p->entries);
  free(p->activated);
}

/* The remote folders first, with their files once read, into `out`, with
   room for every one. */
static size_t remote_entries(const Page* p, Entry* out) {
  size_t n = 0;
  for (size_t r = 0; r < REMOTES; r++)
    for (int f = 0; f <= (p->read[r] ? REMOTE_FILES : 0); f++)
      out[n++] = (Entry){(char*)remotes[r].paths[f], f == 0,
                         REMOTE_KEY(r) + (MimiRowKey)f};
  return n;
}

static bool remote(const char* path) {
  for (size_t r = 0; r < REMOTES; r++)
    if (strcmp(path, remotes[r].paths[0]) == 0 ||
        inside(path, remotes[r].paths[0]))
      return true;
  return false;
}

static ptrdiff_t index_of(const Page* p, const char* path) {
  for (size_t i = 0; i < p->count; i++)
    if (strcmp(p->entries[i].path, path) == 0) return (ptrdiff_t)i;
  return -1;
}

/* A row's path, by its key: an entry's, or a remote one's. It lasts till
   the entries next change. */
static const char* path_of(const Page* p, MimiRowKey key) {
  for (size_t i = 0; i < p->count; i++)
    if (p->entries[i].key == key) return p->entries[i].path;
  Entry remote[REMOTES * (1 + REMOTE_FILES)];
  size_t n = remote_entries(p, remote);
  for (size_t i = 0; i < n; i++)
    if (remote[i].key == key) return remote[i].path;
  return "";
}

/* Where the run of entries in the one at `i` ends. */
static size_t subtree_end(const Page* p, size_t i) {
  size_t end = i + 1;
  while (end < p->count && inside(p->entries[end].path, p->entries[i].path))
    end++;
  return end;
}

static bool is_folder(const Page* p, const char* path) {
  ptrdiff_t i = index_of(p, path);
  return i >= 0 && p->entries[i].folder;
}

/* The tree's selected rows: `*count` of them, for the caller to free. */
static MimiRowKey* selection(const Page* p, uint32_t* count) {
  MimiRowKey* keys = mimiGetRowSelectionAlloc(p->tree, count);
  if (!keys) abort();
  return keys;
}

/* The tree's open rows: `*count` of them, for the caller to free. */
static MimiRowKey* opened(const Page* p, uint32_t* count) {
  MimiRowKey* keys = mimiGetTreeExpandedAlloc(p->tree, count);
  if (!keys) abort();
  return keys;
}

/* The first selected row's path, or empty. */
static const char* selected_path(const Page* p) {
  uint32_t count = 0;
  MimiRowKey* selected = selection(p, &count);
  const char* path = count ? path_of(p, selected[0]) : "";
  free(selected);
  return path;
}

/* The tree's rows, as the entries are. */
static void show_rows(Page* p) {
  size_t total = REMOTES * (1 + REMOTE_FILES) + p->count;
  Entry* all = malloc(total * sizeof *all);
  if (!all) abort();
  size_t n = remote_entries(p, all);
  if (p->count) memcpy(&all[n], p->entries, p->count * sizeof(Entry));
  MimiRowKey unread[REMOTES];
  size_t unread_count = 0;
  for (size_t r = 0; r < REMOTES; r++)
    if (!p->read[r]) unread[unread_count++] = REMOTE_KEY(r);
  set_nodes(p->tree, all, n + p->count, unread, unread_count);
  free(all);
  for (size_t r = 0; r < REMOTES; r++)
    ui_check(mimiSetTreeRowLoading(p->tree, REMOTE_KEY(r), p->reading[r]),
             "loading");
}

/* What the buttons and the caption say of the tree. */
static void show_state(Page* p) {
  const char* selected = selected_path(p);
  uint32_t open = 0;
  free(opened(p, &open));
  mimiSetEnabled(p->add, selected[0] && is_folder(p, selected));
  mimiSetTextf(p->caption, MIMI_TEXT_PROPERTY_TEXT,
               "%u open; selected: %s; last activated: %s. Drag rows onto a "
               "folder, or between rows.",
               open, selected[0] ? selected : "nothing",
               p->activated ? p->activated : "none");
}

static void show(Page* p) {
  show_rows(p);
  show_state(p);
}

static void remote_read(void* user, MimiNode node,
                        const MimiEventDataBaseHeader* event) {
  (void)node;
  (void)event;
  const Remote* remote = user;
  Page* p = remote->page;
  p->reading[remote->r] = false;
  p->read[remote->r] = true;
  show(p);
}

/* A remote folder is read the first time it opens. */
static void read_opened(Page* p) {
  uint32_t count = 0;
  MimiRowKey* open = opened(p, &count);
  for (size_t r = 0; r < REMOTES; r++) {
    bool wanted = false;
    for (uint32_t i = 0; i < count; i++) wanted |= open[i] == REMOTE_KEY(r);
    if (wanted && !p->read[r] && !p->reading[r]) {
      p->reading[r] = true;
      ui_timer(p->tree, remotes[r].millis, false, remote_read, &p->remote[r]);
    }
  }
  free(open);
}

/* Opens one row more. */
static void open_row(Page* p, MimiRowKey key) {
  uint32_t count = 0;
  MimiRowKey* open = opened(p, &count);
  bool already = false;
  for (uint32_t i = 0; i < count; i++) already |= open[i] == key;
  if (!already) {
    MimiRowKey* more = realloc(open, (count + 1) * sizeof *more);
    if (!more) abort();
    open = more;
    open[count++] = key;
    ui_check(mimiSetTreeExpanded(p->tree, count, open), "expanded");
  }
  free(open);
}

/* A path after a move from `from` to `to`: the moved one's, or one in it.
   Frees the one it replaces. */
static void rename_path(char** path, const char* from, const char* to) {
  char* out;
  if (strcmp(*path, from) == 0)
    out = text("%s", to);
  else if (inside(*path, from))
    out = text("%s%s", to, *path + strlen(from));
  else
    return;
  free(*path);
  *path = out;
}

/* Moves the dragged entries where they were dropped: into a folder
   dropped onto (only folders take drops onto them), before a row, or at
   the end of the top rows. Their keys go with them, and with those the
   open folders and the selection. */
static void moved(Page* p, const MimiEventDataRowsMoved* moved) {
  bool at_end = moved->drop == MIMI_ROW_DROP_AT_END;
  const char* target = at_end ? "" : path_of(p, moved->targetRow);
  /* The remote folders aren't ours to change. */
  if (!at_end && remote(target)) return;
  uint32_t selected_count = 0, open_count = 0;
  MimiRowKey* selected = selection(p, &selected_count);
  MimiRowKey* open = opened(p, &open_count);
  char *parent, *before;
  if (moved->drop == MIMI_ROW_DROP_ONTO_ROW && is_folder(p, target)) {
    parent = text("%s", target);
    before = text("%s", "");
  } else if (!at_end) {
    parent = parent_of(target);
    before = text("%s", target);
  } else {
    parent = text("%s", "");
    before = text("%s", "");
  }

  Entry* block = malloc((p->count ? p->count : 1) * sizeof *block);
  if (!block) abort();
  size_t taken = 0;
  for (uint32_t k = 0; k < moved->rowCount; k++) {
    char* path = text("%s", path_of(p, moved->rows[k]));
    ptrdiff_t i = index_of(p, path);
    /* Not into itself, nor before itself. */
    if (remote(path) || strcmp(path, before) == 0 || i < 0 ||
        strcmp(path, parent) == 0 || inside(parent, path)) {
      free(path);
      continue;
    }
    size_t end = subtree_end(p, (size_t)i);
    char* to_path = parent[0] ? text("%s/%s", parent, name_of(path))
                              : text("%s", name_of(path));
    for (size_t j = (size_t)i; j < end; j++) {
      block[taken] = p->entries[j];
      rename_path(&block[taken++].path, path, to_path);
    }
    free(to_path);
    free(path);
    memmove(&p->entries[i], &p->entries[end], (p->count - end) * sizeof(Entry));
    p->count -= end - (size_t)i;
  }
  if (taken) {
    size_t at = p->count;
    ptrdiff_t b = before[0] ? index_of(p, before) : -1;
    ptrdiff_t f = parent[0] ? index_of(p, parent) : -1;
    if (b >= 0)
      at = (size_t)b;
    else if (f >= 0)
      at = subtree_end(p, (size_t)f);
    memmove(&p->entries[at + taken], &p->entries[at],
            (p->count - at) * sizeof(Entry));
    memcpy(&p->entries[at], block, taken * sizeof(Entry));
    p->count += taken;
  }
  free(block);
  free(parent);
  free(before);
  if (!taken) {
    free(selected);
    free(open);
    return;
  }
  show_rows(p);
  /* The moved rows keep their keys, and with them whether they're open
     and selected. */
  ui_check(mimiSetTreeExpanded(p->tree, open_count, open), "expanded");
  ui_check(mimiSetRowSelection(p->tree, selected_count, selected), "selection");
  free(selected);
  free(open);
  show_state(p);
}

static void tree_event(void* user, MimiNode node,
                       const MimiEventDataBaseHeader* event) {
  (void)node;
  Page* p = user;
  const MimiEventDataRowActivated* activated = mimiEventAsRowActivated(event);
  const MimiEventDataRowsMoved* rows_moved = mimiEventAsRowsMoved(event);
  if (activated) {
    char* path = text("%s", path_of(p, activated->row));
    free(p->activated);
    p->activated = path;
  } else if (mimiEventAsTreeRowExpandedChanged(event)) {
    read_opened(p);
  } else if (rows_moved) {
    moved(p, rows_moved);
    return;
  } else if (!mimiEventAsRowSelectionChanged(event)) {
    return;
  }
  show(p);
}

static void open_all(void* user, MimiNode node,
                     const MimiEventDataBaseHeader* event) {
  (void)node;
  Page* p = user;
  if (!mimiEventAsClicked(event)) return;
  MimiRowKey* open = malloc((REMOTES + p->count) * sizeof *open);
  if (!open) abort();
  uint32_t count = 0;
  for (size_t r = 0; r < REMOTES; r++) open[count++] = REMOTE_KEY(r);
  for (size_t i = 0; i < p->count; i++)
    if (p->entries[i].folder) open[count++] = p->entries[i].key;
  ui_check(mimiSetTreeExpanded(p->tree, count, open), "expanded");
  free(open);
  read_opened(p);
  show(p);
}

static void close_all(void* user, MimiNode node,
                      const MimiEventDataBaseHeader* event) {
  (void)node;
  Page* p = user;
  if (!mimiEventAsClicked(event)) return;
  ui_check(mimiSetTreeExpanded(p->tree, 0, NULL), "expanded");
  show(p);
}

static void add_file(void* user, MimiNode node,
                     const MimiEventDataBaseHeader* event) {
  (void)node;
  Page* p = user;
  if (!mimiEventAsClicked(event)) return;
  const char* selected = selected_path(p);
  ptrdiff_t folder = selected[0] ? index_of(p, selected) : -1;
  if (folder < 0) return;
  char* path = text("%s/new %u.txt", selected, p->next++);
  p->entries = reserve(p->entries, &p->room, p->count + 1, sizeof *p->entries);
  size_t at = subtree_end(p, (size_t)folder);
  memmove(&p->entries[at + 1], &p->entries[at],
          (p->count - at) * sizeof(Entry));
  p->entries[at] = (Entry){path, false, p->next_key++};
  p->count++;
  /* The folder opens to show it. */
  open_row(p, p->entries[folder].key);
  show(p);
}

static void several_toggled(void* user, MimiNode node,
                            const MimiEventDataBaseHeader* event) {
  (void)node;
  Page* p = user;
  const MimiEventDataToggled* toggled = mimiEventAsToggled(event);
  if (toggled)
    mimiSetSelectionMode(p->tree, toggled->checked
                                      ? MIMI_SELECTION_MODE_MULTIPLE
                                      : MIMI_SELECTION_MODE_SINGLE);
}

/* A playground row's key is its entry's, or a remote one's. */
static void playground_row(MimiNode tree, MimiNode row, MimiRowKey key,
                           void* userData) {
  (void)tree;
  const char* path = path_of(ui_user(userData), key);
  if (path[0]) entry_row(row, path);
}

static void playground(Page* p, MimiNode page) {
  p->entries = reserve(p->entries, &p->room, PROJECT, sizeof *p->entries);
  for (size_t i = 0; i < PROJECT; i++)
    p->entries[i] =
        (Entry){text("%s", project[i].path), project[i].folder, i + 1};
  p->count = PROJECT;
  p->next_key = PROJECT + 1;
  p->next = 1;
  for (size_t r = 0; r < REMOTES; r++) p->remote[r] = (Remote){p, r};

  MimiNode section = ui_section(page, "Try it");
  MimiNode buttons = ui_row(section, MIMI_SPACING_SM);
  mimiButton(buttons, "Open all", ui_on(open_all, p));
  mimiButton(buttons, "Close all", ui_on(close_all, p));
  p->add = mimiButton(buttons, "Add a file to the folder", ui_on(add_file, p));
  MimiNode several =
      mimiSwitch(buttons, "Select several rows", ui_on(several_toggled, p));
  mimiSetChecked(several, MIMI_TRUE);

  p->tree =
      mimiTree(section, ui_on(tree_event, p),
               MIMI_ROW_MOVE_ONTO_ROWS_BIT | MIMI_ROW_MOVE_BETWEEN_ROWS_BIT,
               .pfnBuildRow = playground_row, .height = UI_PT(220));
  mimiSetSelectionMode(p->tree, MIMI_SELECTION_MODE_MULTIPLE);
  mimiSetListStyle(p->tree, MIMI_LIST_STYLE_FRAMED);
  p->caption = ui_caption(section, "");
  show(p);
}

void page_tree(Showcase* app, MimiNode parent) {
  (void)app;
  Page* p = ui_new(sizeof *p);
  MimiNode page = ui_page(parent, p, gone);
  gallery(page);
  playground(p, page);
}
