/* Moving files to the trash, as mitsuami's examples/trash.rs:
   - the page makes a few files and a folder in a folder of its own
     (`mitsuami trash example`, in the user's cache folder on Linux, the
     temporary folder elsewhere) and lists them. Select some and press
     Move to Trash: they go to the platform's trash, as its file manager's
     would. Refresh lists what's there again; Make Files puts back any
     that are missing;
   - where the disk has no trash, the app asks whether to delete them right
     away, as Finder and Files do.
   Paths are the platform's: on Unix its bytes, on Windows UTF-8, read and
   deleted through the wide calls (a name with a lone surrogate, which
   WTF-8 keeps, comes out replaced). */

#if !defined(_WIN32)
#define _XOPEN_SOURCE 700
#include <dirent.h>
#include <errno.h>
#include <ftw.h>
#include <sys/stat.h>
#include <unistd.h>
#else
#include <windows.h>
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pages.h"
#include "paths.h"

/* What one request moves, kept until it's answered: a second Move to
   Trash before the first is answered has its own. */
typedef struct Moving {
  struct State* state;
  char** paths;
  size_t count;
  struct Moving* next;
} Moving;

typedef struct State {
  Showcase* app;
  char* folder;
  /* What's in the folder, by name. */
  char** names;
  size_t count, capacity;
  /* The requests not answered yet, freed with the page if it goes
     first. */
  Moving* moving;
  MimiNode page, list, trash, status;
} State;

static void* must(void* memory) {
  if (!memory) abort();
  return memory;
}

/* Puts back the files and the folder the page starts with. */
static void make_files(State* s) {
  static const char* const names[] = {"Notes.txt", "Shopping list.txt",
                                      "Draft.md"};
  for (size_t i = 0; i < UI_LEN(names); i++) {
    char* path = paths_join(s->folder, names[i]);
    if (!paths_exists(path)) {
      paths_make_folders(s->folder);
      FILE* file = paths_open(path, "w");
      if (file) {
        fprintf(file, "This is %s.\n", names[i]);
        fclose(file);
      }
    }
    free(path);
  }
  char* photos = paths_join(s->folder, "Old photos");
  paths_make_folders(photos);
  free(photos);
}

static int by_name(const void* a, const void* b) {
  return strcmp(*(char* const*)a, *(char* const*)b);
}

/* A row's key: its name's (FNV-1a) hash, so a file keeps its row, and
   stays selected, as others come and go. */
static MimiRowKey key_of(const char* name) {
  uint64_t hash = 0xcbf29ce484222325u;
  for (const unsigned char* c = (const unsigned char*)name; *c; c++)
    hash = (hash ^ *c) * 0x100000001b3u;
  return hash;
}

static const char* name_of(const State* s, MimiRowKey key) {
  for (size_t i = 0; i < s->count; i++)
    if (key_of(s->names[i]) == key) return s->names[i];
  return NULL;
}

/* The names the list has selected, in a malloc'd array; how many in
   `count`. */
static const char** selected_names(const State* s, size_t* count) {
  uint32_t rows = 0;
  MimiRowKey* keys = must(mimiGetRowSelectionAlloc(s->list, &rows));
  const char** names = must(malloc((rows ? rows : 1) * sizeof *names));
  *count = 0;
  for (uint32_t i = 0; i < rows; i++) {
    const char* name = name_of(s, keys[i]);
    if (name) names[(*count)++] = name;
  }
  free(keys);
  return names;
}

static void show_selection(State* s) {
  size_t count;
  free(selected_names(s, &count));
  mimiSetEnabled(s->trash, count > 0);
}

static void clear_names(State* s) {
  for (size_t i = 0; i < s->count; i++) free(s->names[i]);
  s->count = 0;
}

static void add_name(State* s, char* name) {
  if (s->count == s->capacity) {
    s->capacity = s->capacity ? s->capacity * 2 : 16;
    s->names = must(realloc(s->names, s->capacity * sizeof *s->names));
  }
  s->names[s->count++] = name;
}

