/* Files' icons, as mitsuami's examples/file_icon.rs:
   - a folder's items (the home folder's to start with, or
     SHOWCASE_FOLDER's; Choose Folder… picks another), each with the icon
     the platform's file manager gives it;
   - Size makes them larger, as a file manager's zoom does;
   - Thumbnails shows previews of what's in the files, where the platform
     makes them;
   - By Name shows each item's icon from its name alone (a plain folder's
     for folders), as for files that aren't on disk: nothing is read.
   The options change each row's icon where it is, as Rust's do.
   Paths are the platform's: on Unix its bytes, on Windows UTF-8, read
   through the wide calls (a name with a lone surrogate, which WTF-8
   keeps, comes out replaced). Items sort by their lowercased names, a
   character at a time (the locale's towlower; Windows' LCMapStringEx),
   where Rust lowercases the whole name: the same but for the few
   characters that lowercase to several. */

#if !defined(_WIN32)
#define _POSIX_C_SOURCE 200809L
#include <dirent.h>
#include <locale.h>
#include <pwd.h>
#include <sys/stat.h>
#include <unistd.h>
#include <wctype.h>
#if defined(__APPLE__)
#include <xlocale.h>
#endif
#else
#include <windows.h>
#endif

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pages.h"
#include "paths.h"

static const char* const size_names[] = {"Small", "Medium", "Large", "Huge"};
static const float sizes[] = {16, 32, 64, 128};

typedef struct {
  char* name;
  /* Its lowercased name's characters, 0-terminated: what it sorts by. */
  uint32_t* key;
  bool dir;
} Entry;

typedef struct {
  Showcase* app;
#if !defined(_WIN32)
  /* A UTF-8 locale, for towlower_l, or 0 without one. */
  locale_t utf8;
#endif
  char* folder;
  Entry* entries;
  size_t count, capacity;
  /* Each entry's icon while its row is built, cleared as it goes. */
  MimiNode* icons;
  size_t size;
  bool thumbnails, by_name;
  /* Counts the folders listed: it's in the rows' keys, so a folder's
     rows are its own. */
  uint32_t generation;
  MimiNode list, folder_text;
} State;

/* What a switch sets. */
typedef struct {
  State* state;
  bool* option;
} Option;

typedef struct {
  State state;
  Option thumbnails, by_name;
} Page;

static void* must(void* memory) {
  if (!memory) abort();
  return memory;
}

#if !defined(_WIN32)
/* A UTF-8 name's characters, lowercased, 0-terminated (bytes that aren't
   UTF-8 read as U+FFFD, as Rust's to_string_lossy has them). */
static uint32_t* lowercase_key(locale_t utf8, const char* name) {
  size_t n = 0;
  uint32_t* key = must(malloc((strlen(name) + 1) * sizeof *key));
  const unsigned char* at = (const unsigned char*)name;
  while (*at) {
    uint32_t c = *at++;
    int more = c >= 0xF0 && c < 0xF8   ? 3
               : c >= 0xE0 && c < 0xF0 ? 2
               : c >= 0xC2 && c < 0xE0 ? 1
               : c < 0x80              ? 0
                                       : -1;
    if (more < 0) {
      key[n++] = 0xFFFD;
      continue;
    }
    c &= more ? 0x3Fu >> more : 0x7Fu;
    for (; more && (*at & 0xC0) == 0x80; more--) c = c << 6 | (*at++ & 0x3F);
    if (more) c = 0xFFFD;
    if (utf8)
      c = (uint32_t)towlower_l((wint_t)c, utf8);
    else if (c < 0x80 && c >= 'A' && c <= 'Z')
      c += 'a' - 'A';
    key[n++] = c;
  }
  key[n] = 0;
  return key;
}
#else
/* A wide name's characters, lowercased, 0-terminated. */
static uint32_t* lowercase_key(const wchar_t* name) {
  int length = (int)wcslen(name);
  wchar_t* lower = must(malloc((size_t)(length + 1) * sizeof *lower));
  if (LCMapStringEx(LOCALE_NAME_INVARIANT, LCMAP_LOWERCASE, name, length + 1,
                    lower, length + 1, NULL, NULL, 0) == 0)
    memcpy(lower, name, (size_t)(length + 1) * sizeof *lower);
  uint32_t* key = must(malloc((size_t)(length + 1) * sizeof *key));
  size_t n = 0;
  for (int i = 0; i < length; i++) {
    uint32_t c = lower[i];
    if (c >= 0xD800 && c < 0xDC00 && i + 1 < length && lower[i + 1] >= 0xDC00 &&
        lower[i + 1] < 0xE000)
      c = 0x10000 + ((c - 0xD800) << 10) + (lower[++i] - 0xDC00);
    else if (c >= 0xD800 && c < 0xE000)
      c = 0xFFFD;
    key[n++] = c;
  }
  key[n] = 0;
  free(lower);
  return key;
}
#endif

static int by_key(const void* a, const void* b) {
  const uint32_t *x = ((const Entry*)a)->key, *y = ((const Entry*)b)->key;
  for (; *x && *x == *y; x++, y++) {
  }
  return *x < *y ? -1 : *x > *y;
}

static void clear_entries(State* s) {
  for (size_t i = 0; i < s->count; i++) {
    free(s->entries[i].name);
    free(s->entries[i].key);
  }
  s->count = 0;
}

static Entry* add_entry(State* s) {
  if (s->count == s->capacity) {
    s->capacity = s->capacity ? s->capacity * 2 : 64;
    s->entries = must(realloc(s->entries, s->capacity * sizeof *s->entries));
  }
  return &s->entries[s->count++];
}

/* The folder's items, by name, dot files left out. */
static void list_folder(State* s) {
  clear_entries(s);
#if defined(_WIN32)
  char* pattern_utf8 = paths_join(s->folder, "*");
  wchar_t* pattern = paths_wide(pattern_utf8);
  free(pattern_utf8);
  WIN32_FIND_DATAW found;
  HANDLE find = FindFirstFileW(pattern, &found);
  free(pattern);
  if (find != INVALID_HANDLE_VALUE) {
    do {
      if (found.cFileName[0] == L'.') continue;
      Entry* e = add_entry(s);
      e->name = paths_narrow(found.cFileName);
      e->key = lowercase_key(found.cFileName);
    } while (FindNextFileW(find, &found));
    FindClose(find);
  }
#else
  DIR* dir = opendir(s->folder);
  if (dir) {
    for (struct dirent* entry = readdir(dir); entry; entry = readdir(dir)) {
      if (entry->d_name[0] == '.') continue;
      Entry* e = add_entry(s);
      e->name = paths_copy(entry->d_name);
      e->key = lowercase_key(s->utf8, entry->d_name);
    }
    closedir(dir);
  }
#endif
  qsort(s->entries, s->count, sizeof *s->entries, by_key);
  for (size_t i = 0; i < s->count; i++) {
    char* path = paths_join(s->folder, s->entries[i].name);
#if defined(_WIN32)
    wchar_t* w = paths_wide(path);
    DWORD attributes = GetFileAttributesW(w);
    free(w);
    s->entries[i].dir = attributes != INVALID_FILE_ATTRIBUTES &&
                        (attributes & FILE_ATTRIBUTE_DIRECTORY);
#else
    struct stat info;
    s->entries[i].dir = stat(path, &info) == 0 && S_ISDIR(info.st_mode);
#endif
    free(path);
  }
  free(s->icons);
  s->icons = must(calloc(s->count ? s->count : 1, sizeof *s->icons));
}

/* An icon's options, as the page's are. */
static void set_icon(const State* s, MimiNode icon, size_t index) {
  mimiSetIconSize(icon, sizes[s->size]);
  mimiSetThumbnail(icon, s->thumbnails);
  mimiSetFileLookup(icon, !s->by_name             ? MIMI_FILE_LOOKUP_DISK
                          : s->entries[index].dir ? MIMI_FILE_LOOKUP_FOLDER
                                                  : MIMI_FILE_LOOKUP_FILE_NAME);
}

static void set_icons(State* s) {
  for (size_t i = 0; i < s->count; i++)
    if (s->icons[i]) set_icon(s, s->icons[i], i);
}

/* A row's key: the folder's generation, then the item's index. */
static void show_files(State* s) {
  MimiRowKey* keys = must(malloc((s->count ? s->count : 1) * sizeof *keys));
  s->generation++;
  for (size_t i = 0; i < s->count; i++)
    keys[i] = (MimiRowKey)s->generation << 32 | i;
  ui_check(mimiSetRows(s->list, (uint32_t)s->count, keys), "rows");
  free(keys);
  mimiSetText(s->folder_text, s->folder);
}

static void icon_event(void* user, MimiNode node,
                       const MimiEventDataBaseHeader* event) {
  State* s = user;
  if (!mimiEventAsNodeDestroyed(event)) return;
  for (size_t i = 0; i < s->count; i++)
    if (s->icons[i] == node) s->icons[i] = MIMI_NULL_HANDLE;
}

static void file_row(MimiNode list, MimiNode row, MimiRowKey key,
                     void* userData) {
  (void)list;
  State* s = ui_user(userData);
  size_t index = (size_t)(key & 0xffffffffu);
  if ((uint32_t)(key >> 32) != s->generation || index >= s->count) return;
  char* path = paths_join(s->folder, s->entries[index].name);
  MimiNode line =
      mimiRow(row, .gap = UI_SP(SM), .alignItems = MIMI_ALIGN_CENTER,
              .padding = {UI_SP(XS), UI_SP(MD), UI_SP(XS), UI_SP(MD)});
  MimiNode icon = mimiFileIcon(line, path, ui_on(icon_event, s));
  free(path);
  set_icon(s, icon, index);
  s->icons[index] = icon;
  MimiNode name = mimiText(line, s->entries[index].name);
  mimiSetMaxLines(name, 1);
}