/* What's in the folder, by name. */
static void refresh(State* s) {
  clear_names(s);
#if defined(_WIN32)
  char* pattern_utf8 = paths_join(s->folder, "*");
  wchar_t* pattern = paths_wide(pattern_utf8);
  free(pattern_utf8);
  WIN32_FIND_DATAW found;
  HANDLE find = FindFirstFileW(pattern, &found);
  free(pattern);
  if (find != INVALID_HANDLE_VALUE) {
    do {
      if (wcscmp(found.cFileName, L".") && wcscmp(found.cFileName, L".."))
        add_name(s, paths_narrow(found.cFileName));
    } while (FindNextFileW(find, &found));
    FindClose(find);
  }
#else
  DIR* dir = opendir(s->folder);
  if (dir) {
    for (struct dirent* e = readdir(dir); e; e = readdir(dir))
      if (strcmp(e->d_name, ".") && strcmp(e->d_name, ".."))
        add_name(s, paths_copy(e->d_name));
    closedir(dir);
  }
#endif
  qsort(s->names, s->count, sizeof *s->names, by_name);
  MimiRowKey* keys = must(malloc((s->count ? s->count : 1) * sizeof *keys));
  for (size_t i = 0; i < s->count; i++) keys[i] = key_of(s->names[i]);
  ui_check(mimiSetRows(s->list, (uint32_t)s->count, keys), "rows");
  free(keys);
  show_selection(s);
}

static void items(size_t count, char* out, size_t size) {
  if (count == 1)
    snprintf(out, size, "1 item");
  else
    snprintf(out, size, "%zu items", count);
}

static void free_moving(Moving* m) {
  for (size_t i = 0; i < m->count; i++) free(m->paths[i]);
  free(m->paths);
  free(m);
}

/* A request answered: it's let go. */
static void done_moving(Moving* m) {
  for (Moving** at = &m->state->moving; *at; at = &(*at)->next)
    if (*at == m) {
      *at = m->next;
      break;
    }
  free_moving(m);
}

#if defined(_WIN32)
/* Deletes `path` and, if it's a folder, what's in it (not what a link in
   it leads to). The error, or 0. */
static DWORD delete_wide(const wchar_t* path) {
  DWORD attributes = GetFileAttributesW(path);
  if (attributes == INVALID_FILE_ATTRIBUTES) return GetLastError();
  if (!(attributes & FILE_ATTRIBUTE_DIRECTORY))
    return DeleteFileW(path) ? 0 : GetLastError();
  if (!(attributes & FILE_ATTRIBUTE_REPARSE_POINT)) {
    size_t n = wcslen(path);
    wchar_t* pattern = must(malloc((n + 3) * sizeof *pattern));
    memcpy(pattern, path, n * sizeof *pattern);
    memcpy(pattern + n, L"\\*", 3 * sizeof *pattern);
    WIN32_FIND_DATAW found;
    HANDLE find = FindFirstFileW(pattern, &found);
    free(pattern);
    if (find == INVALID_HANDLE_VALUE) return GetLastError();
    DWORD error = 0;
    do {
      if (!wcscmp(found.cFileName, L".") || !wcscmp(found.cFileName, L".."))
        continue;
      size_t m = wcslen(found.cFileName);
      wchar_t* inner = must(malloc((n + m + 2) * sizeof *inner));
      memcpy(inner, path, n * sizeof *inner);
      inner[n] = L'\\';
      memcpy(inner + n + 1, found.cFileName, (m + 1) * sizeof *inner);
      error = delete_wide(inner);
      free(inner);
    } while (!error && FindNextFileW(find, &found));
    FindClose(find);
    if (error) return error;
  }
  return RemoveDirectoryW(path) ? 0 : GetLastError();
}

/* Deletes `path`, as Rust's remove_dir_all or remove_file. Its error as
   Rust shows an io::Error, into `error`, if it fails. */
static bool delete_path(const char* path, char* error, size_t size) {
  wchar_t* w = paths_wide(path);
  DWORD code = delete_wide(w);
  free(w);
  if (!code) return true;
  wchar_t text[512];
  DWORD n =
      FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
                     NULL, code, 0, text, UI_LEN(text), NULL);
  while (n && (text[n - 1] == L'\n' || text[n - 1] == L'\r')) n--;
  text[n] = 0;
  char* message = paths_narrow(text);
  snprintf(error, size, "%s (os error %lu)", message, (unsigned long)code);
  free(message);
  return false;
}
#else
static int remove_entry(const char* path, const struct stat* info, int flag,
                        struct FTW* ftw) {
  (void)info;
  (void)flag;
  (void)ftw;
  return remove(path);
}