static void chosen(void* user, MimiNode node,
                   const MimiEventDataBaseHeader* event) {
  (void)node;
  State* s = user;
  const MimiEventDataFileDialogAnswered* answer =
      mimiEventAsFileDialogAnswered(event);
  if (!answer || answer->outcome != MIMI_REQUEST_OUTCOME_COMPLETED ||
      answer->pathCount == 0)
    return;
  char* folder = paths_copy(answer->paths[0]);
  free(s->folder);
  s->folder = folder;
  list_folder(s);
  show_files(s);
}

static void choose_folder(void* user, MimiNode node,
                          const MimiEventDataBaseHeader* event) {
  State* s = user;
  if (!mimiEventAsClicked(event)) return;
  MimiOpenFileDialogInfo info = {
      .type = MIMI_TYPE_OPEN_FILE_DIALOG_INFO,
      .window = showcase_window(s->app),
      .userData = ui_request(node, chosen, s),
      .flags = MIMI_OPEN_FILE_DIALOG_FOLDERS_BIT,
      .startFolder = s->folder,
  };
  ui_check(mimiShowOpenFileDialog(ui_instance(node), &info, NULL), "open file");
}

static void size_chosen(void* user, MimiNode node,
                        const MimiEventDataBaseHeader* event) {
  (void)node;
  State* s = user;
  const MimiEventDataSelectionChanged* chosen =
      mimiEventAsSelectionChanged(event);
  if (!chosen || chosen->index >= UI_LEN(sizes)) return;
  s->size = (size_t)chosen->index;
  set_icons(s);
}

static void option_toggled(void* user, MimiNode node,
                           const MimiEventDataBaseHeader* event) {
  (void)node;
  const Option* o = user;
  const MimiEventDataToggled* toggled = mimiEventAsToggled(event);
  if (!toggled) return;
  *o->option = toggled->checked;
  set_icons(o->state);
}

/* What the page keeps goes with it. */
static void gone(void* user, MimiNode node,
                 const MimiEventDataBaseHeader* event) {
  (void)node;
  (void)event;
  State* s = &((Page*)user)->state;
  clear_entries(s);
  free(s->entries);
  free(s->icons);
  free(s->folder);
#if !defined(_WIN32)
  if (s->utf8) freelocale(s->utf8);
#endif
}

void page_file_icon(Showcase* app, MimiNode parent) {
  Page* p = ui_new(sizeof *p);
  State* s = &p->state;
  s->app = app;
  /* SHOWCASE_FOLDER=<folder>: start there, as captures do, rather than
     in the home folder: what's in it isn't for screenshots. */
  const char* start = getenv("SHOWCASE_FOLDER");
  s->folder = start && start[0] ? paths_copy(start) : paths_home();
  if (!s->folder) s->folder = paths_copy("/");
  s->size = 1;
#if !defined(_WIN32)
  static const char* const utf8[] = {"C.UTF-8", "en_US.UTF-8", "UTF-8"};
  for (size_t i = 0; i < UI_LEN(utf8) && !s->utf8; i++)
    s->utf8 = newlocale(LC_CTYPE_MASK, utf8[i], (locale_t)0);
#endif
  list_folder(s);
  p->thumbnails = (Option){s, &s->thumbnails};
  p->by_name = (Option){s, &s->by_name};

  /* The page fills the window, and the list what the rest leaves. */
  MimiNode outer = ui_page(parent, p, gone);
  mimiSetGrow(outer, 1);
  MimiNode page = mimiColumn(outer, .gap = UI_SP(MD), .grow = 1);
  MimiNode folder_row = ui_row(page, MIMI_SPACING_MD);
  s->folder_text = mimiText(folder_row, "", .grow = 1, .minWidth = UI_PT(0));
  mimiSetMaxLines(s->folder_text, 1);
  mimiButton(folder_row, "Choose Folder\xE2\x80\xA6", ui_on(choose_folder, s));

  MimiNode options = ui_row(page, MIMI_SPACING_MD);
  MimiNode size = mimiSelect(options, ui_on(size_chosen, s));
  mimiSetLabel(size, "Size");
  mimiSetOptions(size, UI_LEN(size_names), size_names);
  mimiSetSelected(size, (int32_t)s->size);
  mimiSwitch(options, "Thumbnails", ui_on(option_toggled, &p->thumbnails));
  mimiSwitch(options, "By Name", ui_on(option_toggled, &p->by_name));

  s->list = mimiList(page, ui_on(NULL, s), .pfnBuildRow = file_row, .grow = 1,
                     .minHeight = UI_PT(160));
  mimiSetListStyle(s->list, MIMI_LIST_STYLE_FRAMED);
  show_files(s);
}