/* Deletes `path`, as Rust's remove_dir_all or remove_file. Its error as
   Rust shows an io::Error, into `error`, if it fails. */
static bool delete_path(const char* path, char* error, size_t size) {
  struct stat info;
  errno = 0;
  int failed = stat(path, &info) == 0 && S_ISDIR(info.st_mode)
                   ? nftw(path, remove_entry, 16, FTW_DEPTH | FTW_PHYS)
                   : remove(path);
  if (!failed) return true;
  int code = errno;
  snprintf(error, size, "%s (os error %d)", strerror(code), code);
  return false;
}
#endif

static void delete_answer(void* user, MimiNode node,
                          const MimiEventDataBaseHeader* event) {
  (void)node;
  Moving* m = user;
  State* s = m->state;
  const MimiEventDataAlertAnswered* answer = mimiEventAsAlertAnswered(event);
  if (!answer) return;
  if (answer->outcome != MIMI_REQUEST_OUTCOME_COMPLETED ||
      answer->buttonIndex != 0) {
    mimiSetText(s->status, "Nothing was deleted.");
  } else {
    /* Up to the first that fails, as Rust's try_for_each. */
    char error[640];
    bool ok = true;
    for (size_t i = 0; ok && i < m->count; i++)
      ok = delete_path(m->paths[i], error, sizeof error);
    if (ok)
      mimiSetText(s->status, "Deleted them.");
    else
      mimiSetTextf(s->status, MIMI_TEXT_PROPERTY_TEXT,
                   "Couldn't delete them: %s", error);
  }
  done_moving(m);
  refresh(s);
}

static void trashed(void* user, MimiNode node,
                    const MimiEventDataBaseHeader* event) {
  (void)node;
  Moving* m = user;
  State* s = m->state;
  const MimiEventDataRequestFinished* finished =
      mimiEventAsRequestFinished(event);
  if (!finished) return;
  char count[32];
  items(m->count, count, sizeof count);
  switch (finished->outcome) {
    case MIMI_REQUEST_OUTCOME_COMPLETED:
      mimiSetTextf(s->status, MIMI_TEXT_PROPERTY_TEXT, "Moved %s to the trash.",
                   count);
      break;
    case MIMI_REQUEST_OUTCOME_CANCELLED:
      mimiSetText(s->status, "Nothing was moved.");
      break;
    case MIMI_REQUEST_OUTCOME_UNAVAILABLE: {
      /* Those before the one that failed are in the trash already. */
      size_t left = 0;
      for (size_t i = 0; i < m->count; i++) {
        if (paths_exists(m->paths[i]))
          m->paths[left++] = m->paths[i];
        else
          free(m->paths[i]);
      }
      m->count = left;
      items(left, count, sizeof count);
      char title[64];
      snprintf(title, sizeof title, "Delete %s immediately?", count);
      const MimiAlertButton buttons[] = {
          {.type = MIMI_TYPE_ALERT_BUTTON,
           .title = "Delete",
           .destructive = MIMI_TRUE},
          {.type = MIMI_TYPE_ALERT_BUTTON, .title = "Cancel"},
      };
      MimiAlertInfo info = {
          .type = MIMI_TYPE_ALERT_INFO,
          .window = showcase_window(s->app),
          .userData = ui_request(s->page, delete_answer, m),
          .title = title,
          .message = "This disk has no trash. You can't undo this action.",
          .style = MIMI_ALERT_STYLE_WARNING,
          .buttonCount = UI_LEN(buttons),
          .buttons = buttons,
      };
      ui_check(mimiShowAlert(ui_instance(s->page), &info, NULL), "alert");
      return;
    }
    default:
      mimiSetTextf(s->status, MIMI_TEXT_PROPERTY_TEXT,
                   "Couldn't move them to the trash: %s",
                   finished->message ? finished->message : "");
  }
  done_moving(m);
  refresh(s);
}

static void move_to_trash(void* user, MimiNode node,
                          const MimiEventDataBaseHeader* event) {
  (void)node;
  State* s = user;
  if (!mimiEventAsClicked(event)) return;
  size_t count;
  const char** names = selected_names(s, &count);
  Moving* m = ui_new(sizeof *m);
  m->state = s;
  m->paths = ui_new((count ? count : 1) * sizeof *m->paths);
  for (size_t i = 0; i < count; i++)
    m->paths[m->count++] = paths_join(s->folder, names[i]);
  free(names);
  m->next = s->moving;
  s->moving = m;
  MimiTrashInfo info = {
      .type = MIMI_TYPE_TRASH_INFO,
      .window = showcase_window(s->app),
      .userData = ui_request(s->page, trashed, m),
      .pathCount = (uint32_t)m->count,
      .paths = (const char* const*)m->paths,
  };
  ui_check(mimiMoveToTrash(ui_instance(s->page), &info, NULL), "trash");
}

static void refresh_clicked(void* user, MimiNode node,
                            const MimiEventDataBaseHeader* event) {
  (void)node;
  if (mimiEventAsClicked(event)) refresh(user);
}

static void make_clicked(void* user, MimiNode node,
                         const MimiEventDataBaseHeader* event) {
  (void)node;
  if (!mimiEventAsClicked(event)) return;
  make_files(user);
  refresh(user);
}

static void file_row(MimiNode list, MimiNode row, MimiRowKey key,
                     void* userData) {
  (void)list;
  const char* name = name_of(ui_user(userData), key);
  MimiNode line =
      mimiRow(row, .alignItems = MIMI_ALIGN_CENTER,
              .padding = {UI_SP(XS), UI_SP(MD), UI_SP(XS), UI_SP(MD)});
  mimiText(line, name ? name : "");
}

static void list_event(void* user, MimiNode node,
                       const MimiEventDataBaseHeader* event) {
  (void)node;
  State* s = user;
  const MimiEventDataRowSelectionChanged* changed =
      mimiEventAsRowSelectionChanged(event);
  if (changed) show_selection(s);
}

/* What the page keeps goes with it. */
static void gone(void* user, MimiNode node,
                 const MimiEventDataBaseHeader* event) {
  (void)node;
  (void)event;
  State* s = user;
  clear_names(s);
  free(s->names);
  while (s->moving) {
    Moving* next = s->moving->next;
    free_moving(s->moving);
    s->moving = next;
  }
  free(s->folder);
}

void page_trash(Showcase* app, MimiNode parent) {
  State* s = ui_new(sizeof *s);
  s->app = app;
  s->folder = paths_example_folder("mitsuami trash example");
  make_files(s);
  /* The page fills the window, and the list what the rest leaves. */
  s->page = ui_page(parent, s, gone);
  mimiSetGrow(s->page, 1);
  MimiNode page = mimiColumn(s->page, .gap = UI_SP(MD), .grow = 1);
  MimiNode where = mimiText(page, "");
  mimiSetTextf(where, MIMI_TEXT_PROPERTY_TEXT, "In %s", s->folder);
  mimiSetTextColor(where,
                   mimiColorSemantic(MIMI_SEMANTIC_COLOR_SECONDARY_LABEL));
  s->list = mimiList(page, ui_on(list_event, s), .pfnBuildRow = file_row,
                     .grow = 1, .minHeight = UI_PT(120));
  mimiSetSelectionMode(s->list, MIMI_SELECTION_MODE_MULTIPLE);
  mimiSetListStyle(s->list, MIMI_LIST_STYLE_FRAMED);
  MimiNode buttons = ui_row(page, MIMI_SPACING_SM);
  s->trash = mimiButton(buttons, "Move to Trash", ui_on(move_to_trash, s));
  mimiButton(buttons, "Refresh", ui_on(refresh_clicked, s));
  mimiButton(buttons, "Make Files", ui_on(make_clicked, s));
  s->status = mimiText(page, "");
  mimiSetTestId(s->status, "status");
  refresh(s);
}
